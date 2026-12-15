#include "global.h"
#include "test/battle.h"
#include "ability_slots.h"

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

SINGLE_BATTLE_TEST("Moves: Withdraw halves the damage of the next hit only")
{
    s16 damage[2];
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_WITHDRAW) == EFFECT_TRACKER_STATUS);
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(1); }
    } WHEN {
        TURN { MOVE(player, MOVE_WITHDRAW); MOVE(opponent, MOVE_SCRATCH); }
        TURN { MOVE(opponent, MOVE_SCRATCH); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_WITHDRAW, player);
        MESSAGE("Wobbuffet withdrew to soften the next hit!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SCRATCH, opponent);
        HP_BAR(player, captureDamage: &damage[0]);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SCRATCH, opponent);
        HP_BAR(player, captureDamage: &damage[1]);
    } THEN {
        EXPECT_MUL_EQ(damage[0], Q_4_12(2.0), damage[1]);
    }
}

SINGLE_BATTLE_TEST("Moves: Sharpen hurts attackers that make contact by 1/16, 1/8 then 1/4 of their max HP")
{
    u32 uses;
    s16 damage;
    PARAMETRIZE { uses = 1; }
    PARAMETRIZE { uses = 2; }
    PARAMETRIZE { uses = 3; }
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_SHARPEN) == EFFECT_TRACKER_STATUS);
        ASSUME(MoveMakesContact(MOVE_SCRATCH));
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(1); HP(160); MaxHP(160); }
    } WHEN {
        TURN { MOVE(player, MOVE_SHARPEN); }
        if (uses >= 2)
            TURN { MOVE(player, MOVE_SHARPEN); }
        if (uses >= 3)
            TURN { MOVE(player, MOVE_SHARPEN); }
        TURN { MOVE(opponent, MOVE_SCRATCH); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SCRATCH, opponent);
        HP_BAR(player);
        HP_BAR(opponent, captureDamage: &damage);
        MESSAGE("The opposing Wobbuffet was hurt!");
    } THEN {
        EXPECT_EQ(damage, uses == 1 ? 10 : uses == 2 ? 20 : 40);
    }
}

SINGLE_BATTLE_TEST("Moves: Sharpen fails after three uses")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_SHARPEN); }
        TURN { MOVE(player, MOVE_SHARPEN); }
        TURN { MOVE(player, MOVE_SHARPEN); }
        TURN { MOVE(player, MOVE_SHARPEN); }
    } SCENE {
        MESSAGE("Wobbuffet's body became sharper!");
        MESSAGE("Wobbuffet's body became sharper!");
        MESSAGE("Wobbuffet's body became sharper!");
        MESSAGE("Wobbuffet used Sharpen!");
        MESSAGE("But it failed!");
    }
}

SINGLE_BATTLE_TEST("Moves: Amnesia resets the user's stat changes")
{
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_AMNESIA) == EFFECT_TRACKER_STATUS);
        ASSUME(GetMoveEffect(MOVE_STRING_SHOT) == EFFECT_STAT_CHANGE);
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(1); }
    } WHEN {
        TURN { MOVE(player, MOVE_SWORDS_DANCE); MOVE(opponent, MOVE_STRING_SHOT); }
        TURN { MOVE(player, MOVE_AMNESIA); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_AMNESIA, player);
        MESSAGE("Wobbuffet's stat changes were removed!");
    } THEN {
        for (enum Stat stat = STAT_ATK; stat < NUM_BATTLE_STATS; stat++)
            EXPECT_EQ(player->statStages[stat], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Moves: Amnesia fails if the user has no stat changes")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_AMNESIA); }
    } SCENE {
        MESSAGE("Wobbuffet used Amnesia!");
        MESSAGE("But it failed!");
    }
}

