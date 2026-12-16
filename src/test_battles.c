#include "global.h"
#include "battle.h"
#include "data.h"
#include "event_data.h"
#include "test_battles.h"
#include "constants/abilities.h"
#include "constants/battle_ai.h"
#include "constants/items.h"
#include "constants/moves.h"
#include "constants/opponents.h"
#include "constants/test_battles.h"
#include "constants/trainers.h"

// Temporary: trainers in Mossdeep's Space Center for testing abilities in game (Mutation, Director,
// Side-Mounting, Reef Refuge). Remove with the trainers when the user is done testing.

static const struct Trainer sTestBattleTrainers[DIFFICULTY_COUNT][TEST_BATTLE_TRAINERS_COUNT] =
{
#include "data/test_battle_trainers.h"
};

const struct Trainer *GetTestBattleTrainer(void)
{
    u32 opponent = VarGet(VAR_TEST_BATTLE_OPPONENT);

    if (opponent >= TEST_BATTLE_TRAINERS_COUNT)
        opponent = 0;
    return &sTestBattleTrainers[DIFFICULTY_NORMAL][opponent];
}

bool32 IsTestBattleTrainer(u32 trainerId)
{
    return !IS_FRLG && trainerId == TRAINER_TEST_BATTLE;
}
