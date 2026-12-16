#ifndef GUARD_CONSTANTS_TEST_BATTLES_H
#define GUARD_CONSTANTS_TEST_BATTLES_H

// Temporary: trainers in Mossdeep's Space Center for testing abilities in game (src/test_battles.c).
// Every one is fought as TRAINER_TEST_BATTLE, which GetTrainerStructFromId redirects to the trainer
// in VAR_TEST_BATTLE_OPPONENT. Vanilla's unused TRAINER_GRUNT_UNUSED stands in, as every trainer ID
// is taken (Emerald only: it's a real trainer in FireRed/LeafGreen).
#define TRAINER_TEST_BATTLE           TRAINER_GRUNT_UNUSED

#define TEST_BATTLE_MUTATION          0
#define TEST_BATTLE_DIRECTOR          1
#define TEST_BATTLE_SIDE_MOUNTING     2
#define TEST_BATTLE_REEF_REFUGE       3
#define TEST_BATTLE_ZINNIA            4
#define TEST_BATTLE_TRAINERS_COUNT    5

#endif // GUARD_CONSTANTS_TEST_BATTLES_H
