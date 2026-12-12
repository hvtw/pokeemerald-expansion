#include "global.h"
#include "event_data.h"
#include "event_scripts.h"
#include "fieldmap.h"
#include "malloc.h"
#include "overworld.h"
#include "pokemon.h"
#include "data.h"
#include "random_dungeon.h"
#include "string_util.h"
#include "test/test.h"
#include "constants/event_objects.h"
#include "constants/flags.h"
#include "constants/items.h"
#include "constants/maps.h"
#include "constants/opponents.h"
#include "constants/trainer_types.h"

// Hack: randomly generated dungeons (src/random_dungeon.c).

static void LoadDungeonFloor(u16 map, u32 day, u32 floor)
{
    RandomDungeon_SetArriveAtExit(FALSE);
    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(map), MAP_NUM(map));
    VarSet(VAR_RANDOM_DUNGEON_DAY, day);
    VarSet(VAR_RANDOM_DUNGEON_FLOOR, floor);
    InitRandomDungeonMap(FALSE);
}

static bool32 IsOpen(s32 x, s32 y)
{
    s32 w = gBackupMapLayout.width - MAP_OFFSET_W, h = gBackupMapLayout.height - MAP_OFFSET_H;
    if (x < 0 || y < 0 || x >= w || y >= h)
        return FALSE;
    return MapGridGetCollisionAt(x + MAP_OFFSET, y + MAP_OFFSET) == 0;
}

// Flood fill from the player; returns how many open tiles were reached and
// whether the tile below the way down was one of them.
static u32 CountReachable(bool32 *stairsReached, u32 *openTiles)
{
    s32 w = gBackupMapLayout.width - MAP_OFFSET_W, h = gBackupMapLayout.height - MAP_OFFSET_H;
    u8 *seen = AllocZeroed(w * h);
    u16 *queue = Alloc(w * h * sizeof(u16));
    u32 head = 0, tail = 0, count = 0;
    s16 stairsX, stairsY;
    s32 x, y;

    RandomDungeon_GetStairsPosition(&stairsX, &stairsY);
    *stairsReached = FALSE;
    *openTiles = 0;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
            if (IsOpen(x, y))
                (*openTiles)++;

    x = gSaveBlock1Ptr->pos.x;
    y = gSaveBlock1Ptr->pos.y;
    if (IsOpen(x, y))
    {
        seen[y * w + x] = TRUE;
        queue[tail++] = y * w + x;
    }
    while (head < tail)
    {
        static const s8 dirs[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
        u32 i, pos = queue[head++];
        x = pos % w;
        y = pos / w;
        count++;
        if (x >= stairsX && x <= stairsX + 1 && y == stairsY + 1)
            *stairsReached = TRUE;
        for (i = 0; i < 4; i++)
        {
            s32 nx = x + dirs[i][0], ny = y + dirs[i][1];
            if (IsOpen(nx, ny) && !seen[ny * w + nx])
            {
                seen[ny * w + nx] = TRUE;
                queue[tail++] = ny * w + nx;
            }
        }
    }
    Free(seen);
    Free(queue);
    return count;
}

TEST("Random dungeon: every open tile and the way down can be reached from the start")
{
    u32 day, floor;

    for (day = 0; day < 8; day++)
    {
        for (floor = 0; floor < 5; floor++)
        {
            bool32 stairsReached;
            u32 openTiles, reached;

            LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, day * 37 + 1, floor);
            reached = CountReachable(&stairsReached, &openTiles);
            EXPECT_EQ(reached, openTiles);
            EXPECT(stairsReached);
        }
    }
}