SINGLE_BATTLE_TEST("Moves: Charm lowers the target's higher attacking stat by one stage")
{
    bool32 physical = FALSE;
    PARAMETRIZE { physical = TRUE; }
    PARAMETRIZE { physical = FALSE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Attack(physical ? 150 : 50); SpAttack(physical ? 50 : 150); }
    } WHEN {
        TURN { MOVE(player, MOVE_CHARM); }
    } THEN {
        if (physical)
        {
            EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 1);
            EXPECT_EQ(opponent->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
        }
        else
        {
            EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
            EXPECT_EQ(opponent->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 1);
        }
    }
}

SINGLE_BATTLE_TEST("Moves: Captivate sharply lowers the higher attacking stat of a Pokémon of the other gender")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Gender(MON_MALE); }
        OPPONENT(SPECIES_WOBBUFFET) { Gender(MON_FEMALE); Attack(150); SpAttack(50); }
    } WHEN {
        TURN { MOVE(player, MOVE_CAPTIVATE); }
    } THEN {
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 2);
        EXPECT_EQ(opponent->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Moves: Growth raises Sp. Atk by two instead of one in sun or with Overgrow active")
{
    u32 setup;
    PARAMETRIZE { setup = 0; } // Nothing.
    PARAMETRIZE { setup = 1; } // Sunny Day.
    PARAMETRIZE { setup = 2; } // Overgrow at low HP.
    GIVEN {
        ASSUME(SpeciesHasAbility(SPECIES_TREECKO, ABILITY_OVERGROW));
        PLAYER(SPECIES_TREECKO) { Speed(100); HP(setup == 2 ? 1 : 100); MaxHP(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(1); }
    } WHEN {
        if (setup == 1)
            TURN { MOVE(player, MOVE_SUNNY_DAY); }
        TURN { MOVE(player, MOVE_GROWTH); }
    } THEN {
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(player->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + (setup == 0 ? 1 : 2));
    }
}

SINGLE_BATTLE_TEST("Moves: Haze also removes Focus Energy, Reflect, Light Screen and Mist")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(1); }
    } WHEN {
        TURN { MOVE(player, MOVE_REFLECT); MOVE(opponent, MOVE_FOCUS_ENERGY); }
        TURN { MOVE(player, MOVE_LIGHT_SCREEN); MOVE(opponent, MOVE_MIST); }
        TURN { MOVE(player, MOVE_HAZE); }
    } THEN {
        EXPECT_EQ(gSideStatuses[B_SIDE_PLAYER] & (SIDE_STATUS_REFLECT | SIDE_STATUS_LIGHTSCREEN), 0);
        EXPECT_EQ(gSideStatuses[B_SIDE_OPPONENT] & SIDE_STATUS_MIST, 0);
        EXPECT_EQ((u32)opponent->volatiles.focusEnergy, 0);
    }
}

SINGLE_BATTLE_TEST("Moves: Haze also cures confusion")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(1); }
    } WHEN {
        TURN { MOVE(player, MOVE_CONFUSE_RAY); }
        TURN { MOVE(player, MOVE_HAZE); }
    } THEN {
        EXPECT_EQ((u32)opponent->volatiles.confusionTimer, 0);
    }
}

DOUBLE_BATTLE_TEST("Moves: Smelling Salts raises an ally's Speed by two for five turns and cures its paralysis")
{
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_SMELLING_SALTS) == EFFECT_TRACKER_SMELLING_SALTS);
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_ZIGZAGOON) { Status1(STATUS1_PARALYSIS); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_SMELLING_SALTS, target: playerRight); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SMELLING_SALTS, playerLeft);
        MESSAGE("Zigzagoon was cured of paralysis!");
    } THEN {
        EXPECT_EQ(playerRight->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 2);
        EXPECT_EQ(playerRight->status1 & STATUS1_PARALYSIS, 0);
    }
}

