#ifndef GUARD_EV_TRAINING_H
#define GUARD_EV_TRAINING_H

#include "constants/ev_training.h"

// Hack: Trainer Hill training room. The player pays EV_TRAINING_COST_PER_EV per EV.
// Returns the highest EVs a stat can be trained to at this level (ignoring items).
u32 GetEVTrainingLevelCap(u32 level);
// How many of the requested EVs can be added to the stat, given level, Power item,
// total EV cap and money; *result gets an EV_TRAINING_* code explaining a 0.
u32 GetEVTrainingAmount(struct Pokemon *mon, enum Stat stat, u32 requested, u32 money, u32 *result);

// TRUE for the Trainer Hill sparring partners, who pay no prize money.
bool32 IsEVSparringTrainer(u32 trainerId);

void EVTraining_Prepare(void);
void EVTraining_Apply(void);

#endif // GUARD_EV_TRAINING_H