TEST("Random dungeon: every floor has a way in, and the player starts in front of it")
{
    u32 day, floor;

    for (day = 0; day < 8; day++)
    {
        for (floor = 0; floor < 5; floor++)
        {
            s16 x, y;

            LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, day * 53 + 7, floor);
            RandomDungeon_GetEntrancePosition(&x, &y);
            EXPECT_GE(x, 0);
            EXPECT_EQ(gSaveBlock1Ptr->pos.x, x);
            EXPECT_EQ(gSaveBlock1Ptr->pos.y, y + 1);
            EXPECT_EQ(MapGridGetCollisionAt(x + MAP_OFFSET, y + MAP_OFFSET), 0);
        }
    }
}

TEST("Random dungeon: coming back up a floor puts the player in front of its way down")
{
    s16 x, y;

    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(MAP_RANDOM_DUNGEON_FOREST), MAP_NUM(MAP_RANDOM_DUNGEON_FOREST));
    VarSet(VAR_RANDOM_DUNGEON_DAY, 99);
    VarSet(VAR_RANDOM_DUNGEON_FLOOR, 1);
    RandomDungeon_SetArriveAtExit(TRUE);
    InitRandomDungeonMap(FALSE);
    RandomDungeon_SetArriveAtExit(FALSE);
    RandomDungeon_GetStairsPosition(&x, &y);
    EXPECT_EQ(gSaveBlock1Ptr->pos.x, x);
    EXPECT_EQ(gSaveBlock1Ptr->pos.y, y + 1);
}

TEST("Random dungeon: Escape Rope works in the woods, Dig doesn't")
{
    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(MAP_RANDOM_DUNGEON_FOREST), MAP_NUM(MAP_RANDOM_DUNGEON_FOREST));
    EXPECT(gMapHeader.allowEscaping);
    EXPECT(!RandomDungeon_CanDig());
}

TEST("Random dungeon: a floor is the same every time it's generated on the same day")
{
    u32 i, size;
    u16 *first;

    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, 123, 2);
    size = gBackupMapLayout.width * gBackupMapLayout.height;
    first = Alloc(size * sizeof(u16));
    memcpy(first, gBackupMapLayout.map, size * sizeof(u16));
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, 123, 2);
    EXPECT_EQ(gBackupMapLayout.width * gBackupMapLayout.height, size);
    for (i = 0; i < size; i++)
    {
        if (first[i] != gBackupMapLayout.map[i])
            break;
    }
    EXPECT_EQ(i, size);
    Free(first);
}

TEST("Random dungeon: different days give different floors")
{
    u32 i, size, differences = 0;
    u16 *first;

    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, 10, 0);
    size = gBackupMapLayout.width * gBackupMapLayout.height;
    first = Alloc(sizeof(sBackupMapData));
    memcpy(first, gBackupMapLayout.map, sizeof(sBackupMapData));
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, 11, 0);
    for (i = 0; i < size; i++)
    {
        if (first[i] != gBackupMapLayout.map[i])
            differences++;
    }
    EXPECT_GT(differences, 0);
    Free(first);
}

TEST("Random dungeon: Petalburg Woods has 3 to 5 floors")
{
    u32 day;

    for (day = 0; day < 50; day++)
    {
        u32 floors = RandomDungeon_GetFloorCount(RANDOM_DUNGEON_PETALBURG_WOODS, day);
        EXPECT_GE(floors, 3);
        EXPECT_LE(floors, 5);
    }
}

TEST("Random dungeon: the cave in Petalburg Woods leads in, and the exit tile in front of it is open")
{
    u32 i;
    bool32 found = FALSE;

    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(MAP_PETALBURG_WOODS), MAP_NUM(MAP_PETALBURG_WOODS));
    InitMap();
    for (i = 0; i < gMapHeader.events->coordEventCount; i++)
    {
        const struct CoordEvent *event = &gMapHeader.events->coordEvents[i];
        if (event->x == 43 && event->y == 12 && event->script == PetalburgWoods_EventScript_RandomDungeonEntrance)
            found = TRUE;
    }
    EXPECT(found);
    EXPECT_EQ(MapGridGetCollisionAt(43 + MAP_OFFSET, 12 + MAP_OFFSET), 0);
    EXPECT_EQ(MapGridGetCollisionAt(43 + MAP_OFFSET, 13 + MAP_OFFSET), 0);
}