SINGLE_BATTLE_TEST("Moves: Smelling Salts can't be used while active and wears off after five turns")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_SMELLING_SALTS, target: player); }
        TURN { MOVE(player, MOVE_SMELLING_SALTS, target: player); }
        TURN { }
        TURN { }
        TURN { }
    } SCENE {
        MESSAGE("Wobbuffet used Smelling Salts!");
        MESSAGE("Wobbuffet used Smelling Salts!");
        MESSAGE("But it failed!");
        MESSAGE("Wobbuffet's Smelling Salts wore off!");
    } THEN {
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Moves: Charge doubles the power of Electric moves on the next turn only", s16 damage)
{
    u32 turnsAfter;
    PARAMETRIZE { turnsAfter = 0; } // No Charge.
    PARAMETRIZE { turnsAfter = 1; } // Next turn.
    PARAMETRIZE { turnsAfter = 2; } // Two turns later.
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_CHARGE) == EFFECT_TRACKER_STATUS);
        ASSUME(GetMoveType(MOVE_THUNDER_SHOCK) == TYPE_ELECTRIC);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        if (turnsAfter > 0)
            TURN { MOVE(player, MOVE_CHARGE); }
        if (turnsAfter > 1)
            TURN { }
        TURN { MOVE(player, MOVE_THUNDER_SHOCK); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_THUNDER_SHOCK, player);
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(2.0), results[1].damage);
        EXPECT_EQ(results[0].damage, results[2].damage);
    }
}

SINGLE_BATTLE_TEST("Moves: Celebrate raises no stat unless an opponent was knocked out this turn or last turn")
{
    GIVEN {
        PLAYER(SPECIES_ALAKAZAM);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); }
    } THEN {
        EXPECT_EQ(player->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Moves: Celebrate raises the user's highest stat after a knockout")
{
    GIVEN {
        ASSUME(GetSpeciesBaseSpAttack(SPECIES_ALAKAZAM) > GetSpeciesBaseSpeed(SPECIES_ALAKAZAM));
        PLAYER(SPECIES_ALAKAZAM);
        OPPONENT(SPECIES_WOBBUFFET) { HP(1); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_SCRATCH); SEND_OUT(opponent, 1); }
        TURN { MOVE(player, MOVE_CELEBRATE); }
    } THEN {
        EXPECT_EQ(player->statStages[STAT_SPATK], DEFAULT_STAT_STAGE + 1);
    }
}

SINGLE_BATTLE_TEST("Moves: Block only stops the target from escaping until the end of the turn")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_BLOCK); }
    } SCENE {
        MESSAGE("The opposing Wobbuffet can no longer escape!");
    } THEN {
        EXPECT_EQ((u32)opponent->volatiles.escapePrevention, 0);
    }
}

SINGLE_BATTLE_TEST("Moves: Bide can store energy for three turns")
{
    GIVEN {
        ASSUME(GetMoveCategory(MOVE_BIDE) == DAMAGE_CATEGORY_STATUS);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_BIDE, WITH_RNG(RNG_BIDE_TURNS, 3)); MOVE(opponent, MOVE_SCRATCH); }
        TURN { SKIP_TURN(player); MOVE(opponent, MOVE_SCRATCH); }
        TURN { SKIP_TURN(player); MOVE(opponent, MOVE_SCRATCH); }
        TURN { SKIP_TURN(player); }
    } SCENE {
        MESSAGE("Wobbuffet is storing energy!");
        MESSAGE("Wobbuffet is storing energy!");
        MESSAGE("Wobbuffet unleashed its energy!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BIDE, player);
        HP_BAR(opponent);
    }
}

SINGLE_BATTLE_TEST("Moves: Beat Up hits twice and the second hit uses an ally's Attack")
{
    s16 damage[2];
    GIVEN {
        ASSUME(GetMoveStrikeCount(MOVE_BEAT_UP) == 2);
        PLAYER(SPECIES_WOBBUFFET) { Attack(50); }
        PLAYER(SPECIES_WOBBUFFET) { Attack(200); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_BEAT_UP, hit: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BEAT_UP, player);
        HP_BAR(opponent, captureDamage: &damage[0]);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BEAT_UP, player);
        HP_BAR(opponent, captureDamage: &damage[1]);
    } THEN {
        EXPECT_GT(damage[1], damage[0] * 3);
    }
}

