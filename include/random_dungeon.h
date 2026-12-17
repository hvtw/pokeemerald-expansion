#ifndef GUARD_RANDOM_DUNGEON_H
#define GUARD_RANDOM_DUNGEON_H

#include "constants/random_dungeon.h"

struct MapPosition;
struct Trainer;

enum RandomDungeonId GetCurrentRandomDungeon(void);
bool32 InRandomDungeon(void);
void GenerateRandomDungeonFloor(u16 *backupMapData, bool32 fromSave);
const u8 *RandomDungeon_GetInteractionScript(struct MapPosition *position);
u32 RandomDungeon_GetFloorCount(enum RandomDungeonId dungeon, u32 day);
void RandomDungeon_GetStairsPosition(s16 *x, s16 *y);
void RandomDungeon_GetEntrancePosition(s16 *x, s16 *y);
void RandomDungeon_SetArriveAtExit(bool32 arriveAtExit);
const u8 *RandomDungeon_GetStepScript(struct MapPosition *position);
bool32 RandomDungeon_CanDig(void);
bool32 RandomDungeon_IsDarkFloor(void);
u32 RandomDungeon_GetObjectEventCount(void);
u32 RandomDungeon_CountPinwheels(void);
u32 RandomDungeon_GetPinwheelsBroken(void);
u32 RandomDungeon_GetEncounterRate(void);
bool32 RandomDungeon_ChooseWildMon(u16 *species, u8 *level);
bool32 RandomDungeon_ChooseWaterMon(u16 *species, u8 *level);
bool32 RandomDungeon_HasFishingMons(void);
bool32 RandomDungeon_ChooseFishingMon(u32 rod, u16 *species, u8 *level);
const struct Trainer *GetRandomDungeonTrainer(void);
bool32 IsRandomDungeonTrainer(u32 trainerId);
bool32 RandomDungeon_IsTrainerBeaten(u32 objectEventId);
void RandomDungeon_MarkTrainerBeaten(void);
void RandomDungeon_SetupRewardRoom(void);
void RandomDungeon_SetRewardItem(void);
void RandomDungeon_CreateRewardMon(void);
void RandomDungeon_MarkRewardClaimed(void);
void RandomDungeon_LeaveRewardRoom(void);
void RandomDungeon_ReturnFromRewardRoom(void);
void RandomDungeon_ClearRecords(void);
void RandomDungeon_SetFirstRunsDone(void);
void RandomDungeon_StartNewDay(enum RandomDungeonId dungeon, u16 day);
const u8 *RandomDungeon_GetTrainerScript(void);
void RandomDungeon_OnMapLoad(void);
u32 RandomDungeon_GetPuzzleCount(void);
u32 RandomDungeon_CountWallSteps(void);
void RandomDungeon_GetPuzzleOrigin(u32 i, s16 *x, s16 *y, bool32 *full);
bool32 RandomDungeon_IsPuzzleTile(s16 x, s16 y);
bool32 RandomDungeon_IsPuzzleChunkAt(s16 x, s16 y);
bool32 RandomDungeon_CheckGatePuzzles(u32 *fewestPresses);
enum BoulderPush
{
    BOULDER_PUSH_DEFAULT, // Not a dungeon puzzle's boulder: the usual rules.
    BOULDER_PUSH_ALLOW,
    BOULDER_PUSH_DENY,
};
struct ObjectEvent;
struct MapPosition;
enum BoulderPush RandomDungeon_CheckBoulderPush(const struct ObjectEvent *boulder, s16 toX, s16 toY);
u32 RandomDungeon_GetDuneSlide(const struct ObjectEvent *dune, u32 direction);
void RandomDungeon_OnBoulderPushed(struct ObjectEvent *boulder);
const u8 *RandomDungeon_GetHiddenItemScript(struct MapPosition *position);
u32 RandomDungeon_GetHiddenItems(s16 *xs, s16 *ys);
void RandomDungeon_OnHiddenItemFound(u16 flag);
bool32 RandomDungeon_CheckBoulderPuzzles(u32 *count);
bool32 RandomDungeon_CheckQuicksandPuzzles(u32 *count, u32 *fewestSteps);
void RandomDungeon_OnFrame(void);
void RandomDungeon_SetCrustTimer(u32 frames);
bool32 RandomDungeon_CheckCrustPuzzles(u32 *count);
u32 RandomDungeon_GetHMGate(s16 *xs, s16 *ys);
bool32 RandomDungeon_CanPushHeavyCrate(s16 fromX, s16 fromY, s16 toX, s16 toY, s16 playerX, s16 playerY);
u16 RandomDungeon_GetFacilityObject(u16 metatileId);
bool32 RandomDungeon_CheckVentPuzzles(u32 *fewestMoves);

extern u8 gRandomDungeonVentMovement[];

// Specials.
void RandomDungeon_Enter(void);
void RandomDungeon_IsFirstFloor(void);
void RandomDungeon_IsLastFloor(void);
void RandomDungeon_GoBack(void);
void RandomDungeon_SetItemFromLastTalked(void);
void RandomDungeon_MarkItemTaken(void);
void RandomDungeon_AdvanceFloor(void);
void RandomDungeon_FallThroughFloor(void);

#endif // GUARD_RANDOM_DUNGEON_H
