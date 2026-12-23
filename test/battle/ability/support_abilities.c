#include "global.h"
#include "test/battle.h"
#include "ability_slots.h"

// Hack: support abilities (per the Pokémon Tracker), which work like Commander. Next to the right
// ally in a double battle, the Pokémon hides to make that ally stronger until the ally faints:
// Director (Illumise -> Volbeat), Side-Mounting (Remoraid -> Mantine), Reef Refuge (Luvdisc ->
// Polypolony).

DOUBLE_BATTLE_TEST("Director raises all of an ally Volbeat's stats by 2 stages")
{
    GIVEN {
        PLAYER(SPECIES_ILLUMISE) { Ability(ABILITY_DIRECTOR); }
        PLAYER(SPECIES_VOLBEAT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {}
    } SCENE {
        ABILITY_POPUP(playerLeft, ABILITY_DIRECTOR);
        MESSAGE("Illumise is directing Volbeat!");
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_STATS_CHANGE, playerRight);
        MESSAGE("Volbeat's Attack rose sharply!");
        MESSAGE("Volbeat's Defense rose sharply!");
        MESSAGE("Volbeat's Sp. Atk rose sharply!");
        MESSAGE("Volbeat's Sp. Def rose sharply!");
        MESSAGE("Volbeat's Speed rose sharply!");
    } THEN {
        EXPECT_EQ(playerRight->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerRight->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 2);
    }
}

DOUBLE_BATTLE_TEST("Director doesn't activate next to a Pokémon other than Volbeat")
{
    GIVEN {
        PLAYER(SPECIES_ILLUMISE) { Ability(ABILITY_DIRECTOR); }
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_TACKLE, target: opponentLeft); }
    } SCENE {
        NOT ABILITY_POPUP(playerLeft, ABILITY_DIRECTOR);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, playerLeft);
    }
}

SINGLE_BATTLE_TEST("Director doesn't activate in a single battle")
{
    GIVEN {
        PLAYER(SPECIES_ILLUMISE) { Ability(ABILITY_DIRECTOR); }
        PLAYER(SPECIES_VOLBEAT);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
    } SCENE {
        NOT ABILITY_POPUP(player, ABILITY_DIRECTOR);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
    }
}

DOUBLE_BATTLE_TEST("Director's Illumise avoids moves aimed at it")
{
    GIVEN {
        PLAYER(SPECIES_ILLUMISE) { Ability(ABILITY_DIRECTOR); }
        PLAYER(SPECIES_VOLBEAT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_TACKLE, target: playerLeft); }
    } SCENE {
        ABILITY_POPUP(playerLeft, ABILITY_DIRECTOR);
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponentLeft);
        MESSAGE("Illumise avoided the attack!");
    }
}

DOUBLE_BATTLE_TEST("Director's Illumise battles again once Volbeat faints")
{
    GIVEN {
        PLAYER(SPECIES_ILLUMISE) { Ability(ABILITY_DIRECTOR); Speed(1); }
        PLAYER(SPECIES_VOLBEAT) { HP(1); Speed(1); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(10); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(10); }
    } WHEN {
        TURN { SKIP_TURN(playerLeft); MOVE(opponentLeft, MOVE_TACKLE, target: playerRight); }
        TURN { MOVE(playerLeft, MOVE_TACKLE, target: opponentLeft); }
    } SCENE {
        ABILITY_POPUP(playerLeft, ABILITY_DIRECTOR);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponentLeft);
        MESSAGE("Volbeat fainted!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, playerLeft);
    }
}

DOUBLE_BATTLE_TEST("Director's Volbeat can't switch out, like Commander's Dondozo")
{
    GIVEN {
        PLAYER(SPECIES_ILLUMISE) { Ability(ABILITY_DIRECTOR); }
        PLAYER(SPECIES_VOLBEAT);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { SKIP_TURN(playerLeft); }
    } SCENE {
        ABILITY_POPUP(playerLeft, ABILITY_DIRECTOR);
    } THEN {
        EXPECT_EQ(CanBattlerEscape(GetBattlerAtPosition(B_POSITION_PLAYER_RIGHT)), FALSE);
    }
}