SINGLE_BATTLE_TEST("Moves: Present deals a set 50, 100 or 150 HP of damage")
{
    u32 roll;
    PARAMETRIZE { roll = 1; }
    PARAMETRIZE { roll = 2; }
    PARAMETRIZE { roll = 3; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { HP(400); MaxHP(400); }
    } WHEN {
        TURN { MOVE(player, MOVE_PRESENT, WITH_RNG(RNG_PRESENT, roll)); }
    } SCENE {
        HP_BAR(opponent, damage: 50 * roll);
    }
}

SINGLE_BATTLE_TEST("Moves: Present can heal the target by 25%, 50% or 75% of its max HP")
{
    u32 roll;
    PARAMETRIZE { roll = 4; }
    PARAMETRIZE { roll = 5; }
    PARAMETRIZE { roll = 6; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { HP(1); MaxHP(400); }
    } WHEN {
        TURN { MOVE(player, MOVE_PRESENT, WITH_RNG(RNG_PRESENT, roll)); }
    } SCENE {
        HP_BAR(opponent, damage: -100 * (roll - 3));
    }
}

SINGLE_BATTLE_TEST("Moves: Hex deals 50% more damage to a target with a status condition", s16 damage)
{
    u32 status;
    PARAMETRIZE { status = STATUS1_NONE; }
    PARAMETRIZE { status = STATUS1_POISON; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Status1(status); }
    } WHEN {
        TURN { MOVE(player, MOVE_HEX); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(1.5), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Moves: Nightmare doesn't affect a target that is awake")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_NIGHTMARE); }
    } SCENE {
        MESSAGE("Wobbuffet used Nightmare!");
        MESSAGE("It doesn't affect the opposing Wobbuffet…");
        NOT HP_BAR(opponent);
    }
}

SINGLE_BATTLE_TEST("Moves: Nightmare damages a sleeping target and makes it lose 1/8 of its max HP each turn")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { Status1(STATUS1_SLEEP_TURN(3)); HP(400); MaxHP(400); }
    } WHEN {
        TURN { MOVE(player, MOVE_NIGHTMARE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_NIGHTMARE, player);
        HP_BAR(opponent);
        HP_BAR(opponent, damage: 50);
    }
}

SINGLE_BATTLE_TEST("Moves: Uproar lasts 2-3 turns and confuses the user when it ends")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { HP(999); MaxHP(999); }
    } WHEN {
        TURN { MOVE(player, MOVE_UPROAR, WITH_RNG(RNG_UPROAR_TURNS, 2)); }
        TURN { SKIP_TURN(player); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_UPROAR, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_UPROAR, player);
        MESSAGE("Wobbuffet calmed down.");
        MESSAGE("Wobbuffet became confused due to fatigue!");
    } THEN {
        EXPECT_NE((u32)player->volatiles.confusionTimer, 0);
    }
}

SINGLE_BATTLE_TEST("Moves: Muddy Water halves the power of the target's Electric moves", s16 damage)
{
    enum Move move = MOVE_NONE;
    PARAMETRIZE { move = MOVE_SURF; }
    PARAMETRIZE { move = MOVE_MUDDY_WATER; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(1); HP(999); MaxHP(999); }
    } WHEN {
        TURN { MOVE(player, move, hit: TRUE); MOVE(opponent, MOVE_THUNDER_SHOCK); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_THUNDER_SHOCK, opponent);
        HP_BAR(player, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(0.5), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Moves: Rollout raises the user's Speed after each hit")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { HP(999); MaxHP(999); }
    } WHEN {
        TURN { MOVE(player, MOVE_ROLLOUT, hit: TRUE); }
    } THEN {
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
    }
}