TEST("Random dungeon: item balls and trainers never block the way")
{
    u32 day, floor;

    for (day = 0; day < 6; day++)
    {
        for (floor = 0; floor < 5; floor++)
        {
            bool32 stairsReached;
            u32 i, openTiles, count = RandomDungeon_GetObjectEventCount();

            VarSet(VAR_RANDOM_DUNGEON_ITEMS_LO, 0);
            VarSet(VAR_RANDOM_DUNGEON_ITEMS_HI, 0);
            LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, day * 71 + 3, floor);
            count = RandomDungeon_GetObjectEventCount();
            EXPECT_GE(count, 1);
            EXPECT_LE(count, RANDOM_DUNGEON_MAX_ITEMS_PER_FLOOR + RANDOM_DUNGEON_MAX_TRAINERS_PER_FLOOR);
            for (i = 0; i < count; i++)
            {
                const struct ObjectEventTemplate *template = &gSaveBlock1Ptr->objectEventTemplates[i];
                EXPECT_EQ(MapGridGetCollisionAt(template->x + MAP_OFFSET, template->y + MAP_OFFSET), 0);
                MapGridSetMetatileEntryAt(template->x + MAP_OFFSET, template->y + MAP_OFFSET,
                    MapGridGetMetatileIdAt(template->x + MAP_OFFSET, template->y + MAP_OFFSET) | MAPGRID_COLLISION_MASK);
            }
            EXPECT_EQ(CountReachable(&stairsReached, &openTiles), openTiles);
            EXPECT(stairsReached);
        }
    }
}

TEST("Random dungeon: a picked-up item stays gone and the others stay put")
{
    u32 i, count;
    s16 x[RANDOM_DUNGEON_MAX_ITEMS_PER_FLOOR], y[RANDOM_DUNGEON_MAX_ITEMS_PER_FLOOR];

    VarSet(VAR_RANDOM_DUNGEON_ITEMS_LO, 0);
    VarSet(VAR_RANDOM_DUNGEON_ITEMS_HI, 0);
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, 200, 1);
    count = RandomDungeon_GetObjectEventCount();
    EXPECT_GE(count, 2);
    for (i = 0; i < count; i++)
    {
        x[i] = gSaveBlock1Ptr->objectEventTemplates[i].x;
        y[i] = gSaveBlock1Ptr->objectEventTemplates[i].y;
    }
    gSpecialVar_LastTalked = 1;
    RandomDungeon_MarkItemTaken();
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, 200, 1);
    EXPECT_EQ(RandomDungeon_GetObjectEventCount(), count - 1);
    for (i = 1; i < count; i++)
    {
        EXPECT_EQ(gSaveBlock1Ptr->objectEventTemplates[i - 1].x, x[i]);
        EXPECT_EQ(gSaveBlock1Ptr->objectEventTemplates[i - 1].y, y[i]);
        // Each item keeps the flag that hides it once picked up.
        if (gSaveBlock1Ptr->objectEventTemplates[i - 1].graphicsId == OBJ_EVENT_GFX_ITEM_BALL)
            EXPECT_EQ(gSaveBlock1Ptr->objectEventTemplates[i - 1].flagId, FLAG_TEMP_11 + i);
    }
    VarSet(VAR_RANDOM_DUNGEON_ITEMS_LO, 0);
}

