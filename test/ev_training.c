#include "global.h"
#include "test/test.h"
#include "ev_rules.h"
#include "ev_training.h"
#include "pokemon.h"

// Hack: Trainer Hill training room. Up to 100 EVs at any level, 101-199 from Lv. 20,
// 200+ from Lv. 40, up to 300 per stat and 1000 in total; no Power item needed.

static void CreateTrainee(struct Pokemon *mon, u32 level, enum Item item, u32 atkEVs)
{
    CreateMon(mon, SPECIES_WOBBUFFET, level, 0, OTID_STRUCT_PLAYER_ID);
    SetMonData(mon, MON_DATA_HELD_ITEM, &item);
    SetMonEV(mon, STAT_ATK, atkEVs);
}

TEST("EV training: level caps")
{
    EXPECT_EQ(GetEVTrainingLevelCap(1), 100);
    EXPECT_EQ(GetEVTrainingLevelCap(19), 100);
    EXPECT_EQ(GetEVTrainingLevelCap(20), 199);
    EXPECT_EQ(GetEVTrainingLevelCap(39), 199);
    EXPECT_EQ(GetEVTrainingLevelCap(40), MAX_PER_STAT_EVS);
}

TEST("EV training: amount is limited by level, total and money, not the Power item")
{
    struct Pokemon mon;
    u32 level = 50, atkEVs = 0, money = 999999, requested = EV_TRAINING_AMOUNT_MAX;
    u32 expectedAmount, expectedResult, result;
    enum Item item = ITEM_POWER_BRACER;
    PARAMETRIZE { level = 5;                        expectedAmount = 100; expectedResult = EV_TRAINING_OK; }
    PARAMETRIZE { level = 25;                       expectedAmount = 199; expectedResult = EV_TRAINING_OK; }
    PARAMETRIZE { level = 25; atkEVs = 199;         expectedAmount = 0;   expectedResult = EV_TRAINING_LEVEL_TOO_LOW; }
    PARAMETRIZE { level = 5;  atkEVs = 100;         expectedAmount = 0;   expectedResult = EV_TRAINING_LEVEL_TOO_LOW; }
    PARAMETRIZE {                                   expectedAmount = 300; expectedResult = EV_TRAINING_OK; }
    PARAMETRIZE { item = ITEM_NONE;                 expectedAmount = 300; expectedResult = EV_TRAINING_OK; }
    PARAMETRIZE { item = ITEM_NONE; atkEVs = 100;   expectedAmount = 200; expectedResult = EV_TRAINING_OK; }
    PARAMETRIZE { money = 25500;                    expectedAmount = 25;  expectedResult = EV_TRAINING_OK; }
    PARAMETRIZE { money = 999;                      expectedAmount = 0;   expectedResult = EV_TRAINING_NO_MONEY; }
    PARAMETRIZE { requested = 10;                   expectedAmount = 10;  expectedResult = EV_TRAINING_OK; }
    CreateTrainee(&mon, level, item, atkEVs);
    EXPECT_EQ(GetEVTrainingAmount(&mon, STAT_ATK, requested, money, &result), expectedAmount);
    EXPECT_EQ(result, expectedResult);
}

TEST("EV training: total EVs stop at 1000")
{
    struct Pokemon mon;
    u32 result;
    CreateTrainee(&mon, 50, ITEM_POWER_BRACER, 0);
    SetMonEV(&mon, STAT_HP, 300);
    SetMonEV(&mon, STAT_DEF, 300);
    SetMonEV(&mon, STAT_SPEED, 300);
    EXPECT_EQ(GetEVTrainingAmount(&mon, STAT_ATK, EV_TRAINING_AMOUNT_MAX, 999999, &result), 100);
    SetMonEV(&mon, STAT_SPATK, 100);
    EXPECT_EQ(GetEVTrainingAmount(&mon, STAT_ATK, EV_TRAINING_AMOUNT_MAX, 999999, &result), 0);
    EXPECT_EQ(result, EV_TRAINING_TOTAL_FULL);
}

TEST("EV sparring: only the Trainer Hill sparring partners skip prize money")
{
    EXPECT(IsEVSparringTrainer(TRAINER_EV_HP));
    EXPECT(IsEVSparringTrainer(TRAINER_EV_SPEED));
    EXPECT(!IsEVSparringTrainer(TRAINER_EV_HP - 1));
    EXPECT(!IsEVSparringTrainer(TRAINER_EV_SPEED + 1));
}