SINGLE_BATTLE_TEST("Moves: Rollout's Speed boosts are lost when it ends")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(1); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(100); HP(999); MaxHP(999); }
    } WHEN {
        TURN { MOVE(player, MOVE_ROLLOUT, hit: TRUE); }
        TURN { SKIP_TURN(player); MOVE(opponent, MOVE_PROTECT); }
    } THEN {
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Moves: Sky Attack strikes in one turn when the user's side has a Tailwind")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TAILWIND); }
        TURN { MOVE(player, MOVE_SKY_ATTACK); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TAILWIND, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SKY_ATTACK, player);
        HP_BAR(opponent);
    }
}

SINGLE_BATTLE_TEST("Moves: Waterfall hits taller targets harder", s16 damage)
{
    enum Species species = SPECIES_NONE;
    PARAMETRIZE { species = SPECIES_WHISMUR; } // 0.6 m: 60 power.
    PARAMETRIZE { species = SPECIES_SNORLAX; } // 2.1 m: 120 power.
    GIVEN {
        ASSUME(GetSpeciesHeight(SPECIES_WHISMUR) == 6);
        ASSUME(GetSpeciesHeight(SPECIES_SNORLAX) == 21);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(species) { HP(999); MaxHP(999); SpDefense(100); }
    } WHEN {
        TURN { MOVE(player, MOVE_WATERFALL); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(2.0), results[1].damage);
    }
}


SINGLE_BATTLE_TEST("Moves: Snowball is a special Ice Rollout that raises the user's Speed after each hit")
{
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_SNOWBALL) == EFFECT_ROLLOUT);
        ASSUME(GetMoveType(MOVE_SNOWBALL) == TYPE_ICE);
        ASSUME(GetMoveCategory(MOVE_SNOWBALL) == DAMAGE_CATEGORY_SPECIAL);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { HP(999); MaxHP(999); }
    } WHEN {
        TURN { MOVE(player, MOVE_SNOWBALL, hit: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SNOWBALL, player);
        HP_BAR(opponent);
    } THEN {
        EXPECT_EQ(player->statStages[STAT_SPEED], DEFAULT_STAT_STAGE + 1);
    }
}

DOUBLE_BATTLE_TEST("Moves: Twin Pulse doubles in power right after the ally's Twin Pulse", s16 damage)
{
    enum Move allyMove;
    PARAMETRIZE { allyMove = MOVE_CELEBRATE; }
    PARAMETRIZE { allyMove = MOVE_TWIN_PULSE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        PLAYER(SPECIES_WOBBUFFET) { Speed(50); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(10); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(5); }
    } WHEN {
        TURN {
            MOVE(playerLeft, allyMove, target: opponentRight);
            MOVE(playerRight, MOVE_TWIN_PULSE, target: opponentLeft);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TWIN_PULSE, playerRight);
        HP_BAR(opponentLeft, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(2.0), results[1].damage);
    }
}

DOUBLE_BATTLE_TEST("Moves: Twin Pulse isn't doubled by a foe's Twin Pulse", s16 damage)
{
    enum Move foeMove;
    PARAMETRIZE { foeMove = MOVE_CELEBRATE; }
    PARAMETRIZE { foeMove = MOVE_TWIN_PULSE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(50); }
        PLAYER(SPECIES_WOBBUFFET) { Speed(40); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(5); }
    } WHEN {
        TURN {
            MOVE(opponentLeft, foeMove, target: playerRight);
            MOVE(playerLeft, MOVE_TWIN_PULSE, target: opponentRight);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TWIN_PULSE, playerLeft);
        HP_BAR(opponentRight, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_EQ(results[0].damage, results[1].damage);
    }
}

