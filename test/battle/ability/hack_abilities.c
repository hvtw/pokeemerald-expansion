#include "global.h"
#include "test/battle.h"

// Tests for this hack's new abilities and changed ability effects (batch 1).
// Effects come from the Pokémon Tracker's ability descriptions.

SINGLE_BATTLE_TEST("Wicked Power doubles the Pokémon's Special Attack", s16 damage)
{
    enum Ability ability = ABILITY_NONE;
    PARAMETRIZE { ability = ABILITY_TELEPATHY; }
    PARAMETRIZE { ability = ABILITY_WICKED_POWER; }
    GIVEN {
        ASSUME(GetMoveCategory(MOVE_EMBER) == DAMAGE_CATEGORY_SPECIAL);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ability); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(player, MOVE_EMBER, WITH_RNG(RNG_SECONDARY_EFFECT, FALSE)); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(2.0), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Cacophony boosts the Pokémon's sound moves by 30%", s16 damage)
{
    enum Ability ability = ABILITY_NONE;
    PARAMETRIZE { ability = ABILITY_TELEPATHY; }
    PARAMETRIZE { ability = ABILITY_CACOPHONY; }
    GIVEN {
        ASSUME(IsSoundMove(MOVE_HYPER_VOICE));
        PLAYER(SPECIES_WOBBUFFET) { Ability(ability); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(player, MOVE_HYPER_VOICE); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(1.3), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Iron Legs boosts the Pokémon's kicking moves by 30%", s16 damage)
{
    enum Ability ability = ABILITY_NONE;
    PARAMETRIZE { ability = ABILITY_TELEPATHY; }
    PARAMETRIZE { ability = ABILITY_IRON_LEGS; }
    GIVEN {
        ASSUME(IsKickingMove(MOVE_MEGA_KICK));
        PLAYER(SPECIES_WOBBUFFET) { Ability(ability); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(player, MOVE_MEGA_KICK); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(1.3), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Pressure lowers the Attack of opposing Pokémon by 1/3 while it's on the field", s16 damage)
{
    enum Ability ability = ABILITY_NONE;
    PARAMETRIZE { ability = ABILITY_TELEPATHY; }
    PARAMETRIZE { ability = ABILITY_PRESSURE; }
    GIVEN {
        ASSUME(GetMoveCategory(MOVE_TACKLE) == DAMAGE_CATEGORY_PHYSICAL);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ability); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, UQ_4_12(0.6667), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Rocky Construct restores 1/4 of max HP when hit by a Rock-type move")
{
    GIVEN {
        ASSUME(GetMoveType(MOVE_ROCK_THROW) == TYPE_ROCK);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_ROCKY_CONSTRUCT); HP(1); MaxHP(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_ROCK_THROW); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_ROCKY_CONSTRUCT);
        HP_BAR(player, damage: -25);
    }
}

SINGLE_BATTLE_TEST("Sap Sipper restores 1/4 of max HP when hit by a Grass-type move")
{
    GIVEN {
        ASSUME(GetMoveType(MOVE_VINE_WHIP) == TYPE_GRASS);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_SAP_SIPPER); HP(1); MaxHP(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_VINE_WHIP); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_SAP_SIPPER);
        HP_BAR(player, damage: -25);
    } THEN {
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Sunbathe restores 1/8 of max HP at the end of the turn in harsh sunlight")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_SUNBATHE); HP(1); MaxHP(160); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SUNNY_DAY); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_SUNBATHE);
        HP_BAR(player, damage: -20);
    }
}

SINGLE_BATTLE_TEST("Steady Wings wins Speed ties")
{
    PASSES_RANDOMLY(1, 1, RNG_SPEED_TIE);
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); Speed(50); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_STEADY_WINGS); Speed(50); }
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); MOVE(opponent, MOVE_CELEBRATE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_CELEBRATE, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_CELEBRATE, player);
    }
}

SINGLE_BATTLE_TEST("Wobble lets the Pokémon survive a knockout hit with 1 HP 10% of the time")
{
    PASSES_RANDOMLY(10, 100, RNG_WOBBLE);
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_WOBBLE); HP(1); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
    } SCENE {
        ABILITY_POPUP(opponent, ABILITY_WOBBLE);
    } THEN {
        EXPECT_EQ(opponent->hp, 1);
    }
}

SINGLE_BATTLE_TEST("Soul Lantern restores 1/4 of max HP when an opponent faints")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_SOUL_LANTERN); HP(1); MaxHP(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); HP(1); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); SEND_OUT(opponent, 1); }
    } SCENE {
        MESSAGE("The opposing Wobbuffet fainted!");
        ABILITY_POPUP(player, ABILITY_SOUL_LANTERN);
        HP_BAR(player, damage: -25);
    }
}

SINGLE_BATTLE_TEST("Shadow Tag traps an attacker that makes contact")
{
    GIVEN {
        ASSUME(MoveMakesContact(MOVE_TACKLE));
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_SHADOW_TAG); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
    } SCENE {
        ABILITY_POPUP(opponent, ABILITY_SHADOW_TAG);
        MESSAGE("Wobbuffet can no longer escape!");
    } THEN {
        EXPECT(player->volatiles.escapePrevention);
    }
}

SINGLE_BATTLE_TEST("Defiant raises Attack by one stage when a stat is lowered")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_DEFIANT); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_TAIL_WHIP); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_DEFIANT);
    } THEN {
        EXPECT_EQ(player->statStages[STAT_DEF], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
    }
}

SINGLE_BATTLE_TEST("Titan Body blocks one-hit KO moves")
{
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_FISSURE) == EFFECT_OHKO);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TITAN_BODY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_FISSURE); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_TITAN_BODY);
    } THEN {
        EXPECT_EQ(player->hp, player->maxHP);
    }
}

SINGLE_BATTLE_TEST("Oblivious blocks Mental moves")
{
    GIVEN {
        ASSUME(IsMentalMove(MOVE_LEER));
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_OBLIVIOUS); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_LEER); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_OBLIVIOUS);
    } THEN {
        EXPECT_EQ(player->statStages[STAT_DEF], DEFAULT_STAT_STAGE);
    }
}
