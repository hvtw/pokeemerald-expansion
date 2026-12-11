#ifndef GUARD_RANDOM_DUNGEON_H
#define GUARD_RANDOM_DUNGEON_H

#include "constants/random_dungeon.h"

struct MapPosition;

enum RandomDungeonId GetCurrentRandomDungeon(void);
bool32 InRandomDungeon(void);
void GenerateRandomDungeonFloor(u16 *backupMapData, bool32 fromSave);
const u8 *RandomDungeon_GetInteractionScript(struct MapPosition *position);
u32 RandomDungeon_GetFloorCount(enum RandomDungeonId dungeon, u32 day);
void RandomDungeon_GetStairsPosition(s16 *x, s16 *y);

// Specials.
void RandomDungeon_Enter(void);
void RandomDungeon_IsLastFloor(void);
void RandomDungeon_AdvanceFloor(void);

#endif // GUARD_RANDOM_DUNGEON_H