DOUBLE_BATTLE_TEST("Moves: Pig Jig confuses every other Pokémon and lowers their Sp. Atk")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_PIG_JIG); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PIG_JIG, playerLeft);
    } THEN {
        EXPECT(opponentLeft->volatiles.confusionTimer > 0);
        EXPECT(opponentRight->volatiles.confusionTimer > 0);
        EXPECT(playerRight->volatiles.confusionTimer > 0);
        EXPECT(playerLeft->volatiles.confusionTimer == 0);
        EXPECT_EQ(opponentLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(opponentRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(playerRight->statStages[STAT_SPATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(playerLeft->statStages[STAT_SPATK], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Moves: Thorns hurt grounded foes switching in, more with each layer")
{
    u32 layers, divisor;
    PARAMETRIZE { layers = 1; divisor = 8; }
    PARAMETRIZE { layers = 2; divisor = 6; }
    PARAMETRIZE { layers = 3; divisor = 4; }
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_THORNS) == EFFECT_TRACKER_STATUS);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        for (u32 count = 0; count < layers; count++)
            TURN { MOVE(player, MOVE_THORNS); }
        TURN { SWITCH(opponent, 1); }
    } SCENE {
        s32 maxHP = GetMonData(&OPPONENT_PARTY[1], MON_DATA_MAX_HP);
        for (u32 count = 0; count < layers; count++)
        {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_THORNS, player);
            MESSAGE("Thorns were scattered on the ground all around the opposing side!");
        }
        MESSAGE("2 sent out Wynaut!");
        HP_BAR(opponent, damage: maxHP / divisor);
        MESSAGE("The opposing Wynaut was hurt by the thorns!");
    }
}

SINGLE_BATTLE_TEST("Moves: Thorns fail after 3 layers")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_THORNS); }
        TURN { MOVE(player, MOVE_THORNS); }
        TURN { MOVE(player, MOVE_THORNS); }
        TURN { MOVE(player, MOVE_THORNS); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_THORNS, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_THORNS, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_THORNS, player);
        MESSAGE("Wobbuffet used Thorns!");
        MESSAGE("But it failed!");
    }
}

SINGLE_BATTLE_TEST("Moves: Thorns and Spikes are separate hazards that both hurt")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(player, MOVE_SPIKES); }
        TURN { MOVE(player, MOVE_THORNS); }
        TURN { SWITCH(opponent, 1); }
    } SCENE {
        s32 maxHP = GetMonData(&OPPONENT_PARTY[1], MON_DATA_MAX_HP);
        MESSAGE("2 sent out Wynaut!");
        HP_BAR(opponent, damage: maxHP / 8);
        MESSAGE("The opposing Wynaut was hurt by the spikes!");
        HP_BAR(opponent, damage: maxHP / 8);
        MESSAGE("The opposing Wynaut was hurt by the thorns!");
    }
}

SINGLE_BATTLE_TEST("Moves: Thorns don't hurt Flying-type Pokémon")
{
    GIVEN {
        ASSUME(GetSpeciesType(SPECIES_PIDGEY, 1) == TYPE_FLYING);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_PIDGEY);
    } WHEN {
        TURN { MOVE(player, MOVE_THORNS); }
        TURN { SWITCH(opponent, 1); }
    } SCENE {
        MESSAGE("2 sent out Pidgey!");
        NOT MESSAGE("The opposing Pidgey was hurt by the thorns!");
    }
}

SINGLE_BATTLE_TEST("Moves: Rapid Spin clears Thorns")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_THORNS); }
        TURN { MOVE(player, MOVE_RAPID_SPIN); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_RAPID_SPIN, player);
        MESSAGE("The thorns disappeared from the ground around your side!");
    }
}

