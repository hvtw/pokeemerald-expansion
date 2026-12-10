#include "global.h"
#include "test/test.h"
#include "data.h"
#include "event_data.h"
#include "random_battle.h"
#include "constants/random_battle.h"

TEST("Random battle: the opponent tier follows the badge count")
{
    u32 badges = 0, tier = 0;
    PARAMETRIZE { badges = 0; tier = 0; }
    PARAMETRIZE { badges = 1; tier = 0; }
    PARAMETRIZE { badges = 2; tier = 1; }
    PARAMETRIZE { badges = 5; tier = 2; }
    PARAMETRIZE { badges = 7; tier = 3; }
    PARAMETRIZE { badges = 8; tier = 4; }
    EXPECT_EQ(GetRandomBattleBadgeTier(badges), tier);
}

TEST("Random battle: opponents come from the chosen tier and never repeat in a row")
{
    u32 tier, last, opponent;
    for (tier = 0; tier < RANDOM_BATTLE_TIER_COUNT; tier++)
    {
        last = tier * RANDOM_BATTLE_TRAINERS_PER_TIER;
        for (u32 i = 0; i < 20; i++)
        {
            opponent = PickRandomBattleOpponent(tier, last);
            EXPECT_NE(opponent, last);
            EXPECT_EQ(GetRandomBattleTier(opponent), tier);
            last = opponent;
        }
    }
}

TEST("Random battle: winning pays back twice the wager")
{
    VarSet(VAR_RANDOM_BATTLE_OPPONENT, RANDOM_BATTLE_T0_3);
    EXPECT_EQ(GetRandomBattlePrize(), 2 * RANDOM_BATTLE_WAGER_T0);
    VarSet(VAR_RANDOM_BATTLE_OPPONENT, RANDOM_BATTLE_T5_1);
    EXPECT_EQ(GetRandomBattlePrize(), 2 * RANDOM_BATTLE_WAGER_T5);
}

TEST("Random battle: TRAINER_RANDOM_BATTLE is the trainer picked at the desk")
{
    VarSet(VAR_RANDOM_BATTLE_OPPONENT, RANDOM_BATTLE_T0_1);
    EXPECT(IsRandomBattleTrainer(TRAINER_RANDOM_BATTLE));
    EXPECT_EQ(GetTrainerStructFromId(TRAINER_RANDOM_BATTLE), GetRandomBattleTrainer());
    EXPECT_GT(GetTrainerPartySizeFromId(TRAINER_RANDOM_BATTLE), 0);
    VarSet(VAR_RANDOM_BATTLE_OPPONENT, RANDOM_BATTLE_T5_1);
    EXPECT_EQ(GetTrainerPartySizeFromId(TRAINER_RANDOM_BATTLE), 6);
}
