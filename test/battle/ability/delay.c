#include "global.h"
#include "test/battle.h"

// Hack: Delay (Slowpoke line, per the Pokémon Tracker). All damage the Pokémon takes during the
// turn is held back and taken all at once at the end of the turn.

SINGLE_BATTLE_TEST("Delay holds back a move's damage until the end of the turn", s16 damage)
{
    enum Ability ability = ABILITY_NONE;
    PARAMETRIZE { ability = ABILITY_TELEPATHY; }
    PARAMETRIZE { ability = ABILITY_DELAY; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ability); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
        if (ability == ABILITY_DELAY)
        {
            ABILITY_POPUP(opponent, ABILITY_DELAY);
            MESSAGE("The opposing Wobbuffet is putting off the damage!");
            MESSAGE("The opposing Wobbuffet took the delayed damage!");
        }
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_EQ(results[0].damage, results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Delay lets a Pokémon act after a hit that knocks it out, then it faints")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); Speed(20); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_DELAY); HP(1); Speed(10); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
        NOT MESSAGE("The opposing Wobbuffet fainted!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
        MESSAGE("The opposing Wobbuffet took the delayed damage!");
        HP_BAR(opponent);
        MESSAGE("The opposing Wobbuffet fainted!");
    }
}

DOUBLE_BATTLE_TEST("Delay takes every hit of the turn at once")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_DELAY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_TACKLE, target: opponentLeft); MOVE(playerRight, MOVE_TACKLE, target: opponentLeft); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, playerLeft);
        ABILITY_POPUP(opponentLeft, ABILITY_DELAY);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, playerRight);
        NOT ABILITY_POPUP(opponentLeft, ABILITY_DELAY);
        MESSAGE("The opposing Wobbuffet took the delayed damage!");
        HP_BAR(opponentLeft);
    } THEN {
        EXPECT_LT(opponentLeft->hp, opponentLeft->maxHP);
    }
}

SINGLE_BATTLE_TEST("Delay doesn't hold back HP paid for Substitute")
{
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_SUBSTITUTE) == EFFECT_SUBSTITUTE);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_DELAY); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SUBSTITUTE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SUBSTITUTE, opponent);
        HP_BAR(opponent);
        NOT MESSAGE("The opposing Wobbuffet took the delayed damage!");
    } THEN {
        EXPECT_EQ(opponent->hp, opponent->maxHP - opponent->maxHP / 4);
    }
}

SINGLE_BATTLE_TEST("Delay holds back recoil damage too")
{
    GIVEN {
        ASSUME(GetMoveRecoil(MOVE_DOUBLE_EDGE) > 0);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_DELAY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(player, MOVE_DOUBLE_EDGE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_DOUBLE_EDGE, player);
        HP_BAR(opponent);
        MESSAGE("Wobbuffet was damaged by the recoil!");
        MESSAGE("Wobbuffet took the delayed damage!");
        HP_BAR(player);
    }
}

SINGLE_BATTLE_TEST("Delay: a Pokémon switched out before the end of the turn takes its held-back damage")
{
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_BATON_PASS) == EFFECT_BATON_PASS);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_DELAY); Speed(10); }
        PLAYER(SPECIES_WYNAUT) { Speed(10); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); Speed(20); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_TACKLE); MOVE(player, MOVE_BATON_PASS); SEND_OUT(player, 1); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
        ABILITY_POPUP(player, ABILITY_DELAY);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BATON_PASS, player);
        NOT MESSAGE("Wobbuffet took the delayed damage!");
    } THEN {
        EXPECT_LT(GetMonData(&gPlayerParty[0], MON_DATA_HP), GetMonData(&gPlayerParty[0], MON_DATA_MAX_HP));
    }
}

SINGLE_BATTLE_TEST("Delay: damage during the end of the turn is taken at once")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_DELAY); Status1(STATUS1_POISON); }
    } WHEN {
        TURN {}
    } SCENE {
        MESSAGE("The opposing Wobbuffet was hurt by its poisoning!");
        HP_BAR(opponent);
        NOT MESSAGE("The opposing Wobbuffet took the delayed damage!");
    }
}

SINGLE_BATTLE_TEST("Delay is ignored by Mold Breaker")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_MOLD_BREAKER); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_DELAY); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
        NOT ABILITY_POPUP(opponent, ABILITY_DELAY);
        HP_BAR(opponent);
    }
}