SINGLE_BATTLE_TEST("Moves: Banana Peel hurts the next foe to switch in by its weight")
{
    enum Species species;
    u32 divisor;
    PARAMETRIZE { species = SPECIES_PICHU;   divisor = 32; }
    PARAMETRIZE { species = SPECIES_WYNAUT;  divisor = 16; }
    PARAMETRIZE { species = SPECIES_SNORLAX; divisor = 4; }
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_BANANA_PEEL) == EFFECT_TRACKER_STATUS);
        ASSUME(GetSpeciesWeight(SPECIES_PICHU) < 100);
        ASSUME(GetSpeciesWeight(SPECIES_WYNAUT) >= 100 && GetSpeciesWeight(SPECIES_WYNAUT) < 250);
        ASSUME(GetSpeciesWeight(SPECIES_SNORLAX) >= 2000);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(species);
    } WHEN {
        TURN { MOVE(player, MOVE_BANANA_PEEL); }
        TURN { SWITCH(opponent, 1); }
    } SCENE {
        s32 maxHP = GetMonData(&OPPONENT_PARTY[1], MON_DATA_MAX_HP);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BANANA_PEEL, player);
        MESSAGE("A banana peel was left on the ground on the opposing side!");
        HP_BAR(opponent, damage: maxHP / divisor);
    }
}

SINGLE_BATTLE_TEST("Moves: Banana Peel is used up by the first Pokémon it trips")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(player, MOVE_BANANA_PEEL); }
        TURN { SWITCH(opponent, 1); }
        TURN { SWITCH(opponent, 0); }
    } SCENE {
        MESSAGE("The opposing Wynaut slipped on the banana peel!");
        MESSAGE("2 sent out Wobbuffet!");
        NOT MESSAGE("The opposing Wobbuffet slipped on the banana peel!");
    }
}

SINGLE_BATTLE_TEST("Moves: Banana Peel fails if one is already down, and Flying-types step over it")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_PIDGEY);
    } WHEN {
        TURN { MOVE(player, MOVE_BANANA_PEEL); }
        TURN { MOVE(player, MOVE_BANANA_PEEL); }
        TURN { SWITCH(opponent, 1); }
        TURN { SWITCH(opponent, 0); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BANANA_PEEL, player);
        MESSAGE("Wobbuffet used Banana Peel!");
        MESSAGE("But it failed!");
        MESSAGE("2 sent out Pidgey!");
        NOT MESSAGE("The opposing Pidgey slipped on the banana peel!");
        MESSAGE("2 sent out Wobbuffet!");
        MESSAGE("The opposing Wobbuffet slipped on the banana peel!");
    }
}

SINGLE_BATTLE_TEST("Moves: Gobble Up goes first, heals 1/8 of max HP and badly poisons the attacker")
{
    GIVEN {
        ASSUME(GetMovePriority(MOVE_GOBBLE_UP) == 6);
        PLAYER(SPECIES_WOBBUFFET) { Speed(1); HP(100); MaxHP(400); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(100); }
    } WHEN {
        TURN { MOVE(player, MOVE_GOBBLE_UP); MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_GOBBLE_UP, player);
        HP_BAR(player, damage: -50);
        STATUS_ICON(opponent, badPoison: TRUE);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
    }
}

SINGLE_BATTLE_TEST("Moves: Gobble Up fails if the foe doesn't attack")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { HP(100); MaxHP(400); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_GOBBLE_UP); MOVE(opponent, MOVE_GROWL); }
    } SCENE {
        MESSAGE("Wobbuffet used Gobble Up!");
        MESSAGE("But it failed!");
        NOT STATUS_ICON(opponent, badPoison: TRUE);
    }
}

DOUBLE_BATTLE_TEST("Moves: Gobble Up only works on a foe attacking the user")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {
            MOVE(playerLeft, MOVE_GOBBLE_UP);
            MOVE(opponentLeft, MOVE_TACKLE, target: playerRight);
            MOVE(opponentRight, MOVE_TACKLE, target: playerLeft);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_GOBBLE_UP, playerLeft);
        STATUS_ICON(opponentRight, badPoison: TRUE);
    } THEN {
        EXPECT_EQ(opponentLeft->status1, 0);
    }
}

