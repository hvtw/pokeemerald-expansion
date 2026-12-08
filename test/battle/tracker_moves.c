#include "global.h"
#include "test/battle.h"

// Moves whose effects follow the Pokémon Tracker's Gen III data.

SINGLE_BATTLE_TEST("Moves: Counter and Aerial Ace hit a foe that's about to attack, before it does")
{
    enum Move move = MOVE_NONE;
    PARAMETRIZE { move = MOVE_COUNTER; }
    PARAMETRIZE { move = MOVE_AERIAL_ACE; }
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_COUNTER) == EFFECT_SUCKER_PUNCH);
        ASSUME(GetMoveEffect(MOVE_AERIAL_ACE) == EFFECT_SUCKER_PUNCH);
        PLAYER(SPECIES_WOBBUFFET) { Speed(1); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(100); }
    } WHEN {
        TURN { MOVE(player, move); MOVE(opponent, MOVE_QUICK_ATTACK); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, player);
        HP_BAR(opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_QUICK_ATTACK, opponent);
    }
}

SINGLE_BATTLE_TEST("Moves: Counter and Aerial Ace fail if the foe uses a status move")
{
    enum Move move = MOVE_NONE;
    PARAMETRIZE { move = MOVE_COUNTER; }
    PARAMETRIZE { move = MOVE_AERIAL_ACE; }
    GIVEN {
        ASSUME(GetMoveCategory(MOVE_GROWL) == DAMAGE_CATEGORY_STATUS);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, move); MOVE(opponent, MOVE_GROWL); }
    } SCENE {
        NONE_OF {
            ANIMATION(ANIM_TYPE_MOVE, move, player);
            HP_BAR(opponent);
        }
        ANIMATION(ANIM_TYPE_MOVE, MOVE_GROWL, opponent);
    }
}

SINGLE_BATTLE_TEST("Moves: Sonic Boom, Dragon Rage, Psywave and Magnitude deal damage equal to the user's level")
{
    enum Move move = MOVE_NONE;
    s16 damage;
    PARAMETRIZE { move = MOVE_SONIC_BOOM; }
    PARAMETRIZE { move = MOVE_DRAGON_RAGE; }
    PARAMETRIZE { move = MOVE_PSYWAVE; }
    PARAMETRIZE { move = MOVE_MAGNITUDE; }
    GIVEN {
        ASSUME(GetMoveEffect(move) == EFFECT_LEVEL_DAMAGE);
        PLAYER(SPECIES_WOBBUFFET) { Level(37); }
        OPPONENT(SPECIES_SNORLAX) { Level(50); }
    } WHEN {
        TURN { MOVE(player, move); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, player);
        HP_BAR(opponent, captureDamage: &damage);
    } THEN {
        EXPECT_EQ(damage, 37);
    }
}

SINGLE_BATTLE_TEST("Moves: Skull Bash attacks on the first turn and the user takes 1/2 of the damage in recoil")
{
    s16 damage, recoil;
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_SKULL_BASH) == EFFECT_RECOIL);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_SKULL_BASH); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SKULL_BASH, player);
        HP_BAR(opponent, captureDamage: &damage);
        HP_BAR(player, captureDamage: &recoil);
    } THEN {
        EXPECT_EQ(recoil, damage / 2);
    }
}

SINGLE_BATTLE_TEST("Moves: Astonish only works on the user's first turn in battle")
{
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_ASTONISH) == EFFECT_FIRST_TURN_ONLY);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_ASTONISH); }
        TURN { MOVE(player, MOVE_ASTONISH); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_ASTONISH, player);
        MESSAGE("The opposing Wobbuffet flinched and couldn't move!");
        MESSAGE("Wobbuffet used Astonish!");
        MESSAGE("But it failed!");
    }
}

SINGLE_BATTLE_TEST("Moves: Snatch steals the target's stat boosts")
{
    GIVEN {
        ASSUME(GetMoveCategory(MOVE_SNATCH) == DAMAGE_CATEGORY_PHYSICAL);
        PLAYER(SPECIES_WOBBUFFET) { Speed(1); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(100); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SWORDS_DANCE); }
        TURN { MOVE(player, MOVE_SNATCH); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SWORDS_DANCE, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SNATCH, player);
    } THEN {
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Moves: Barrier halves physical damage like Reflect")
{
    s16 damage[2];
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_BARRIER) == EFFECT_REFLECT);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_SCRATCH); }
        TURN { MOVE(player, MOVE_BARRIER); MOVE(opponent, MOVE_SCRATCH); }
    } SCENE {
        HP_BAR(player, captureDamage: &damage[0]);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BARRIER, player);
        HP_BAR(player, captureDamage: &damage[1]);
    } THEN {
        EXPECT_MUL_EQ(damage[0], Q_4_12(0.5), damage[1]);
    }
}

SINGLE_BATTLE_TEST("Moves: Wind Dance raises the user's Sp. Atk and Speed by one stage")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_WIND_DANCE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_WIND_DANCE, player);
    } THEN {
        EXPECT_EQ(player->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
    }
}

SINGLE_BATTLE_TEST("Moves: Cosmic Ray and Power Surge sharply lower the user's Sp. Atk")
{
    enum Move move = MOVE_NONE;
    PARAMETRIZE { move = MOVE_COSMIC_RAY; }
    PARAMETRIZE { move = MOVE_POWER_SURGE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, move, hit: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, player);
        HP_BAR(opponent);
    } THEN {
        EXPECT_EQ(player->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 2);
    }
}

DOUBLE_BATTLE_TEST("Moves: Toxic Dust badly poisons both foes")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_TOXIC_DUST, hit: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TOXIC_DUST, playerLeft);
        STATUS_ICON(opponentLeft, badPoison: TRUE);
        STATUS_ICON(opponentRight, badPoison: TRUE);
    }
}

SINGLE_BATTLE_TEST("Moves: Each typed Hidden Power has its own type")
{
    GIVEN {
        ASSUME(GetMoveType(MOVE_HIDDEN_POWER_FIRE) == TYPE_FIRE);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_TREECKO);
    } WHEN {
        TURN { MOVE(player, MOVE_HIDDEN_POWER_FIRE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_HIDDEN_POWER_FIRE, player);
        MESSAGE("It's super effective!");
    }
}
