#ifndef GUARD_RANDOM_BATTLE_H
#define GUARD_RANDOM_BATTLE_H

// Hack: Trainer Hill random battles (see src/random_battle.c).
const struct Trainer *GetRandomBattleTrainer(void);
u32 GetRandomBattleBadgeTier(u32 badges);
u32 GetRandomBattleWager(u32 tier);
u32 GetRandomBattleTier(u32 opponent);
u32 PickRandomBattleOpponent(u32 tier, u32 lastOpponent);
bool32 IsRandomBattleTrainer(u32 trainerId);
u32 GetRandomBattlePrize(void);
u32 GetPlayerBadgeCount(void);
void RandomBattle_BufferWagers(void);
void RandomBattle_Start(void);
void RandomBattle_BufferOpponent(void);

#endif // GUARD_RANDOM_BATTLE_H