SINGLE_BATTLE_TEST("Moves: Gobble Up still heals when the attacker can't be poisoned")
{
    GIVEN {
        ASSUME(GetSpeciesType(SPECIES_GRIMER, 0) == TYPE_POISON);
        PLAYER(SPECIES_WOBBUFFET) { HP(100); MaxHP(400); }
        OPPONENT(SPECIES_GRIMER);
    } WHEN {
        TURN { MOVE(player, MOVE_GOBBLE_UP); MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_GOBBLE_UP, player);
        HP_BAR(player, damage: -50);
        NOT STATUS_ICON(opponent, badPoison: TRUE);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
    } THEN {
        EXPECT_EQ(opponent->status1, 0);
    }
}

SINGLE_BATTLE_TEST("Moves: Future Guard protects the user two turns after it's used")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_FUTURE_GUARD); }
        TURN { MOVE(opponent, MOVE_TACKLE); }
        TURN { MOVE(opponent, MOVE_TACKLE); }
        TURN { MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_FUTURE_GUARD, player);
        MESSAGE("Wobbuffet foresaw a guard for its place!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
        HP_BAR(player);
        MESSAGE("The opposing Wobbuffet used Tackle!");
        MESSAGE("Wobbuffet protected itself!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
        HP_BAR(player);
    }
}

SINGLE_BATTLE_TEST("Moves: Future Guard protects whichever Pokémon takes the user's place")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_FUTURE_GUARD); }
        TURN { SWITCH(player, 1); }
        TURN { MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        MESSAGE("The opposing Wobbuffet used Tackle!");
        MESSAGE("Wynaut protected itself!");
        NOT HP_BAR(player);
    }
}

SINGLE_BATTLE_TEST("Moves: Future Guard fails while one is already waiting")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_FUTURE_GUARD); }
        TURN { MOVE(player, MOVE_FUTURE_GUARD); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_FUTURE_GUARD, player);
        MESSAGE("Wobbuffet used Future Guard!");
        MESSAGE("But it failed!");
    }
}

SINGLE_BATTLE_TEST("Moves: Protect right after a Future Guard may fail, as if used twice in a row")
{
    PASSES_RANDOMLY(1, (B_PROTECT_FAILURE_RATE < GEN_5 ? 2 : 3), RNG_PROTECT_FAIL);
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_FUTURE_GUARD); }
        TURN { }
        TURN { }
        TURN { MOVE(player, MOVE_PROTECT); MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_PROTECT, player);
        MESSAGE("The opposing Wobbuffet used Tackle!");
        MESSAGE("Wobbuffet protected itself!");
    }
}

DOUBLE_BATTLE_TEST("Moves: the new tracker move animations play without leaking")
{
    enum Move move = MOVE_NONE, allyMove = MOVE_CELEBRATE;
    PARAMETRIZE { move = MOVE_THORNS; }
    PARAMETRIZE { move = MOVE_BANANA_PEEL; }
    PARAMETRIZE { move = MOVE_FUTURE_GUARD; }
    PARAMETRIZE { move = MOVE_PIG_JIG; }
    PARAMETRIZE { move = MOVE_SNOWBALL; }
    PARAMETRIZE { move = MOVE_TWIN_PULSE; }
    PARAMETRIZE { move = MOVE_TWIN_PULSE; allyMove = MOVE_TWIN_PULSE; }
    FORCE_MOVE_ANIM(TRUE);
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(50); }
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(1); HP(9998); MaxHP(9999); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(1); HP(9998); MaxHP(9999); }
    } WHEN {
        TURN {
            MOVE(playerRight, allyMove, target: opponentLeft);
            MOVE(playerLeft, move, target: opponentLeft);
        }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, playerLeft);
    } THEN {
        FORCE_MOVE_ANIM(FALSE);
        EXPECT_EQ(gLoadFail, FALSE);
        EXPECT_EQ(gSpriteAllocs, 0);
    }
}
