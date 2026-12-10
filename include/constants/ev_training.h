#ifndef GUARD_CONSTANTS_EV_TRAINING_H
#define GUARD_CONSTANTS_EV_TRAINING_H

// Hack: Trainer Hill training room (see src/ev_training.c).
#define EV_TRAINING_COST_PER_EV     1000

// Hack: Trainer Hill sparring partners (TRAINER_EV_*) charge this per match and pay
// no prize money. A match gives about 3 EVs, so this is about a third of the coach price.
#define EV_SPARRING_FEE             1000

// Up to this many EVs in a stat at any level; Pokémon need EV_TRAINING_LEVEL_MID to go
// past it and EV_TRAINING_LEVEL_HIGH to reach EV_TRAINING_HIGH_EVS or more.
#define EV_TRAINING_LOW_EVS         100
#define EV_TRAINING_HIGH_EVS        200
#define EV_TRAINING_LEVEL_MID       20
#define EV_TRAINING_LEVEL_HIGH      40

// Amount choice meaning "as many as possible".
#define EV_TRAINING_AMOUNT_MAX      999

// Results of EVTraining_Prepare (VAR_RESULT).
#define EV_TRAINING_OK              0
#define EV_TRAINING_EGG             1
#define EV_TRAINING_LEVEL_TOO_LOW   2
#define EV_TRAINING_TOTAL_FULL      3
#define EV_TRAINING_NO_MONEY        4

#endif // GUARD_CONSTANTS_EV_TRAINING_H