DOUBLE_BATTLE_TEST("Side-Mounting raises an ally Mantine's Sp. Atk and gives it Sharpshooter and Sniper")
{
    GIVEN {
        ASSUME(!SpeciesHasAbility(SPECIES_MANTINE, ABILITY_SNIPER));
        PLAYER(SPECIES_REMORAID) { Ability(ABILITY_SIDE_MOUNTING); }
        PLAYER(SPECIES_MANTINE) { Ability(ABILITY_SWIFT_SWIM); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {}
    } SCENE {
        ABILITY_POPUP(playerLeft, ABILITY_SIDE_MOUNTING);
        MESSAGE("Remoraid attached itself to Mantine!");
        MESSAGE("Mantine's Sp. Atk rose!");
    } THEN {
        EXPECT_EQ(playerRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 1);
        EXPECT(BattlerHasAbility(GetBattlerAtPosition(B_POSITION_PLAYER_RIGHT), ABILITY_SHARPSHOOTER));
        EXPECT(BattlerHasAbility(GetBattlerAtPosition(B_POSITION_PLAYER_RIGHT), ABILITY_SNIPER));
        EXPECT(BattlerHasAbility(GetBattlerAtPosition(B_POSITION_PLAYER_RIGHT), ABILITY_SWIFT_SWIM));
    }
}

DOUBLE_BATTLE_TEST("Reef Refuge raises an ally Polypolony's Defense and Sp. Def by 2 stages")
{
    GIVEN {
        PLAYER(SPECIES_LUVDISC) { Ability(ABILITY_REEF_REFUGE); }
        PLAYER(SPECIES_POLYPOLONY);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {}
    } SCENE {
        ABILITY_POPUP(playerLeft, ABILITY_REEF_REFUGE);
        MESSAGE("Luvdisc took refuge in Polypolony's reef!");
        MESSAGE("Polypolony's Defense rose sharply!");
        MESSAGE("Polypolony's Sp. Def rose sharply!");
    } THEN {
        EXPECT_EQ(playerRight->statStages[STAT_DEF], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerRight->statStages[STAT_SPDEF], DEFAULT_STAT_STAGE + 2);
    }
}

DOUBLE_BATTLE_TEST("Reef Refuge doesn't activate next to Corsola, only its evolution Polypolony")
{
    GIVEN {
        PLAYER(SPECIES_LUVDISC) { Ability(ABILITY_REEF_REFUGE); }
        PLAYER(SPECIES_CORSOLA);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_TACKLE, target: opponentLeft); }
    } SCENE {
        NOT ABILITY_POPUP(playerLeft, ABILITY_REEF_REFUGE);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, playerLeft);
    }
}

DOUBLE_BATTLE_TEST("Reef Refuge powers up an ally Polypolony's Water moves by 50%", s16 damage)
{
    enum Ability ability;
    PARAMETRIZE { ability = ABILITY_SWIFT_SWIM; }
    PARAMETRIZE { ability = ABILITY_REEF_REFUGE; }
    GIVEN {
        ASSUME(GetMoveType(MOVE_WATER_GUN) == TYPE_WATER);
        PLAYER(SPECIES_LUVDISC) { Ability(ability); }
        PLAYER(SPECIES_POLYPOLONY);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerRight, MOVE_WATER_GUN, target: opponentLeft); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_WATER_GUN, playerRight);
        HP_BAR(opponentLeft, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(1.5), results[1].damage);
    }
}

DOUBLE_BATTLE_TEST("Reef Refuge heals an ally Polypolony by 1/16 of its max HP at the end of each turn")
{
    GIVEN {
        PLAYER(SPECIES_LUVDISC) { Ability(ABILITY_REEF_REFUGE); }
        PLAYER(SPECIES_POLYPOLONY) { MaxHP(160); HP(80); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {}
    } SCENE {
        ABILITY_POPUP(playerLeft, ABILITY_REEF_REFUGE);
        MESSAGE("Polypolony's reef restored its HP!");
        HP_BAR(playerRight, damage: -10);
    }
}

DOUBLE_BATTLE_TEST("Support abilities: the hiding Pokémon can't be chosen as a target")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_ILLUMISE) { Ability(ABILITY_DIRECTOR); }
        OPPONENT(SPECIES_VOLBEAT);
    } WHEN {
        TURN { SKIP_TURN(opponentLeft); }
    } SCENE {
        ABILITY_POPUP(opponentLeft, ABILITY_DIRECTOR);
    } THEN {
        enum BattlerId player = GetBattlerAtPosition(B_POSITION_PLAYER_LEFT);
        EXPECT(!CanTargetBattler(player, GetBattlerAtPosition(B_POSITION_OPPONENT_LEFT), MOVE_TACKLE));
        EXPECT(CanTargetBattler(player, GetBattlerAtPosition(B_POSITION_OPPONENT_RIGHT), MOVE_TACKLE));
    }
}
