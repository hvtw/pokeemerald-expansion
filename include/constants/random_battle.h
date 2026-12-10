#ifndef GUARD_CONSTANTS_RANDOM_BATTLE_H
#define GUARD_CONSTANTS_RANDOM_BATTLE_H

// Hack: Trainer Hill random battles (src/random_battle.c). The opponent pool lives in
// src/data/random_battle_trainers.party; every pool trainer is fought as TRAINER_RANDOM_BATTLE.

#define RANDOM_BATTLE_STANDARD            0
#define RANDOM_BATTLE_HIGH_STAKES         1

#define RANDOM_BATTLE_TIER_COUNT          6
#define RANDOM_BATTLE_TRAINERS_PER_TIER   5
// The badge tiers are 0-4; tier 5 is only reachable as a high-stakes match.
#define RANDOM_BATTLE_TOP_BADGE_TIER      4

#define RANDOM_BATTLE_T0_1                0
#define RANDOM_BATTLE_T0_2                1
#define RANDOM_BATTLE_T0_3                2
#define RANDOM_BATTLE_T0_4                3
#define RANDOM_BATTLE_T0_5                4
#define RANDOM_BATTLE_T1_1                5
#define RANDOM_BATTLE_T1_2                6
#define RANDOM_BATTLE_T1_3                7
#define RANDOM_BATTLE_T1_4                8
#define RANDOM_BATTLE_T1_5                9
#define RANDOM_BATTLE_T2_1                10
#define RANDOM_BATTLE_T2_2                11
#define RANDOM_BATTLE_T2_3                12
#define RANDOM_BATTLE_T2_4                13
#define RANDOM_BATTLE_T2_5                14
#define RANDOM_BATTLE_T3_1                15
#define RANDOM_BATTLE_T3_2                16
#define RANDOM_BATTLE_T3_3                17
#define RANDOM_BATTLE_T3_4                18
#define RANDOM_BATTLE_T3_5                19
#define RANDOM_BATTLE_T4_1                20
#define RANDOM_BATTLE_T4_2                21
#define RANDOM_BATTLE_T4_3                22
#define RANDOM_BATTLE_T4_4                23
#define RANDOM_BATTLE_T4_5                24
#define RANDOM_BATTLE_T5_1                25
#define RANDOM_BATTLE_T5_2                26
#define RANDOM_BATTLE_T5_3                27
#define RANDOM_BATTLE_T5_4                28
#define RANDOM_BATTLE_T5_5                29

#define RANDOM_BATTLE_TRAINERS_COUNT      30

// Wagers per tier; winning pays back twice the wager.
#define RANDOM_BATTLE_WAGER_T0            300
#define RANDOM_BATTLE_WAGER_T1            800
#define RANDOM_BATTLE_WAGER_T2            1500
#define RANDOM_BATTLE_WAGER_T3            3000
#define RANDOM_BATTLE_WAGER_T4            5000
#define RANDOM_BATTLE_WAGER_T5            10000

#endif // GUARD_CONSTANTS_RANDOM_BATTLE_H