TEST("Random dungeon: wild Pokémon levels follow the party within Lv. 7-20")
{
    u32 partyLevel, expectedMin = 0, expectedMax = 0, floor = 0;
    u32 i;

    PARAMETRIZE { partyLevel = 5;  floor = 0; expectedMin = 7;  expectedMax = 7; }
    PARAMETRIZE { partyLevel = 12; floor = 0; expectedMin = 9;  expectedMax = 11; }
    PARAMETRIZE { partyLevel = 12; floor = 3; expectedMin = 12; expectedMax = 14; }
    PARAMETRIZE { partyLevel = 50; floor = 0; expectedMin = 20; expectedMax = 20; }

    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 5, 0, OTID_STRUCT_PLAYER_ID);
    CreateMon(&gParties[B_TRAINER_PLAYER][1], SPECIES_WOBBUFFET, partyLevel, 0, OTID_STRUCT_PLAYER_ID);
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, 1, floor);
    for (i = 0; i < 30; i++)
    {
        u16 species;
        u8 level;

        EXPECT(RandomDungeon_ChooseWildMon(&species, &level));
        EXPECT_NE(species, SPECIES_NONE);
        EXPECT_GE(level, expectedMin);
        EXPECT_LE(level, expectedMax);
    }
}

TEST("Random dungeon: the first floor has only basic items")
{
    u32 day, i;

    VarSet(VAR_RANDOM_DUNGEON_ITEMS_LO, 0);
    VarSet(VAR_RANDOM_DUNGEON_ITEMS_HI, 0);
    for (day = 0; day < 20; day++)
    {
        LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, day * 13 + 5, 0);
        for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
        {
            if (gSaveBlock1Ptr->objectEventTemplates[i].graphicsId != OBJ_EVENT_GFX_ITEM_BALL)
                continue;
            gSpecialVar_LastTalked = i + 1;
            RandomDungeon_SetItemFromLastTalked();
            EXPECT_NE(gSpecialVar_0x8000, ITEM_NONE);
            EXPECT_NE(gSpecialVar_0x8000, ITEM_REVIVE);
            EXPECT_NE(gSpecialVar_0x8000, ITEM_ULTRA_BALL);
            EXPECT_NE(gSpecialVar_0x8000, ITEM_RARE_CANDY);
            EXPECT_NE(gSpecialVar_0x8000, ITEM_ELIXIR);
            EXPECT_NE(gSpecialVar_0x8000, ITEM_PP_UP);
        }
    }
}

TEST("Random dungeon: evolved Pokémon don't appear on the first floor")
{
    u32 i;

    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 15, 0, OTID_STRUCT_PLAYER_ID);
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, 1, 0);
    for (i = 0; i < 200; i++)
    {
        u16 species;
        u8 level;

        RandomDungeon_ChooseWildMon(&species, &level);
        EXPECT_NE(species, SPECIES_RAICHU);
        EXPECT_NE(species, SPECIES_SHIFTRY);
        EXPECT_NE(species, SPECIES_PIKACHU);
        EXPECT_NE(species, SPECIES_NUZLEAF);
        EXPECT_NE(species, SPECIES_PARAS);
    }
}

// Points gSelectedObjectEvent at the floor's n-th trainer, the way talking to them
// or being spotted does; returns FALSE if the floor has fewer.
static bool32 SelectDungeonTrainer(u32 n)
{
    u32 i;

    for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
    {
        if (gSaveBlock1Ptr->objectEventTemplates[i].script != RandomDungeon_EventScript_Trainer)
            continue;
        if (n-- == 0)
        {
            gObjectEvents[0].localId = gSaveBlock1Ptr->objectEventTemplates[i].localId;
            gSelectedObjectEvent = 0;
            return TRUE;
        }
    }
    return FALSE;
}

static u32 CountDungeonTrainers(void)
{
    u32 i, count = 0;

    for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
    {
        const struct ObjectEventTemplate *template = &gSaveBlock1Ptr->objectEventTemplates[i];
        if (template->script == RandomDungeon_EventScript_Trainer)
        {
            EXPECT_EQ(template->trainerType, TRAINER_TYPE_NORMAL);
            EXPECT_GT((u32)template->trainerRange_berryTreeId, 0);
            count++;
        }
    }
    return count;
}

