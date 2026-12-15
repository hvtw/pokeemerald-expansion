#include "global.h"
#include "test/battle.h"
#include "ability_slots.h"

// Hack: Mutation (Deoxys, per the Pokémon Tracker). Deoxys enters battle in its Normal Forme and
// goes back to it when it switches out. Before it uses a move it changes Forme to match: Attack
// Forme for damaging moves, Defense Forme for status moves on itself, Speed Forme otherwise.

ASSUMPTIONS
{
    ASSUME(SpeciesHasAbility(SPECIES_DEOXYS_NORMAL, ABILITY_MUTATION));
    ASSUME(SpeciesHasAbility(SPECIES_DEOXYS_ATTACK, ABILITY_MUTATION));
    ASSUME(SpeciesHasAbility(SPECIES_DEOXYS_DEFENSE, ABILITY_MUTATION));
    ASSUME(SpeciesHasAbility(SPECIES_DEOXYS_SPEED, ABILITY_MUTATION));
}

SINGLE_BATTLE_TEST("Mutation makes Deoxys enter battle in its Normal Forme")
{
    enum Species species;
    PARAMETRIZE { species = SPECIES_DEOXYS_NORMAL; }
    PARAMETRIZE { species = SPECIES_DEOXYS_ATTACK; }
    PARAMETRIZE { species = SPECIES_DEOXYS_DEFENSE; }
    PARAMETRIZE { species = SPECIES_DEOXYS_SPEED; }
    GIVEN {
        PLAYER(species) { Ability(ABILITY_MUTATION); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_GROWL); }
    } SCENE {
        // Only the switch-in Forme change has a message; the one before a move doesn't.
        if (species != SPECIES_DEOXYS_NORMAL) {
            ABILITY_POPUP(player, ABILITY_MUTATION);
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_FORM_CHANGE, player);
            MESSAGE("Deoxys transformed!");
        } else {
            NOT MESSAGE("Deoxys transformed!");
        }
        ABILITY_POPUP(player, ABILITY_MUTATION);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_GROWL, player);
    } THEN {
        // Growl is a status move that doesn't target the user.
        EXPECT_EQ(player->species, SPECIES_DEOXYS_SPEED);
        // After the battle it's back in its Forme from before the battle.
        EXPECT_EQ(GetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_SPECIES), species);
    }
}

SINGLE_BATTLE_TEST("Mutation changes Deoxys's Forme to match the move it uses")
{
    enum Move move;
    enum Species form;
    PARAMETRIZE { move = MOVE_TACKLE;        form = SPECIES_DEOXYS_ATTACK; }
    PARAMETRIZE { move = MOVE_PSYCHIC;       form = SPECIES_DEOXYS_ATTACK; }
    PARAMETRIZE { move = MOVE_SWORDS_DANCE;  form = SPECIES_DEOXYS_DEFENSE; }
    PARAMETRIZE { move = MOVE_PROTECT;       form = SPECIES_DEOXYS_DEFENSE; }
    PARAMETRIZE { move = MOVE_REFLECT;       form = SPECIES_DEOXYS_DEFENSE; }
    PARAMETRIZE { move = MOVE_CURSE;         form = SPECIES_DEOXYS_DEFENSE; }
    PARAMETRIZE { move = MOVE_GROWL;         form = SPECIES_DEOXYS_SPEED; }
    PARAMETRIZE { move = MOVE_TOXIC;         form = SPECIES_DEOXYS_SPEED; }
    PARAMETRIZE { move = MOVE_RAIN_DANCE;    form = SPECIES_DEOXYS_SPEED; }
    GIVEN {
        ASSUME(GetMoveCategory(MOVE_TACKLE) == DAMAGE_CATEGORY_PHYSICAL);
        ASSUME(GetMoveCategory(MOVE_PSYCHIC) == DAMAGE_CATEGORY_SPECIAL);
        PLAYER(SPECIES_DEOXYS_NORMAL) { Ability(ABILITY_MUTATION); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, move); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_MUTATION);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_FORM_CHANGE, player);
        ANIMATION(ANIM_TYPE_MOVE, move, player);
    } THEN {
        EXPECT_EQ(player->species, form);
    }
}

SINGLE_BATTLE_TEST("Mutation doesn't change Deoxys's Forme when it's already in the right one")
{
    GIVEN {
        PLAYER(SPECIES_DEOXYS_NORMAL) { Ability(ABILITY_MUTATION); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
        TURN { MOVE(player, MOVE_TACKLE); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_MUTATION);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
        NONE_OF {
            ABILITY_POPUP(player, ABILITY_MUTATION);
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_FORM_CHANGE, player);
        }
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
    } THEN {
        EXPECT_EQ(player->species, SPECIES_DEOXYS_ATTACK);
    }
}

SINGLE_BATTLE_TEST("Mutation's Forme change uses the new Forme's stats for the move", s16 damage)
{
    enum Species species;
    enum Ability ability;
    PARAMETRIZE { species = SPECIES_DEOXYS_NORMAL; ability = ABILITY_MUTATION; }
    PARAMETRIZE { species = SPECIES_DEOXYS_ATTACK; ability = ABILITY_PRESSURE; }
    GIVEN {
        PLAYER(species) { Ability(ability); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_EQ(results[0].damage, results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Mutation returns Deoxys to its Normal Forme when it switches out")
{
    GIVEN {
        PLAYER(SPECIES_DEOXYS_NORMAL) { Ability(ABILITY_MUTATION); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
        TURN { SWITCH(player, 1); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_MUTATION);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
    } THEN {
        EXPECT_EQ(GetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_SPECIES), SPECIES_DEOXYS_NORMAL);
    }
}

SINGLE_BATTLE_TEST("Mutation's Forme changes don't make Deoxys's other abilities activate again")
{
    GIVEN {
        ASSUME(SpeciesHasAbility(SPECIES_DEOXYS_NORMAL, ABILITY_PRESSURE));
        PLAYER(SPECIES_DEOXYS_NORMAL);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
        TURN { MOVE(player, MOVE_GROWL); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_PRESSURE);
        ABILITY_POPUP(player, ABILITY_MUTATION);
        NOT ABILITY_POPUP(player, ABILITY_PRESSURE);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
        ABILITY_POPUP(player, ABILITY_MUTATION);
        NOT ABILITY_POPUP(player, ABILITY_PRESSURE);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_GROWL, player);
    } THEN {
        EXPECT_EQ(player->species, SPECIES_DEOXYS_SPEED);
    }
}

SINGLE_BATTLE_TEST("Mutation doesn't work for Pokémon other than Deoxys")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_MUTATION); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
    } SCENE {
        NONE_OF {
            ABILITY_POPUP(player, ABILITY_MUTATION);
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_FORM_CHANGE, player);
        }
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
    } THEN {
        EXPECT_EQ(player->species, SPECIES_WOBBUFFET);
    }
}
