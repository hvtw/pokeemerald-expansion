#ifndef GUARD_TEST_BATTLES_H
#define GUARD_TEST_BATTLES_H

// Temporary: trainers for testing abilities in game (see src/test_battles.c).
const struct Trainer *GetTestBattleTrainer(void);
bool32 IsTestBattleTrainer(u32 trainerId);

#endif // GUARD_TEST_BATTLES_H