TEST("Random dungeon: every floor has 1 to 3 trainers, no two the same")
{
    u32 day, floor;

    VarSet(VAR_RANDOM_DUNGEON_TRAINERS_LO, 0);
    VarSet(VAR_RANDOM_DUNGEON_TRAINERS_HI, 0);
    for (day = 0; day < 8; day++)
    {
        for (floor = 0; floor < 5; floor++)
        {
            u32 i, j, count;
            u8 names[RANDOM_DUNGEON_MAX_TRAINERS_PER_FLOOR][TRAINER_NAME_LENGTH + 1];

            LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, day * 31 + 7, floor);
            count = CountDungeonTrainers();
            EXPECT_GE(count, 1);
            EXPECT_LE(count, RANDOM_DUNGEON_MAX_TRAINERS_PER_FLOOR);
            for (i = 0; i < count; i++)
            {
                EXPECT(SelectDungeonTrainer(i));
                EXPECT(!RandomDungeon_IsTrainerBeaten(gSelectedObjectEvent));
                StringCopy(names[i], GetTrainerStructFromId(TRAINER_RANDOM_DUNGEON)->trainerName);
                for (j = 0; j < i; j++)
                    EXPECT_NE(StringCompare(names[i], names[j]), 0);
            }
        }
    }
}

TEST("Random dungeon: trainers' levels follow the party within Lv. 7-20")
{
    u32 partyLevel, floor = 0, expectedTop = 0;
    const struct Trainer *trainer;
    u32 i, top = 0;

    PARAMETRIZE { partyLevel = 5;  floor = 0; expectedTop = 7; }
    PARAMETRIZE { partyLevel = 12; floor = 0; expectedTop = 11; }
    PARAMETRIZE { partyLevel = 12; floor = 3; expectedTop = 14; }
    PARAMETRIZE { partyLevel = 50; floor = 2; expectedTop = 20; }

    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, partyLevel, 0, OTID_STRUCT_PLAYER_ID);
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, 3, floor);
    EXPECT(SelectDungeonTrainer(0));
    trainer = GetTrainerStructFromId(TRAINER_RANDOM_DUNGEON);
    EXPECT_GE((u32)trainer->partySize, 2);
    for (i = 0; i < trainer->partySize; i++)
    {
        top = max(top, (u32)trainer->party[i].lvl);
        EXPECT_GE((u32)trainer->party[i].lvl, expectedTop - 2);
    }
    EXPECT_EQ(top, expectedTop);
}

TEST("Random dungeon: a beaten trainer stays beaten when the floor is generated again")
{
    u32 count;

    VarSet(VAR_RANDOM_DUNGEON_TRAINERS_LO, 0);
    VarSet(VAR_RANDOM_DUNGEON_TRAINERS_HI, 0);
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, 40, 2);
    count = CountDungeonTrainers();
    EXPECT(SelectDungeonTrainer(0));
    GetTrainerStructFromId(TRAINER_RANDOM_DUNGEON);
    RandomDungeon_MarkTrainerBeaten();

    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, 40, 2);
    EXPECT_EQ(CountDungeonTrainers(), count);
    EXPECT(SelectDungeonTrainer(0));
    EXPECT(RandomDungeon_IsTrainerBeaten(gSelectedObjectEvent));
    if (count > 1)
    {
        EXPECT(SelectDungeonTrainer(1));
        EXPECT(!RandomDungeon_IsTrainerBeaten(gSelectedObjectEvent));
    }
    // Other floors have their own trainers.
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, 40, 1);
    EXPECT(SelectDungeonTrainer(0));
    EXPECT(!RandomDungeon_IsTrainerBeaten(gSelectedObjectEvent));
    VarSet(VAR_RANDOM_DUNGEON_TRAINERS_LO, 0);
    VarSet(VAR_RANDOM_DUNGEON_TRAINERS_HI, 0);
}
