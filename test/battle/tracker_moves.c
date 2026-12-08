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

SINGLE_BATTLE_TEST("Moves: Multi-hit moves hit 3 to 5 times")
{
    u32 hits = 0;
    PARAMETRIZE { hits = 3; }
    PARAMETRIZE { hits = 4; }
    PARAMETRIZE { hits = 5; }
    PASSES_RANDOMLY(1, 3, RNG_HITS);
    GIVEN {
        ASSUME(IsMultiHitMove(MOVE_FURY_ATTACK));
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_FURY_ATTACK); }
    } SCENE {
        if (hits == 3)
            MESSAGE("The Pokémon was hit 3 times!");
        else if (hits == 4)
            MESSAGE("The Pokémon was hit 4 times!");
        else
            MESSAGE("The Pokémon was hit 5 times!");
    }
}

SINGLE_BATTLE_TEST("Moves: Rapid Punches hits 10 times with Skill Link")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_SKILL_LINK); }
        OPPONENT(SPECIES_WOBBUFFET) { HP(9999); MaxHP(9999); }
    } WHEN {
        TURN { MOVE(player, MOVE_RAPID_PUNCH); }
    } SCENE {
        MESSAGE("The Pokémon was hit 10 times!");
    }
}

SINGLE_BATTLE_TEST("Moves: Rage gains 20 power for each time the user was hit")
{
    s16 damage[2];
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(1); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(100); }
    } WHEN {
        TURN { MOVE(player, MOVE_RAGE); }
        TURN { MOVE(opponent, MOVE_SCRATCH); }
        TURN { MOVE(opponent, MOVE_SCRATCH); MOVE(player, MOVE_RAGE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_RAGE, player);
        HP_BAR(opponent, captureDamage: &damage[0]);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SCRATCH, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SCRATCH, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_RAGE, player);
        HP_BAR(opponent, captureDamage: &damage[1]);
    } THEN {
        // 20 power, then 60 power after two hits.
        EXPECT_GT(damage[1], damage[0] * 5 / 2);
    }
}

SINGLE_BATTLE_TEST("Moves: Evasion boosts are lost when the Pokémon is hit")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(1); }
    } WHEN {
        TURN { MOVE(player, MOVE_DOUBLE_TEAM); MOVE(opponent, MOVE_SCRATCH, hit: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_DOUBLE_TEAM, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SCRATCH, opponent);
    } THEN {
        EXPECT_EQ(player->statStages[STAT_EVASION], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Moves: Roar fails if the user is a lower level than the target")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Level(10); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(20); }
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(player, MOVE_ROAR); }
    } SCENE {
        MESSAGE("Wobbuffet used Roar!");
        MESSAGE("But it failed!");
    }
}

SINGLE_BATTLE_TEST("Moves: Lock-On lasts until a Pokémon leaves the field")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_LOCK_ON); }
        TURN { }
        TURN { }
    } THEN {
        EXPECT_EQ((u32)player->volatiles.battlerWithSureHit, (u32)(opponent - gBattleMons) + 1);
    }
}

SINGLE_BATTLE_TEST("Moves: Wrap drains 1/6 of max HP each turn and Bind 1/8")
{
    s16 damage;
    enum Move move = MOVE_NONE;
    PARAMETRIZE { move = MOVE_WRAP; }
    PARAMETRIZE { move = MOVE_BIND; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { HP(480); MaxHP(480); }
    } WHEN {
        TURN { MOVE(player, move, hit: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, player);
        HP_BAR(opponent);
        HP_BAR(opponent, captureDamage: &damage);
    } THEN {
        EXPECT_EQ(damage, move == MOVE_WRAP ? 80 : 60);
    }
}

SINGLE_BATTLE_TEST("Moves: Pay Day deals double damage when the user holds an Amulet Coin", s16 damage)
{
    enum Item item = ITEM_NONE;
    PARAMETRIZE { item = ITEM_NONE; }
    PARAMETRIZE { item = ITEM_AMULET_COIN; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Item(item); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_PAY_DAY); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PAY_DAY, player);
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(2.0), results[1].damage);
    }
}

DOUBLE_BATTLE_TEST("Moves: Zap Cannon hits only the chosen foe in double battles")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_ZAP_CANNON, target: opponentLeft, hit: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_ZAP_CANNON, playerLeft);
        HP_BAR(opponentLeft);
        NOT HP_BAR(opponentRight);
    }
}

DOUBLE_BATTLE_TEST("Moves: Blizzard hits both foes in double battles")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_BLIZZARD, hit: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BLIZZARD, playerLeft);
        HP_BAR(opponentLeft);
        HP_BAR(opponentRight);
    }
}

DOUBLE_BATTLE_TEST("Moves: Explosion hits every other Pokémon in double battles")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_ZIGZAGOON); // Not Wynaut: Telepathy would block the hit.
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_EXPLOSION); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_EXPLOSION, playerLeft);
    } THEN {
        EXPECT_LT(opponentLeft->hp, opponentLeft->maxHP);
        EXPECT_LT(opponentRight->hp, opponentRight->maxHP);
        EXPECT_LT(playerRight->hp, playerRight->maxHP);
    }
}
