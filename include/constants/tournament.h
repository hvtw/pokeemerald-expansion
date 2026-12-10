#ifndef GUARD_CONSTANTS_TOURNAMENT_H
#define GUARD_CONSTANTS_TOURNAMENT_H

// Hack: Trainer Hill tournaments (src/tournament.c), run from the Battle Hall desk.
// Each cup is three matches in a row against random trainers from its pool
// (src/data/tournament_trainers.party): two from the regular pool, then a finalist
// from the cup's finals pool. Every pool trainer is fought as TRAINER_TOURNAMENT.

#define TOURNAMENT_CUP_ROOKIE       0
#define TOURNAMENT_CUP_CHALLENGER   1
#define TOURNAMENT_CUP_ACE          2
#define TOURNAMENT_CUP_VETERAN      3
#define TOURNAMENT_CUP_OPEN         4
#define TOURNAMENT_CUP_COUNT        5

#define TOURNAMENT_ROUNDS           3

// Script results.
#define TOURNAMENT_PARTY_OK             0
#define TOURNAMENT_PARTY_OVER_CAP       1
#define TOURNAMENT_PARTY_TOO_FEW        2
#define TOURNAMENT_PARTY_NO_MONEY       3

#define TOURNAMENT_PRIZE_ITEM           0
#define TOURNAMENT_PRIZE_EGG            1
#define TOURNAMENT_PRIZE_EGG_STORED     2

// Pool layout: each cup has five regular trainers, then three finalists.
#define TOURNAMENT_REGULARS_PER_CUP     5
#define TOURNAMENT_FINALISTS_PER_CUP    3
#define TOURNAMENT_TRAINERS_PER_CUP     (TOURNAMENT_REGULARS_PER_CUP + TOURNAMENT_FINALISTS_PER_CUP)
#define TOURNAMENT_TRAINERS_COUNT       (TOURNAMENT_CUP_COUNT * TOURNAMENT_TRAINERS_PER_CUP)

#define TOURNAMENT_ROOKIE_1             0
#define TOURNAMENT_ROOKIE_2             1
#define TOURNAMENT_ROOKIE_3             2
#define TOURNAMENT_ROOKIE_4             3
#define TOURNAMENT_ROOKIE_5             4
#define TOURNAMENT_ROOKIE_FINAL_1       5
#define TOURNAMENT_ROOKIE_FINAL_2       6
#define TOURNAMENT_ROOKIE_FINAL_3       7
#define TOURNAMENT_CHALLENGER_1         8
#define TOURNAMENT_CHALLENGER_2         9
#define TOURNAMENT_CHALLENGER_3         10
#define TOURNAMENT_CHALLENGER_4         11
#define TOURNAMENT_CHALLENGER_5         12
#define TOURNAMENT_CHALLENGER_FINAL_1   13
#define TOURNAMENT_CHALLENGER_FINAL_2   14
#define TOURNAMENT_CHALLENGER_FINAL_3   15
#define TOURNAMENT_ACE_1                16
#define TOURNAMENT_ACE_2                17
#define TOURNAMENT_ACE_3                18
#define TOURNAMENT_ACE_4                19
#define TOURNAMENT_ACE_5                20
#define TOURNAMENT_ACE_FINAL_1          21
#define TOURNAMENT_ACE_FINAL_2          22
#define TOURNAMENT_ACE_FINAL_3          23
#define TOURNAMENT_VETERAN_1            24
#define TOURNAMENT_VETERAN_2            25
#define TOURNAMENT_VETERAN_3            26
#define TOURNAMENT_VETERAN_4            27
#define TOURNAMENT_VETERAN_5            28
#define TOURNAMENT_VETERAN_FINAL_1      29
#define TOURNAMENT_VETERAN_FINAL_2      30
#define TOURNAMENT_VETERAN_FINAL_3      31
#define TOURNAMENT_OPEN_1               32
#define TOURNAMENT_OPEN_2               33
#define TOURNAMENT_OPEN_3               34
#define TOURNAMENT_OPEN_4               35
#define TOURNAMENT_OPEN_5               36
#define TOURNAMENT_OPEN_FINAL_1         37
#define TOURNAMENT_OPEN_FINAL_2         38
#define TOURNAMENT_OPEN_FINAL_3         39

#endif // GUARD_CONSTANTS_TOURNAMENT_H
