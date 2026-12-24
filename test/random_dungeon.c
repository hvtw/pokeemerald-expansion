#include "global.h"
#include "event_data.h"
#include "event_scripts.h"
#include "field_control_avatar.h"
#include "field_specials.h"
#include "fieldmap.h"
#include "item.h"
#include "malloc.h"
#include "overworld.h"
#include "pokemon.h"
#include "metatile_behavior.h"
#include "data.h"
#include "random_dungeon.h"
#include "region_map.h"
#include "string_util.h"
#include "task.h"
#include "test/test.h"
#include "constants/event_objects.h"
#include "constants/event_object_movement.h"
#include "constants/flags.h"
#include "constants/items.h"
#include "constants/layouts.h"
#include "constants/maps.h"
#include "constants/metatile_behaviors.h"
#include "constants/metatile_labels.h"
#include "constants/opponents.h"
#include "constants/region_map_sections.h"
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

// Marks every puzzle in every dungeon solved, so every room can be walked into.
static void SolveAllPuzzles(void)
{
    u32 i;

    for (i = 0; i < RANDOM_DUNGEON_SAVE_SLOTS; i++)
        gSaveBlock3Ptr->randomDungeons[i].puzzlesSolved = 0xFFFFFFFF;
}

// A side puzzle's prize ball (the floor's other item balls come first).
static bool32 IsPrizeObject(u32 i)
{
    return gSaveBlock1Ptr->objectEventTemplates[i].graphicsId == OBJ_EVENT_GFX_ITEM_BALL
        && gSaveBlock1Ptr->objectEventTemplates[i].flagId >= FLAG_TEMP_11 + RANDOM_DUNGEON_MAX_ITEMS_PER_FLOOR;
}

// Stepping on a switch flips a puzzle's gates, so a flood fill that walks over
// switches can get places the player can't without pressing them.
static bool32 sSwitchesBlock = FALSE;

// Whether the floor loaded is the given dungeon's (metatile ids mean different
// things in each dungeon's tileset).
static bool32 IsDungeonLoaded(u16 map)
{
    return gMapHeader.mapLayoutId == Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(map), MAP_NUM(map))->mapLayoutId;
}

static bool32 IsPuzzleLava(s32 x, s32 y)
{
    u16 id = MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET);
    return IsDungeonLoaded(MAP_RANDOM_DUNGEON_FIERY_PATH) && RandomDungeon_IsPuzzleTile(x, y)
        && (id == 0x2BD || id == 0x333 || (id >= 0x32A && id <= 0x32C) || id == 0x332 || id == 0x334
         || (id >= 0x33A && id <= 0x33C) || id == 0x31E || id == 0x31F || id == 0x324 || id == 0x325);
}

static bool32 IsVentTile(s32 x, s32 y)
{
    u16 id = MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET);
    return (id == 0x310 || id == 0x311) && IsDungeonLoaded(MAP_RANDOM_DUNGEON_FIERY_PATH) && RandomDungeon_IsPuzzleTile(x, y);
}

// The desert's quicksand and sinkholes.
static bool32 IsQuicksandTile(s32 x, s32 y)
{
    u16 id = MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET);
    return id >= 0x39E && id <= 0x3A2 && IsDungeonLoaded(MAP_RANDOM_DUNGEON_DESERT) && RandomDungeon_IsPuzzleTile(x, y);
}

static bool32 IsOpen(s32 x, s32 y)
{
    s32 w = gBackupMapLayout.width - MAP_OFFSET_W, h = gBackupMapLayout.height - MAP_OFFSET_H;
    if (x < 0 || y < 0 || x >= w || y >= h)
        return FALSE;
    if (sSwitchesBlock && MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET) == 0x004 && RandomDungeon_IsPuzzleTile(x, y)) // Flower switches.
        return FALSE;
    // Steam vents blast the player on, so walking over them isn't free either;
    // nor is quicksand, which drags them.
    if (sSwitchesBlock && (IsVentTile(x, y) || IsQuicksandTile(x, y)))
        return FALSE;
    // A vent's blast carries the player over a puzzle's lava.
    if (!sSwitchesBlock && IsPuzzleLava(x, y))
        return TRUE;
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

    SolveAllPuzzles();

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

TEST("Random dungeon: Granite Cave's first floor is lit and the rest are dark, unless Flash is in use")
{
    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(MAP_RANDOM_DUNGEON_GRANITE_CAVE), MAP_NUM(MAP_RANDOM_DUNGEON_GRANITE_CAVE));
    FlagClear(FLAG_SYS_USE_FLASH);
    RemoveBagItem(ITEM_FLASHLIGHT, MAX_BAG_ITEM_CAPACITY);
    VarSet(VAR_RANDOM_DUNGEON_FLOOR, 0);
    EXPECT(!RandomDungeon_IsDarkFloor());
    SetDefaultFlashLevel();
    EXPECT_EQ(GetFlashLevel(), 0);
    VarSet(VAR_RANDOM_DUNGEON_FLOOR, 1);
    EXPECT(RandomDungeon_IsDarkFloor());
    SetDefaultFlashLevel();
    EXPECT_GT(GetFlashLevel(), 1);
    FlagSet(FLAG_SYS_USE_FLASH);
    SetDefaultFlashLevel();
    EXPECT_EQ(GetFlashLevel(), 1);
    FlagClear(FLAG_SYS_USE_FLASH);
    VarSet(VAR_RANDOM_DUNGEON_FLOOR, 0);
}

TEST("Random dungeon: the Woods' floors are never dark")
{
    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(MAP_RANDOM_DUNGEON_FOREST), MAP_NUM(MAP_RANDOM_DUNGEON_FOREST));
    VarSet(VAR_RANDOM_DUNGEON_FLOOR, 3);
    EXPECT(!RandomDungeon_IsDarkFloor());
    VarSet(VAR_RANDOM_DUNGEON_FLOOR, 0);
}

// Counts the wild Pokémon met in a run of encounters.
static void CountWildMons(u32 rolls, u32 expectedLevel, const u16 *species, u32 *counts, u32 numSpecies)
{
    u32 i, j;

    for (j = 0; j < numSpecies; j++)
        counts[j] = 0;
    for (i = 0; i < rolls; i++)
    {
        u16 met;
        u8 level;

        EXPECT(RandomDungeon_ChooseWildMon(&met, &level));
        EXPECT_EQ(level, expectedLevel);
        for (j = 0; j < numSpecies; j++)
            counts[j] += (met == species[j]);
    }
}

TEST("Granite Cave dungeon: unevolved wild Pokémon get rarer at higher levels but still appear")
{
    static const u16 species[] = {SPECIES_ZUBAT, SPECIES_GOLBAT, SPECIES_GEODUDE, SPECIES_GRAVELER, SPECIES_ONIX, SPECIES_STEELIX};
    u32 counts[ARRAY_COUNT(species)];

    // Wild Pokémon are Lv. 30 (the dungeon's cap). Onix evolves by item, so it
    // doesn't fade and stays more common than Steelix.
    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 50, 0, OTID_STRUCT_PLAYER_ID);
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_GRANITE_CAVE, 1, 3);
    CountWildMons(1000, 30, species, counts, ARRAY_COUNT(species));
    EXPECT_GT(counts[0], 0);
    EXPECT_GT(counts[1], counts[0]);
    EXPECT_GT(counts[2], 0);
    EXPECT_GT(counts[3], counts[2]);
    EXPECT_GT(counts[4], counts[5]);
}

TEST("Petalburg Woods: at Lv. 20 Beautifly and Dustox outnumber Wurmple's other stages, and Pichu and Sunkern don't fade")
{
    static const u16 species[] = {SPECIES_WURMPLE, SPECIES_SILCOON, SPECIES_CASCOON, SPECIES_BEAUTIFLY, SPECIES_DUSTOX, SPECIES_PICHU, SPECIES_SUNKERN};
    u32 counts[ARRAY_COUNT(species)];

    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 50, 0, OTID_STRUCT_PLAYER_ID);
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, 1, 0);
    CountWildMons(1000, 20, species, counts, ARRAY_COUNT(species));
    EXPECT_GT(counts[0], 0);
    EXPECT_GT(counts[3] + counts[4], counts[0] + counts[1] + counts[2]);
    EXPECT_GT(counts[5], 0);
    EXPECT_GT(counts[6], 0);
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

            RandomDungeon_ClearRecords();
            SolveAllPuzzles();
            LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, day * 71 + 3, floor);
            count = RandomDungeon_GetObjectEventCount();
            EXPECT_GE(count, 1);
            // (Plus the HM obstacle's two trees and up to two balls behind it.)
            EXPECT_LE(count, RANDOM_DUNGEON_MAX_ITEMS_PER_FLOOR + RANDOM_DUNGEON_MAX_PRIZES_PER_FLOOR + RANDOM_DUNGEON_MAX_TRAINERS_PER_FLOOR + 4);
            for (i = 0; i < count; i++)
            {
                const struct ObjectEventTemplate *template = &gSaveBlock1Ptr->objectEventTemplates[i];
                EXPECT_EQ(MapGridGetCollisionAt(template->x + MAP_OFFSET, template->y + MAP_OFFSET), 0);
                // (The HM obstacle is cut down, so whatever's behind it counts.)
                if (template->graphicsId == OBJ_EVENT_GFX_CUTTABLE_TREE)
                    continue;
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
    s16 x[OBJECT_EVENT_TEMPLATES_COUNT], y[OBJECT_EVENT_TEMPLATES_COUNT];

    RandomDungeon_ClearRecords();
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
        if (gSaveBlock1Ptr->objectEventTemplates[i - 1].graphicsId == OBJ_EVENT_GFX_ITEM_BALL && !IsPrizeObject(i - 1))
            EXPECT_EQ(gSaveBlock1Ptr->objectEventTemplates[i - 1].flagId, FLAG_TEMP_11 + i);
    }
    RandomDungeon_ClearRecords();
}

TEST("Random dungeon: wild Pokémon levels follow the party within Lv. 7-20")
{
    u32 partyLevel, expectedMin = 0, expectedMax = 0, floor = 0;
    u32 i;

    // 2-4 below the party's level on the first floor, one higher per floor.
    PARAMETRIZE { partyLevel = 5;  floor = 0; expectedMin = 7;  expectedMax = 7; }
    PARAMETRIZE { partyLevel = 12; floor = 0; expectedMin = 8;  expectedMax = 10; }
    PARAMETRIZE { partyLevel = 12; floor = 3; expectedMin = 11; expectedMax = 13; }
    PARAMETRIZE { partyLevel = 50; floor = 0; expectedMin = 20; expectedMax = 20; }

    // A low-level fourth Pokémon doesn't count: only the three strongest do.
    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 2, 0, OTID_STRUCT_PLAYER_ID);
    CreateMon(&gParties[B_TRAINER_PLAYER][1], SPECIES_WOBBUFFET, partyLevel, 0, OTID_STRUCT_PLAYER_ID);
    CreateMon(&gParties[B_TRAINER_PLAYER][2], SPECIES_WOBBUFFET, partyLevel, 0, OTID_STRUCT_PLAYER_ID);
    CreateMon(&gParties[B_TRAINER_PLAYER][3], SPECIES_WOBBUFFET, partyLevel, 0, OTID_STRUCT_PLAYER_ID);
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

TEST("Random dungeon: levels follow the average of the party's three strongest Pokémon")
{
    u32 i;
    bool8 isEgg = TRUE;

    // (30 + 20 + 16) / 3 = 22; the Lv. 2 Pokémon and the Egg don't count.
    // Granite Cave's first floor: wild Pokémon 2-4 below that.
    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 30, 0, OTID_STRUCT_PLAYER_ID);
    CreateMon(&gParties[B_TRAINER_PLAYER][1], SPECIES_WOBBUFFET, 2, 0, OTID_STRUCT_PLAYER_ID);
    CreateMon(&gParties[B_TRAINER_PLAYER][2], SPECIES_WOBBUFFET, 20, 0, OTID_STRUCT_PLAYER_ID);
    CreateMon(&gParties[B_TRAINER_PLAYER][3], SPECIES_WOBBUFFET, 16, 0, OTID_STRUCT_PLAYER_ID);
    CreateMon(&gParties[B_TRAINER_PLAYER][4], SPECIES_WOBBUFFET, 50, 0, OTID_STRUCT_PLAYER_ID);
    SetMonData(&gParties[B_TRAINER_PLAYER][4], MON_DATA_IS_EGG, &isEgg);
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_GRANITE_CAVE, 1, 0);
    for (i = 0; i < 30; i++)
    {
        u16 species;
        u8 level;

        EXPECT(RandomDungeon_ChooseWildMon(&species, &level));
        EXPECT_GE(level, 18);
        EXPECT_LE(level, 20);
    }
}

TEST("Random dungeon: the first floor has only basic items")
{
    u32 day, i;

    RandomDungeon_ClearRecords();
    for (day = 0; day < 20; day++)
    {
        LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, day * 13 + 5, 0);
        for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
        {
            // Side puzzles' prizes are better on purpose.
            if (gSaveBlock1Ptr->objectEventTemplates[i].graphicsId != OBJ_EVENT_GFX_ITEM_BALL || IsPrizeObject(i))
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

// The levels the Woods' evolved Pokémon evolve at (stone evolutions without a
// level count as Lv. 20).
static u32 GetExpectedMinLevel(u32 species)
{
    switch (species)
    {
    case SPECIES_SILCOON:
    case SPECIES_CASCOON:   return 6;
    case SPECIES_BEAUTIFLY:
    case SPECIES_DUSTOX:    return 10;
    case SPECIES_NUZLEAF:   return 13;
    case SPECIES_LEDIAN:    return 14;
    case SPECIES_NIDORINO:
    case SPECIES_NIDORINA:  return 16;
    case SPECIES_LINOONE:
    case SPECIES_VIGOROTH:  return 18;
    case SPECIES_NINJASK:
    case SPECIES_SUNFLORA:
    case SPECIES_BELLOSSOM:
    case SPECIES_NIDOKING:
    case SPECIES_NIDOQUEEN:
    case SPECIES_RAICHU:
    case SPECIES_SHIFTRY:   return 20;
    default:                return 0;
    }
}

TEST("Random dungeon: wild Pokémon never appear below the level they evolve at")
{
    u32 partyLevel, floor = 0;
    u32 i;
    bool32 sawEvolved = FALSE;

    PARAMETRIZE { partyLevel = 5;  floor = 0; }
    PARAMETRIZE { partyLevel = 12; floor = 1; }
    PARAMETRIZE { partyLevel = 17; floor = 2; }
    PARAMETRIZE { partyLevel = 30; floor = 4; }

    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, partyLevel, 0, OTID_STRUCT_PLAYER_ID);
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, 1, floor);
    for (i = 0; i < 150; i++)
    {
        u16 species;
        u8 level;

        EXPECT(RandomDungeon_ChooseWildMon(&species, &level));
        EXPECT_GE((u32)level, GetExpectedMinLevel(species));
        EXPECT_NE(species, SPECIES_PARAS);
        if (GetExpectedMinLevel(species) >= 10)
            sawEvolved = TRUE;
    }
    // At Lv. 20 the evolved forms do turn up.
    if (partyLevel == 30)
        EXPECT(sawEvolved);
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

    RandomDungeon_ClearRecords();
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

TEST("Random dungeon: a day's run meets every trainer in the pool before any comes back")
{
    u32 day;

    RandomDungeon_ClearRecords();
    for (day = 0; day < 6; day++)
    {
        u8 names[RANDOM_DUNGEON_MAX_TRAINERS_PER_FLOOR * 5][TRAINER_NAME_LENGTH + 1];
        u32 floors = RandomDungeon_GetFloorCount(RANDOM_DUNGEON_PETALBURG_WOODS, day * 17 + 3);
        u32 floor, total = 0, i, j;

        for (floor = 0; floor < floors; floor++)
        {
            u32 count;

            LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, day * 17 + 3, floor);
            count = CountDungeonTrainers();
            for (i = 0; i < count; i++)
            {
                EXPECT(SelectDungeonTrainer(i));
                StringCopy(names[total++], GetTrainerStructFromId(TRAINER_RANDOM_DUNGEON)->trainerName);
            }
        }
        // The Woods have 10 trainers: any 10 met in a row are all different.
        for (i = 0; i < total; i++)
            for (j = i + 1; j < total && j < i + 10; j++)
                EXPECT_NE(StringCompare(names[i], names[j]), 0);
    }
}

TEST("Random dungeon: trainers' levels follow the party within Lv. 7-20")
{
    u32 partyLevel, floor = 0, expectedTop = 0;
    const struct Trainer *trainer;
    u32 i, top = 0;

    PARAMETRIZE { partyLevel = 5;  floor = 0; expectedTop = 7; }
    PARAMETRIZE { partyLevel = 12; floor = 0; expectedTop = 10; }
    PARAMETRIZE { partyLevel = 12; floor = 3; expectedTop = 13; }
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

    RandomDungeon_ClearRecords();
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
    RandomDungeon_ClearRecords();
}

TEST("Random dungeon: trainers' Pokémon too low-level to have evolved appear unevolved")
{
    u32 day, floor, n, i;

    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 5, 0, OTID_STRUCT_PLAYER_ID);
    for (day = 0; day < 6; day++)
    {
        for (floor = 0; floor < 3; floor++)
        {
            LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, day * 17 + 2, floor);
            for (n = 0; SelectDungeonTrainer(n); n++)
            {
                const struct Trainer *trainer = GetTrainerStructFromId(TRAINER_RANDOM_DUNGEON);
                for (i = 0; i < trainer->partySize; i++)
                {
                    EXPECT_GE((u32)trainer->party[i].lvl, GetExpectedMinLevel(trainer->party[i].species));
                    EXPECT_NE(trainer->party[i].species, SPECIES_DUSTOX);
                }
            }
        }
    }
}

// Stands the player in the Woods' reward room after a run on the given day.
static void EnterRewardRoom(u32 day)
{
    VarSet(VAR_RANDOM_DUNGEON_DAY, day);
    SetWarpDestination(MAP_GROUP(MAP_RANDOM_DUNGEON_FOREST_REWARD), MAP_NUM(MAP_RANDOM_DUNGEON_FOREST_REWARD), WARP_ID_NONE, 12, 21);
    gSaveBlock1Ptr->location.mapGroup = MAP_GROUP(MAP_RANDOM_DUNGEON_FOREST_REWARD);
    gSaveBlock1Ptr->location.mapNum = MAP_NUM(MAP_RANDOM_DUNGEON_FOREST_REWARD);
    FlagClear(FLAG_TEMP_1);
    FlagClear(FLAG_TEMP_2);
    FlagClear(FLAG_TEMP_3);
    RandomDungeon_SetupRewardRoom();
}

TEST("Random dungeon: the very first clear of a dungeon has a Pokémon, and only that day")
{
    u32 day, i;
    struct RandomDungeonRecord *record = &gSaveBlock3Ptr->randomDungeons[RANDOM_DUNGEON_PETALBURG_WOODS];

    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 15, 0, OTID_STRUCT_PLAYER_ID);
    // Whatever the day rolls, the first clear shows a Pokémon, and again if cleared again that day
    // (knocked out or run from).
    for (day = 0; day < 20; day++)
    {
        RandomDungeon_ClearRecords();
        for (i = 0; i < 2; i++)
        {
            EnterRewardRoom(day * 7 + 1);
            EXPECT(FlagGet(FLAG_TEMP_1));
            EXPECT(!FlagGet(FLAG_TEMP_2));
        }
        EXPECT(record->firstRunToday);
    }
    // Once a later day comes, the first run is done: prizes are rolled, and an item turns up.
    for (day = 0; day < 40; day++)
    {
        RandomDungeon_ClearRecords();
        EnterRewardRoom(1); // The first run, on an earlier day.
        RandomDungeon_StartNewDay(RANDOM_DUNGEON_PETALBURG_WOODS, 2);
        EXPECT(record->firstRunDone);
        EXPECT(!record->firstRunToday);
        EnterRewardRoom(day * 7 + 1);
        if (!FlagGet(FLAG_TEMP_1))
            break;
    }
    EXPECT_LT(day, 40);
}

TEST("Random dungeon: the reward room has an item or, about half the time, a Pokémon")
{
    u32 day, mons = 0;

    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 15, 0, OTID_STRUCT_PLAYER_ID);
    RandomDungeon_ClearRecords();
    RandomDungeon_SetFirstRunsDone();
    for (day = 0; day < 200; day++)
    {
        bool32 itemShown, monShown;

        EnterRewardRoom(day * 7 + 1);
        itemShown = !FlagGet(FLAG_TEMP_1);
        monShown = !FlagGet(FLAG_TEMP_2);
        EXPECT_NE(itemShown, monShown);
        if (monShown)
        {
            u32 species = VarGet(VAR_TEMP_2), level = VarGet(VAR_TEMP_3);

            mons++;
            EXPECT_GE(level, 7);
            EXPECT_LE(level, 20);
            EXPECT_GE(level, GetExpectedMinLevel(species));
            EXPECT_NE(species, SPECIES_PIKACHU);
            EXPECT_NE(species, SPECIES_NUZLEAF);
            EXPECT_NE(species, SPECIES_BRELOOM);
            EXPECT_EQ(VarGet(VAR_OBJ_GFX_ID_0) & ~OBJ_EVENT_MON_SHINY, species + OBJ_EVENT_MON);
        }
        else
        {
            RandomDungeon_SetRewardItem();
            EXPECT_NE(gSpecialVar_0x8000, ITEM_NONE);
            EXPECT_GE(gSpecialVar_0x8001, 1);
        }
    }
    EXPECT_GE(mons, 75);
    EXPECT_LE(mons, 125);
}

TEST("Random dungeon: the reward room never gives a common-tier item")
{
    u32 day, items = 0;

    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 15, 0, OTID_STRUCT_PLAYER_ID);
    RandomDungeon_ClearRecords();
    RandomDungeon_SetFirstRunsDone();
    for (day = 0; day < 150; day++)
    {
        EnterRewardRoom(day * 5 + 2);
        if (FlagGet(FLAG_TEMP_1))
            continue;
        RandomDungeon_SetRewardItem();
        items++;
        EXPECT_NE(gSpecialVar_0x8000, ITEM_ELIXIR);
        EXPECT_NE(gSpecialVar_0x8000, ITEM_PP_UP);
        EXPECT_NE(gSpecialVar_0x8000, ITEM_ULTRA_BALL);
        EXPECT_NE(gSpecialVar_0x8000, ITEM_REVIVE);
        EXPECT_NE(gSpecialVar_0x8000, ITEM_SUPER_ETHER);
    }
    EXPECT_GT(items, 40);
}

TEST("Random dungeon: the reward is the same all day and can be claimed once")
{
    u32 day, item, quantity;

    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 15, 0, OTID_STRUCT_PLAYER_ID);
    RandomDungeon_ClearRecords();
    RandomDungeon_SetFirstRunsDone();
    // Find a day with an item.
    for (day = 1; day < 100; day++)
    {
        EnterRewardRoom(day);
        if (!FlagGet(FLAG_TEMP_1))
            break;
    }
    RandomDungeon_SetRewardItem();
    item = gSpecialVar_0x8000;
    quantity = gSpecialVar_0x8001;
    EnterRewardRoom(day);
    RandomDungeon_SetRewardItem();
    EXPECT_EQ(gSpecialVar_0x8000, item);
    EXPECT_EQ(gSpecialVar_0x8001, quantity);

    RandomDungeon_MarkRewardClaimed();
    EnterRewardRoom(day);
    EXPECT(FlagGet(FLAG_TEMP_1));
    EXPECT(FlagGet(FLAG_TEMP_2));
    RandomDungeon_ClearRecords();
}

TEST("Random dungeon: a reward Pokémon that got away is back when the dungeon is cleared again")
{
    u32 day, species;

    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 15, 0, OTID_STRUCT_PLAYER_ID);
    RandomDungeon_ClearRecords();
    for (day = 1; day < 200; day++)
    {
        EnterRewardRoom(day);
        if (!FlagGet(FLAG_TEMP_2))
            break;
    }
    EXPECT(!FlagGet(FLAG_TEMP_2));
    species = VarGet(VAR_TEMP_2);

    // Knocked out: gone for the rest of this visit (FLAG_TEMP_3 survives a reload)...
    FlagSet(FLAG_TEMP_3);
    RandomDungeon_SetupRewardRoom();
    EXPECT(FlagGet(FLAG_TEMP_2));
    // ...but a new clear (a warp in clears the temp flags) brings it back.
    EnterRewardRoom(day);
    EXPECT(!FlagGet(FLAG_TEMP_2));
    EXPECT_EQ(VarGet(VAR_TEMP_2), species);

    // Caught: gone for the day.
    RandomDungeon_MarkRewardClaimed();
    EnterRewardRoom(day);
    EXPECT(FlagGet(FLAG_TEMP_2));
    RandomDungeon_ClearRecords();
}

// Granite Cave: the cave theme, reached from Steven's room.

TEST("Granite Cave dungeon: every open tile and the ladder down can be reached from the start")
{
    u32 day, floor;

    SolveAllPuzzles();

    for (day = 0; day < 4; day++)
    {
        for (floor = 0; floor < 7; floor++)
        {
            bool32 stairsReached;
            u32 openTiles, reached;
            s16 x, y;

            LoadDungeonFloor(MAP_RANDOM_DUNGEON_GRANITE_CAVE, day * 41 + 3, floor);
            reached = CountReachable(&stairsReached, &openTiles);
            EXPECT_EQ(reached, openTiles);
            EXPECT(stairsReached);
            // Both ladders are stepped onto, with open ground below them.
            RandomDungeon_GetStairsPosition(&x, &y);
            EXPECT_EQ(MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET), METATILE_Cave_LadderDown);
            RandomDungeon_GetEntrancePosition(&x, &y);
            EXPECT_EQ(MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET), METATILE_Cave_LadderUp);
            EXPECT_EQ(gSaveBlock1Ptr->pos.x, x);
            EXPECT_EQ(gSaveBlock1Ptr->pos.y, y + 1);
        }
    }
}

TEST("Granite Cave dungeon: stepping onto a ladder runs its script")
{
    struct MapPosition position;
    s16 x, y;

    LoadDungeonFloor(MAP_RANDOM_DUNGEON_GRANITE_CAVE, 5, 1);
    RandomDungeon_GetStairsPosition(&x, &y);
    position.x = x + MAP_OFFSET;
    position.y = y + MAP_OFFSET;
    EXPECT(RandomDungeon_GetStepScript(&position) == RandomDungeon_GraniteCave_EventScript_LadderDown);
    EXPECT(RandomDungeon_GetInteractionScript(&position) == NULL);
    RandomDungeon_GetEntrancePosition(&x, &y);
    position.x = x + MAP_OFFSET;
    position.y = y + MAP_OFFSET;
    EXPECT(RandomDungeon_GetStepScript(&position) == RandomDungeon_GraniteCave_EventScript_LadderUp);
}

TEST("Granite Cave dungeon: 4 to 7 floors, Dig and Escape Rope both work")
{
    u32 day;

    for (day = 0; day < 50; day++)
    {
        u32 floors = RandomDungeon_GetFloorCount(RANDOM_DUNGEON_GRANITE_CAVE, day);
        EXPECT_GE(floors, 4);
        EXPECT_LE(floors, 7);
    }
    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(MAP_RANDOM_DUNGEON_GRANITE_CAVE), MAP_NUM(MAP_RANDOM_DUNGEON_GRANITE_CAVE));
    EXPECT(gMapHeader.allowEscaping);
    EXPECT(RandomDungeon_CanDig());
}

TEST("Granite Cave dungeon: wild Pokémon follow the party within Lv. 10-30; Beldum only from the 4th floor")
{
    u32 partyLevel, floor = 0;
    u32 i;

    PARAMETRIZE { partyLevel = 5;  floor = 0; }
    PARAMETRIZE { partyLevel = 20; floor = 2; }
    PARAMETRIZE { partyLevel = 50; floor = 5; }

    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, partyLevel, 0, OTID_STRUCT_PLAYER_ID);
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_GRANITE_CAVE, 1, floor);
    for (i = 0; i < 150; i++)
    {
        u16 species;
        u8 level;

        EXPECT(RandomDungeon_ChooseWildMon(&species, &level));
        EXPECT_GE(level, 10);
        EXPECT_LE(level, 30);
        if (floor < 3)
            EXPECT_NE(species, SPECIES_BELDUM);
        if (species == SPECIES_LAIRON)
            EXPECT_GE(level, 26);
        if (species == SPECIES_STEELIX || species == SPECIES_DUGTRIO)
            EXPECT_GE(level, 20);
    }
}

TEST("Granite Cave dungeon: its trainers use its own script")
{
    u32 i, count = 0;

    LoadDungeonFloor(MAP_RANDOM_DUNGEON_GRANITE_CAVE, 12, 0);
    for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
    {
        const struct ObjectEventTemplate *template = &gSaveBlock1Ptr->objectEventTemplates[i];
        if (template->trainerType == TRAINER_TYPE_NORMAL)
        {
            EXPECT(template->script == RandomDungeon_GraniteCave_EventScript_Trainer);
            count++;
        }
    }
    EXPECT_GE(count, 1);
    EXPECT(RandomDungeon_GetTrainerScript() == RandomDungeon_GraniteCave_EventScript_Trainer);
}

TEST("Granite Cave dungeon: items taken in the woods don't hide Granite Cave's")
{
    u32 count;

    RandomDungeon_ClearRecords();
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_GRANITE_CAVE, 30, 0);
    count = RandomDungeon_GetObjectEventCount();
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, 30, 0);
    gSpecialVar_LastTalked = 1;
    RandomDungeon_MarkItemTaken();
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_GRANITE_CAVE, 30, 0);
    EXPECT_EQ(RandomDungeon_GetObjectEventCount(), count);
    RandomDungeon_ClearRecords();
}

TEST("Granite Cave dungeon: Steven's passage leads in, and the tile in front of it is open")
{
    u32 i;
    bool32 found = FALSE;

    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(MAP_GRANITE_CAVE_STEVENS_ROOM), MAP_NUM(MAP_GRANITE_CAVE_STEVENS_ROOM));
    InitMap();
    for (i = 0; i < gMapHeader.events->coordEventCount; i++)
    {
        const struct CoordEvent *event = &gMapHeader.events->coordEvents[i];
        if (event->x == 9 && event->y == 9 && event->script == GraniteCave_StevensRoom_EventScript_Passage)
            found = TRUE;
    }
    EXPECT(found);
    EXPECT_EQ(MapGridGetCollisionAt(9 + MAP_OFFSET, 9 + MAP_OFFSET), 0);
    EXPECT_EQ(MapGridGetCollisionAt(9 + MAP_OFFSET, 10 + MAP_OFFSET), 0);
}

// Fiery Path: the volcanic theme, reached by a side tunnel off Fiery Path.

TEST("Fiery Path dungeon: every open tile and the cave down can be reached from the start")
{
    u32 day, floor;

    for (day = 0; day < 3; day++) // (Kept short: the test runner allows a minute.)
    {
        for (floor = 0; floor < 7; floor++)
        {
            bool32 stairsReached;
            u32 openTiles, reached;
            s16 x, y;

            LoadDungeonFloor(MAP_RANDOM_DUNGEON_FIERY_PATH, day * 37 + 5, floor);
            reached = CountReachable(&stairsReached, &openTiles);
            EXPECT_EQ(reached, openTiles);
            // The way down is a cave mouth in a rock face, with open ground in front.
            RandomDungeon_GetStairsPosition(&x, &y);
            EXPECT_EQ(MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET), METATILE_Lavaridge_CaveEntrance_Bottom);
            EXPECT_EQ(MapGridGetMetatileIdAt(x + MAP_OFFSET, y - 1 + MAP_OFFSET), METATILE_Lavaridge_CaveEntrance_Top);
            EXPECT_NE(MapGridGetCollisionAt(x + MAP_OFFSET, y + MAP_OFFSET), 0);
            EXPECT_EQ(MapGridGetCollisionAt(x + MAP_OFFSET, y + 1 + MAP_OFFSET), 0);
            // Cut into rock, not hanging off the end of a face or a thin ledge.
            EXPECT_NE(MapGridGetCollisionAt(x - 1 + MAP_OFFSET, y - 1 + MAP_OFFSET), 0);
            EXPECT_NE(MapGridGetCollisionAt(x + 1 + MAP_OFFSET, y - 1 + MAP_OFFSET), 0);
            EXPECT_NE(MapGridGetCollisionAt(x - 1 + MAP_OFFSET, y + MAP_OFFSET), 0);
            EXPECT_NE(MapGridGetCollisionAt(x + 1 + MAP_OFFSET, y + MAP_OFFSET), 0);
            EXPECT_NE(MapGridGetCollisionAt(x + MAP_OFFSET, y - 2 + MAP_OFFSET), 0);
            // The way in is a cave in a lump of rock; the player starts in front of it.
            RandomDungeon_GetEntrancePosition(&x, &y);
            EXPECT_EQ(MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET), METATILE_Lavaridge_CaveEntrance_Bottom);
            EXPECT_EQ(MapGridGetCollisionAt(x + MAP_OFFSET, y + MAP_OFFSET), 0);
            EXPECT_EQ(gSaveBlock1Ptr->pos.x, x);
            EXPECT_EQ(gSaveBlock1Ptr->pos.y, y + 1);
        }
    }
}

TEST("Fiery Path dungeon: walking into the cave mouth goes down, walking into the lump's cave goes back")
{
    struct MapPosition position;
    s16 x, y;

    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FIERY_PATH, 5, 1);
    RandomDungeon_GetStairsPosition(&x, &y);
    position.x = x + MAP_OFFSET;
    position.y = y + MAP_OFFSET;
    EXPECT(RandomDungeon_GetInteractionScript(&position) == RandomDungeon_FieryPath_EventScript_CaveDown);
    // The mouth is one tile wide: the rock beside it is just rock.
    position.x = x + 1 + MAP_OFFSET;
    EXPECT(RandomDungeon_GetInteractionScript(&position) == NULL);
    RandomDungeon_GetEntrancePosition(&x, &y);
    position.x = x + MAP_OFFSET;
    position.y = y + MAP_OFFSET;
    EXPECT(RandomDungeon_GetStepScript(&position) == RandomDungeon_FieryPath_EventScript_CaveBack);
}

TEST("Fiery Path dungeon: 4 to 7 floors, Dig and Escape Rope both work")
{
    u32 day;

    for (day = 0; day < 50; day++)
    {
        u32 floors = RandomDungeon_GetFloorCount(RANDOM_DUNGEON_FIERY_PATH, day);
        EXPECT_GE(floors, 4);
        EXPECT_LE(floors, 7);
    }
    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(MAP_RANDOM_DUNGEON_FIERY_PATH), MAP_NUM(MAP_RANDOM_DUNGEON_FIERY_PATH));
    EXPECT(gMapHeader.allowEscaping);
    EXPECT(RandomDungeon_CanDig());
}

TEST("Fiery Path dungeon: wild Pokémon follow the party within Lv. 15-35, evolved ones from their level")
{
    u32 partyLevel, floor = 0;
    u32 i;

    PARAMETRIZE { partyLevel = 5;  floor = 0; }
    PARAMETRIZE { partyLevel = 28; floor = 2; }
    PARAMETRIZE { partyLevel = 60; floor = 5; }

    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, partyLevel, 0, OTID_STRUCT_PLAYER_ID);
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FIERY_PATH, 1, floor);
    for (i = 0; i < 150; i++)
    {
        u16 species;
        u8 level;

        EXPECT(RandomDungeon_ChooseWildMon(&species, &level));
        EXPECT_GE(level, 15);
        EXPECT_LE(level, 35);
        EXPECT_GE(level, GetExpectedMinLevel(species));
    }
}

TEST("Fiery Path dungeon: its trainers use its own script")
{
    u32 i, count = 0;

    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FIERY_PATH, 12, 0);
    for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
    {
        const struct ObjectEventTemplate *template = &gSaveBlock1Ptr->objectEventTemplates[i];
        if (template->trainerType == TRAINER_TYPE_NORMAL)
        {
            EXPECT(template->script == RandomDungeon_FieryPath_EventScript_Trainer);
            count++;
        }
    }
    EXPECT_GE(count, 1);
    EXPECT(RandomDungeon_GetTrainerScript() == RandomDungeon_FieryPath_EventScript_Trainer);
}

TEST("Fiery Path dungeon: the side tunnel off Fiery Path leads in, and the tile in front of it is open")
{
    u32 i;
    bool32 found = FALSE;

    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(MAP_FIERY_PATH), MAP_NUM(MAP_FIERY_PATH));
    InitMap();
    for (i = 0; i < gMapHeader.events->coordEventCount; i++)
    {
        const struct CoordEvent *event = &gMapHeader.events->coordEvents[i];
        if (event->x == 25 && event->y == 19 && event->script == FieryPath_EventScript_RandomDungeonEntrance)
            found = TRUE;
    }
    EXPECT(found);
    EXPECT_EQ(MapGridGetMetatileIdAt(25 + MAP_OFFSET, 19 + MAP_OFFSET), METATILE_Lavaridge_CaveEntrance_Bottom);
    EXPECT_EQ(MapGridGetCollisionAt(25 + MAP_OFFSET, 19 + MAP_OFFSET), 0);
    EXPECT_EQ(MapGridGetCollisionAt(25 + MAP_OFFSET, 20 + MAP_OFFSET), 0);
}

// Route 111's desert: sand-filled ruins on the Mirage Tower tileset, entered
// through a half-buried ruin in the sandstorm.

TEST("Desert dungeon: every open tile and the ladder down can be reached from the start")
{
    u32 day, floor;

    for (day = 0; day < 3; day++) // (Kept short: the test runner allows a minute.)
    {
        for (floor = 0; floor < 7; floor++)
        {
            bool32 stairsReached;
            u32 openTiles, reached;
            s16 x, y;

            LoadDungeonFloor(MAP_RANDOM_DUNGEON_DESERT, day * 43 + 9, floor);
            // No dark pits in the sand (they didn't suit it).
            for (y = 0; y < gBackupMapLayout.height - MAP_OFFSET_H; y++)
                for (x = 0; x < gBackupMapLayout.width - MAP_OFFSET_W; x++)
                    EXPECT_NE(MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET), METATILE_Cave_CrackedFloor_Hole);
            reached = CountReachable(&stairsReached, &openTiles);
            EXPECT_EQ(reached, openTiles);
            EXPECT(stairsReached);
            // Both ladders are stepped onto, with open ground below them.
            RandomDungeon_GetStairsPosition(&x, &y);
            EXPECT_EQ(MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET), METATILE_Cave_LadderDown);
            RandomDungeon_GetEntrancePosition(&x, &y);
            EXPECT_EQ(MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET), METATILE_Cave_LadderUp);
            EXPECT_EQ(gSaveBlock1Ptr->pos.x, x);
            EXPECT_EQ(gSaveBlock1Ptr->pos.y, y + 1);
        }
    }
}

TEST("Desert dungeon: stepping onto a ladder runs its script")
{
    struct MapPosition position;
    s16 x, y;

    LoadDungeonFloor(MAP_RANDOM_DUNGEON_DESERT, 5, 1);
    RandomDungeon_GetStairsPosition(&x, &y);
    position.x = x + MAP_OFFSET;
    position.y = y + MAP_OFFSET;
    EXPECT(RandomDungeon_GetStepScript(&position) == RandomDungeon_Desert_EventScript_LadderDown);
    RandomDungeon_GetEntrancePosition(&x, &y);
    position.x = x + MAP_OFFSET;
    position.y = y + MAP_OFFSET;
    EXPECT(RandomDungeon_GetStepScript(&position) == RandomDungeon_Desert_EventScript_LadderUp);
}

TEST("Desert dungeon: 4 to 7 floors, Dig and Escape Rope both work")
{
    u32 day;

    for (day = 0; day < 50; day++)
    {
        u32 floors = RandomDungeon_GetFloorCount(RANDOM_DUNGEON_DESERT, day);
        EXPECT_GE(floors, 4);
        EXPECT_LE(floors, 7);
    }
    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(MAP_RANDOM_DUNGEON_DESERT), MAP_NUM(MAP_RANDOM_DUNGEON_DESERT));
    EXPECT(gMapHeader.allowEscaping);
    EXPECT(RandomDungeon_CanDig());
}

TEST("Desert dungeon: wild Pokémon follow the party within Lv. 20-40, evolved ones from their level")
{
    u32 partyLevel, floor = 0;
    u32 i;

    PARAMETRIZE { partyLevel = 5;  floor = 0; }
    PARAMETRIZE { partyLevel = 30; floor = 2; }
    PARAMETRIZE { partyLevel = 70; floor = 5; }

    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, partyLevel, 0, OTID_STRUCT_PLAYER_ID);
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_DESERT, 1, floor);
    for (i = 0; i < 150; i++)
    {
        u16 species;
        u8 level;

        EXPECT(RandomDungeon_ChooseWildMon(&species, &level));
        EXPECT_GE(level, 20);
        EXPECT_LE(level, 40);
        EXPECT_GE(level, GetExpectedMinLevel(species));
    }
}

TEST("Desert dungeon: its trainers use its own script")
{
    u32 i, count = 0;

    LoadDungeonFloor(MAP_RANDOM_DUNGEON_DESERT, 12, 0);
    for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
    {
        const struct ObjectEventTemplate *template = &gSaveBlock1Ptr->objectEventTemplates[i];
        if (template->trainerType == TRAINER_TYPE_NORMAL)
        {
            EXPECT(template->script == RandomDungeon_Desert_EventScript_Trainer);
            count++;
        }
    }
    EXPECT_GE(count, 1);
    EXPECT(RandomDungeon_GetTrainerScript() == RandomDungeon_Desert_EventScript_Trainer);
}

TEST("Desert dungeon: the ruin in Route 111's desert leads in, with or without Mirage Tower")
{
    u32 i, layout;
    bool32 found = FALSE;
    static const u16 layouts[] = {LAYOUT_ROUTE111, LAYOUT_ROUTE111_NO_MIRAGE_TOWER};

    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(MAP_ROUTE111), MAP_NUM(MAP_ROUTE111));
    for (i = 0; i < gMapHeader.events->coordEventCount; i++)
    {
        const struct CoordEvent *event = &gMapHeader.events->coordEvents[i];
        if (event->x == 34 && event->y == 73 && event->script == Route111_EventScript_RandomDungeonEntrance)
            found = TRUE;
    }
    EXPECT(found);
    for (layout = 0; layout < ARRAY_COUNT(layouts); layout++)
    {
        gMapHeader.mapLayoutId = layouts[layout];
        gMapHeader.mapLayout = GetMapLayout(layouts[layout]);
        InitMap();
        // The doorway, with the ruin's walls round it and open sand in front.
        EXPECT_EQ(MapGridGetMetatileIdAt(34 + MAP_OFFSET, 73 + MAP_OFFSET), METATILE_Mauville_MirageTower_Tile10);
        EXPECT_EQ(MapGridGetCollisionAt(34 + MAP_OFFSET, 73 + MAP_OFFSET), 0);
        EXPECT_NE(MapGridGetCollisionAt(33 + MAP_OFFSET, 73 + MAP_OFFSET), 0);
        EXPECT_NE(MapGridGetCollisionAt(35 + MAP_OFFSET, 73 + MAP_OFFSET), 0);
        EXPECT_NE(MapGridGetCollisionAt(34 + MAP_OFFSET, 72 + MAP_OFFSET), 0);
        EXPECT_EQ(MapGridGetCollisionAt(34 + MAP_OFFSET, 74 + MAP_OFFSET), 0);
    }
}

TEST("Desert dungeon: Flygon can be a reward only from Lv. 42, so for strong parties")
{
    u32 day;
    bool32 flygon = FALSE;

    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 25, 0, OTID_STRUCT_PLAYER_ID);
    RandomDungeon_ClearRecords();
    for (day = 0; day < 300; day++)
    {
        VarSet(VAR_RANDOM_DUNGEON_DAY, day);
        gSaveBlock1Ptr->location.mapGroup = MAP_GROUP(MAP_RANDOM_DUNGEON_DESERT_REWARD);
        gSaveBlock1Ptr->location.mapNum = MAP_NUM(MAP_RANDOM_DUNGEON_DESERT_REWARD);
        FlagClear(FLAG_TEMP_1);
        FlagClear(FLAG_TEMP_2);
        FlagClear(FLAG_TEMP_3);
        RandomDungeon_SetupRewardRoom();
        if (FlagGet(FLAG_TEMP_2))
            continue;
        EXPECT_GE(VarGet(VAR_TEMP_3), 20);
        EXPECT_LT(VarGet(VAR_TEMP_3), 42);
        EXPECT_NE(VarGet(VAR_TEMP_2), SPECIES_FLYGON);
    }
    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 70, 0, OTID_STRUCT_PLAYER_ID);
    for (day = 0; day < 400 && !flygon; day++)
    {
        VarSet(VAR_RANDOM_DUNGEON_DAY, day);
        FlagClear(FLAG_TEMP_1);
        FlagClear(FLAG_TEMP_2);
        FlagClear(FLAG_TEMP_3);
        RandomDungeon_SetupRewardRoom();
        if (!FlagGet(FLAG_TEMP_2))
        {
            EXPECT_EQ(VarGet(VAR_TEMP_3), 45);
            flygon = (VarGet(VAR_TEMP_2) == SPECIES_FLYGON);
        }
    }
    EXPECT(flygon);
}

TEST("New Mauville dungeon: every open tile and the hatch down can be reached from the start")
{
    u32 day, floor;

    SolveAllPuzzles(); // (The puzzles' own tests check they can be solved.)

    for (day = 0; day < 3; day++) // (Kept short: the test runner allows a minute.)
    {
        for (floor = 0; floor < 7; floor++)
        {
            bool32 stairsReached;
            u32 openTiles, reached;
            s16 x, y;

            LoadDungeonFloor(MAP_RANDOM_DUNGEON_NEW_MAUVILLE, day * 41 + 5, floor);
            reached = CountReachable(&stairsReached, &openTiles);
            EXPECT_EQ(reached, openTiles);
            EXPECT(stairsReached);
            // Both are stepped onto, with open ground below the ladder up.
            RandomDungeon_GetStairsPosition(&x, &y);
            EXPECT_EQ(RandomDungeon_GetFacilityObject(MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET)), 0x2F8);
            EXPECT_EQ(MapGridGetCollisionAt(x + MAP_OFFSET, y + MAP_OFFSET), 0);
            RandomDungeon_GetEntrancePosition(&x, &y);
            EXPECT_EQ(RandomDungeon_GetFacilityObject(MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET)), 0x2F9);
            EXPECT_EQ(gSaveBlock1Ptr->pos.x, x);
            EXPECT_EQ(gSaveBlock1Ptr->pos.y, y + 1);
        }
    }
}

TEST("New Mauville dungeon: walls are drawn New Mauville's way, faces wherever floor meets them from above or below")
{
    s32 x, y, w, h;

    LoadDungeonFloor(MAP_RANDOM_DUNGEON_NEW_MAUVILLE, 7, 0);
    w = gBackupMapLayout.width - MAP_OFFSET_W;
    h = gBackupMapLayout.height - MAP_OFFSET_H;
    for (y = 1; y < h - 1; y++)
    {
        for (x = 1; x < w - 1; x++)
        {
            u16 id = MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET);
            bool32 wall = MapGridGetCollisionAt(x + MAP_OFFSET, y + MAP_OFFSET) != 0;
            bool32 floorBelow = MapGridGetCollisionAt(x + MAP_OFFSET, y + 1 + MAP_OFFSET) == 0;
            bool32 floorLeft = MapGridGetCollisionAt(x - 1 + MAP_OFFSET, y + MAP_OFFSET) == 0;
            bool32 floorRight = MapGridGetCollisionAt(x + 1 + MAP_OFFSET, y + MAP_OFFSET) == 0;

            // (Crates, items and the like are objects or patches, and puzzle rooms
            // have barriers; only bare walls are checked.)
            if (RandomDungeon_IsPuzzleChunkAt(x, y))
                continue;
            if (wall && floorBelow && !floorLeft && !floorRight
             && id != 0x2C0 && id != 0x2C1 && id != 0x2C2 && id != 0x2C3 && id != 0x247)
                EXPECT_EQ(id, 0x227);
            // Darkness is never drawn next to floor.
            if (id == 0x208)
            {
                EXPECT(wall);
                EXPECT(!floorBelow && !floorLeft && !floorRight);
            }
        }
    }
}

TEST("New Mauville dungeon: stepping onto the hatch or the ladder runs its script")
{
    struct MapPosition position;
    s16 x, y;

    LoadDungeonFloor(MAP_RANDOM_DUNGEON_NEW_MAUVILLE, 5, 1);
    RandomDungeon_GetStairsPosition(&x, &y);
    position.x = x + MAP_OFFSET;
    position.y = y + MAP_OFFSET;
    EXPECT(RandomDungeon_GetStepScript(&position) == RandomDungeon_NewMauville_EventScript_HatchDown);
    RandomDungeon_GetEntrancePosition(&x, &y);
    position.x = x + MAP_OFFSET;
    position.y = y + MAP_OFFSET;
    EXPECT(RandomDungeon_GetStepScript(&position) == RandomDungeon_NewMauville_EventScript_LadderUp);
}

TEST("New Mauville dungeon: 4 to 7 floors, Dig and Escape Rope both work")
{
    u32 day;

    for (day = 0; day < 50; day++)
    {
        u32 floors = RandomDungeon_GetFloorCount(RANDOM_DUNGEON_NEW_MAUVILLE, day);
        EXPECT_GE(floors, 4);
        EXPECT_LE(floors, 7);
    }
    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(MAP_RANDOM_DUNGEON_NEW_MAUVILLE), MAP_NUM(MAP_RANDOM_DUNGEON_NEW_MAUVILLE));
    EXPECT(gMapHeader.allowEscaping);
    EXPECT(RandomDungeon_CanDig());
}

TEST("New Mauville dungeon: wild Pokémon follow the party within Lv. 25-45, evolved ones from their level")
{
    u32 partyLevel, floor = 0;
    u32 i;

    PARAMETRIZE { partyLevel = 5;  floor = 0; }
    PARAMETRIZE { partyLevel = 35; floor = 2; }
    PARAMETRIZE { partyLevel = 70; floor = 5; }

    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, partyLevel, 0, OTID_STRUCT_PLAYER_ID);
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_NEW_MAUVILLE, 1, floor);
    for (i = 0; i < 150; i++)
    {
        u16 species;
        u8 level;

        EXPECT(RandomDungeon_ChooseWildMon(&species, &level));
        EXPECT_GE(level, 25);
        EXPECT_LE(level, 45);
        EXPECT_GE(level, GetExpectedMinLevel(species));
    }
}

TEST("New Mauville dungeon: its trainers use its own script")
{
    u32 i, count = 0;

    LoadDungeonFloor(MAP_RANDOM_DUNGEON_NEW_MAUVILLE, 12, 0);
    for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
    {
        const struct ObjectEventTemplate *template = &gSaveBlock1Ptr->objectEventTemplates[i];
        if (template->trainerType == TRAINER_TYPE_NORMAL)
        {
            EXPECT(template->script == RandomDungeon_NewMauville_EventScript_Trainer);
            count++;
        }
    }
    EXPECT_GE(count, 1);
    EXPECT(RandomDungeon_GetTrainerScript() == RandomDungeon_NewMauville_EventScript_Trainer);
}

TEST("New Mauville dungeon: the pit in New Mauville's unfinished wing leads in from any side, with the notice on the barriers")
{
    u32 i, x, y, found = 0;
    bool32 notice = FALSE;

    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(MAP_NEW_MAUVILLE_INSIDE), MAP_NUM(MAP_NEW_MAUVILLE_INSIDE));
    for (i = 0; i < gMapHeader.events->coordEventCount; i++)
    {
        const struct CoordEvent *event = &gMapHeader.events->coordEvents[i];
        if (event->x >= 48 && event->x <= 49 && event->y >= 5 && event->y <= 6
         && event->script == NewMauville_Inside_EventScript_RandomDungeonEntrance)
            found++;
    }
    for (i = 0; i < gMapHeader.events->bgEventCount; i++)
    {
        const struct BgEvent *event = &gMapHeader.events->bgEvents[i];
        if (event->x == 46 && event->bgUnion.script == NewMauville_Inside_EventScript_RandomDungeonNotice)
            notice = TRUE;
    }
    // Each of the pit's four tiles leads in, and the floor all round it is open.
    EXPECT_EQ(found, 4);
    EXPECT(notice);
    InitMap();
    EXPECT_EQ(MapGridGetMetatileIdAt(48 + MAP_OFFSET, 6 + MAP_OFFSET), 0x2FC);
    for (y = 4; y <= 7; y++)
        for (x = 47; x <= 50; x++)
            EXPECT_EQ(MapGridGetCollisionAt(x + MAP_OFFSET, y + MAP_OFFSET), 0);
    // The wing is reached from the generator room.
    EXPECT_EQ(MapGridGetCollisionAt(40 + MAP_OFFSET, 4 + MAP_OFFSET), 0);
    EXPECT_EQ(MapGridGetCollisionAt(40 + MAP_OFFSET, 5 + MAP_OFFSET), 0);
}

TEST("New Mauville dungeon: Wacan Berries turn up from the second floor")
{
    u32 day, floor, i;
    bool32 firstFloor = FALSE, deeper = FALSE;

    RandomDungeon_ClearRecords();
    for (day = 0; day < 8; day++)
    {
        for (floor = 0; floor < 3; floor++)
        {
            LoadDungeonFloor(MAP_RANDOM_DUNGEON_NEW_MAUVILLE, day * 7 + 3, floor);
            for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
            {
                if (gSaveBlock1Ptr->objectEventTemplates[i].graphicsId != OBJ_EVENT_GFX_ITEM_BALL || IsPrizeObject(i))
                    continue;
                gSpecialVar_LastTalked = i + 1;
                RandomDungeon_SetItemFromLastTalked();
                if (gSpecialVar_0x8000 == ITEM_WACAN_BERRY)
                {
                    if (floor == 0)
                        firstFloor = TRUE;
                    else
                        deeper = TRUE;
                }
            }
        }
    }
    EXPECT(!firstFloor);
    EXPECT(deeper);
}

TEST("Random dungeon: no floor's walls make a swastika-like pinwheel")
{
    static const u16 maps[] = {MAP_RANDOM_DUNGEON_FOREST, MAP_RANDOM_DUNGEON_GRANITE_CAVE, MAP_RANDOM_DUNGEON_FIERY_PATH, MAP_RANDOM_DUNGEON_DESERT, MAP_RANDOM_DUNGEON_NEW_MAUVILLE};
    // Four bars turning round a centre, in cells (the shape the user saw).
    static const u8 bars[4][4] =
    {
        {1, 1, 0, 1},
        {0, 0, 0, 1},
        {1, 0, 0, 0},
        {1, 0, 1, 1},
    };
    u32 m, day;
    s32 x, y;

    SolveAllPuzzles();
    for (m = 0; m < ARRAY_COUNT(maps); m++)
    {
        for (day = 0; day < 6; day++)
        {
            LoadDungeonFloor(maps[m], day * 53 + 11, day % 4);
            EXPECT_EQ(RandomDungeon_CountPinwheels(), 0);
        }
    }
    // The check does see one: draw it on open sand.
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_DESERT, 3, 0);
    for (y = 0; y < 12; y++)
        for (x = 0; x < 12; x++)
            MapGridSetMetatileIdAt(4 + x + MAP_OFFSET, 4 + y + MAP_OFFSET, 0x201);
    for (y = 0; y < 8; y++)
        for (x = 0; x < 8; x++)
            if (bars[y / 2][x / 2])
                MapGridSetMetatileIdAt(8 + x + MAP_OFFSET, 8 + y + MAP_OFFSET, 0x211 | MAPGRID_COLLISION_MASK);
    EXPECT_GT(RandomDungeon_CountPinwheels(), 0);
}

TEST("Random dungeon: reward Pokémon can be up to 5 levels above the dungeon's highest level")
{
    u32 day, mons = 0, maxLevel = 0;
    bool32 magcargo = FALSE;

    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 70, 0, OTID_STRUCT_PLAYER_ID);
    RandomDungeon_ClearRecords();
    for (day = 0; day < 400; day++)
    {
        VarSet(VAR_RANDOM_DUNGEON_DAY, day);
        gSaveBlock1Ptr->location.mapGroup = MAP_GROUP(MAP_RANDOM_DUNGEON_FIERY_PATH_REWARD);
        gSaveBlock1Ptr->location.mapNum = MAP_NUM(MAP_RANDOM_DUNGEON_FIERY_PATH_REWARD);
        FlagClear(FLAG_TEMP_1);
        FlagClear(FLAG_TEMP_2);
        FlagClear(FLAG_TEMP_3);
        RandomDungeon_SetupRewardRoom();
        if (FlagGet(FLAG_TEMP_2))
            continue;
        mons++;
        maxLevel = max(maxLevel, VarGet(VAR_TEMP_3));
        EXPECT_LE(VarGet(VAR_TEMP_3), 40);
        if (VarGet(VAR_TEMP_2) == SPECIES_MAGCARGO)
            magcargo = TRUE;
    }
    EXPECT_GE(mons, 1);
    EXPECT_EQ(maxLevel, 40);
    EXPECT(magcargo); // Evolves at Lv. 38, above the dungeon's Lv. 35.
}

TEST("Random dungeon: after leaving, an Escape Rope leads where it did before going in")
{
    struct WarpData before;

    before.mapGroup = MAP_GROUP(MAP_DEWFORD_TOWN);
    before.mapNum = MAP_NUM(MAP_DEWFORD_TOWN);
    before.warpId = WARP_ID_NONE;
    before.x = 7;
    before.y = 9;
    gSaveBlock1Ptr->escapeWarp = before;
    gSaveBlock3Ptr->randomDungeonEscapeWarpSaved = FALSE;
    gSaveBlock1Ptr->location.mapGroup = MAP_GROUP(MAP_GRANITE_CAVE_STEVENS_ROOM);
    gSaveBlock1Ptr->location.mapNum = MAP_NUM(MAP_GRANITE_CAVE_STEVENS_ROOM);
    RandomDungeon_Enter();
    ResetTasks(); // The warp itself isn't needed.
    // Inside, it leads back out in front of the passage.
    EXPECT_EQ(gSaveBlock1Ptr->escapeWarp.mapNum, MAP_NUM(MAP_GRANITE_CAVE_STEVENS_ROOM));
    EXPECT_EQ(gSaveBlock1Ptr->escapeWarp.x, 9);
    // Still inside (a floor or the reward room): unchanged.
    gSaveBlock1Ptr->location.mapGroup = MAP_GROUP(MAP_RANDOM_DUNGEON_GRANITE_CAVE);
    gSaveBlock1Ptr->location.mapNum = MAP_NUM(MAP_RANDOM_DUNGEON_GRANITE_CAVE);
    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(MAP_RANDOM_DUNGEON_GRANITE_CAVE), MAP_NUM(MAP_RANDOM_DUNGEON_GRANITE_CAVE));
    RandomDungeon_OnMapLoad();
    EXPECT_EQ(gSaveBlock1Ptr->escapeWarp.mapNum, MAP_NUM(MAP_GRANITE_CAVE_STEVENS_ROOM));
    gSaveBlock1Ptr->location.mapGroup = MAP_GROUP(MAP_RANDOM_DUNGEON_GRANITE_CAVE_REWARD);
    gSaveBlock1Ptr->location.mapNum = MAP_NUM(MAP_RANDOM_DUNGEON_GRANITE_CAVE_REWARD);
    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(MAP_RANDOM_DUNGEON_GRANITE_CAVE_REWARD), MAP_NUM(MAP_RANDOM_DUNGEON_GRANITE_CAVE_REWARD));
    RandomDungeon_OnMapLoad();
    EXPECT_EQ(gSaveBlock1Ptr->escapeWarp.mapNum, MAP_NUM(MAP_GRANITE_CAVE_STEVENS_ROOM));
    // Out: the old one is back.
    gSaveBlock1Ptr->location.mapGroup = MAP_GROUP(MAP_GRANITE_CAVE_STEVENS_ROOM);
    gSaveBlock1Ptr->location.mapNum = MAP_NUM(MAP_GRANITE_CAVE_STEVENS_ROOM);
    gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(MAP_GRANITE_CAVE_STEVENS_ROOM), MAP_NUM(MAP_GRANITE_CAVE_STEVENS_ROOM));
    RandomDungeon_OnMapLoad();
    EXPECT_EQ(gSaveBlock1Ptr->escapeWarp.mapGroup, MAP_GROUP(MAP_DEWFORD_TOWN));
    EXPECT_EQ(gSaveBlock1Ptr->escapeWarp.mapNum, MAP_NUM(MAP_DEWFORD_TOWN));
    EXPECT_EQ(gSaveBlock1Ptr->escapeWarp.x, 7);
    EXPECT_EQ(gSaveBlock1Ptr->escapeWarp.y, 9);
    EXPECT(!gSaveBlock3Ptr->randomDungeonEscapeWarpSaved);
}

// ---------------------------------------------------------------------------
// Puzzle rooms
// ---------------------------------------------------------------------------

#define PUZZLE_ROOM 16 // A puzzle room is a whole chunk.

static const u8 *StepOn(s32 x, s32 y)
{
    struct MapPosition position = {.x = x + MAP_OFFSET, .y = y + MAP_OFFSET};
    gSaveBlock1Ptr->pos.x = x;
    gSaveBlock1Ptr->pos.y = y;
    return RandomDungeon_GetStepScript(&position);
}

static u16 TileAt(s32 x, s32 y)
{
    return MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET);
}

static bool32 InPuzzleBlock(s32 x, s32 y)
{
    return RandomDungeon_IsPuzzleTile(x, y);
}

static bool32 FindFullPuzzle(u16 map, u32 *day, u32 floor, s16 *bx, s16 *by)
{
    u32 i;

    for (*day = 1; *day < 200; (*day)++)
    {
        LoadDungeonFloor(map, *day, floor);
        for (i = 0; i < RandomDungeon_GetPuzzleCount(); i++)
        {
            bool32 full;
            RandomDungeon_GetPuzzleOrigin(i, bx, by, &full);
            if (full)
                return TRUE;
        }
    }
    return FALSE;
}

TEST("Random dungeon puzzles: every floor has 1 to 3 puzzle rooms, none where the floor starts or with items and trainers")
{
    u32 day, floor, i, map;
    static const u16 maps[] = {MAP_RANDOM_DUNGEON_FOREST, MAP_RANDOM_DUNGEON_GRANITE_CAVE, MAP_RANDOM_DUNGEON_FIERY_PATH};

    RandomDungeon_ClearRecords();
    for (map = 0; map < ARRAY_COUNT(maps); map++)
    {
        for (day = 0; day < 3; day++) // (Kept short: the test runner allows a minute.)
        {
            for (floor = 0; floor < 4; floor++)
            {
                s16 x, y;

                LoadDungeonFloor(maps[map], day * 29 + 11, floor);
                EXPECT_GE(RandomDungeon_GetPuzzleCount(), 1);
                EXPECT_LE(RandomDungeon_GetPuzzleCount(), RANDOM_DUNGEON_MAX_PUZZLES_PER_FLOOR);
                RandomDungeon_GetEntrancePosition(&x, &y);
                EXPECT(!RandomDungeon_IsPuzzleChunkAt(x, y));
                for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
                {
                    const struct ObjectEventTemplate *template = &gSaveBlock1Ptr->objectEventTemplates[i];
                    // Only a side puzzle's own prize is inside a puzzle room.
                    EXPECT_EQ(RandomDungeon_IsPuzzleChunkAt(template->x, template->y), IsPrizeObject(i));
                    if (IsPrizeObject(i))
                        EXPECT(InPuzzleBlock(template->x, template->y));
                }
            }
        }
    }
}

TEST("Random dungeon puzzles: unsolved, everything but the puzzles can be reached, but not a way down behind one")
{
    u32 day, floor, map, fullSeen = 0;
    static const u16 maps[] = {MAP_RANDOM_DUNGEON_FOREST, MAP_RANDOM_DUNGEON_GRANITE_CAVE, MAP_RANDOM_DUNGEON_FIERY_PATH};

    RandomDungeon_ClearRecords();
    for (map = 0; map < ARRAY_COUNT(maps); map++)
    {
        for (day = 0; day < 2; day++)
        {
            for (floor = 0; floor < 4; floor++)
            {
                s32 w, h, x, y;
                u32 i, openTiles;
                bool32 stairsReached, full = FALSE;
                u8 *seen;
                u16 *queue;
                u32 head = 0, tail = 0;

                LoadDungeonFloor(maps[map], day * 17 + 2, floor);
                for (i = 0; i < RandomDungeon_GetPuzzleCount(); i++)
                {
                    s16 bx, by;
                    bool32 isFull;
                    RandomDungeon_GetPuzzleOrigin(i, &bx, &by, &isFull);
                    full |= isFull;
                }
                // Without pressing a switch.
                sSwitchesBlock = TRUE;
                CountReachable(&stairsReached, &openTiles);
                sSwitchesBlock = FALSE;
                EXPECT_EQ(stairsReached, !full);
                fullSeen += full;

                // Every open tile outside the puzzle blocks is reached.
                w = gBackupMapLayout.width - MAP_OFFSET_W;
                h = gBackupMapLayout.height - MAP_OFFSET_H;
                seen = AllocZeroed(w * h);
                queue = Alloc(w * h * sizeof(u16));
                seen[gSaveBlock1Ptr->pos.y * w + gSaveBlock1Ptr->pos.x] = TRUE;
                queue[tail++] = gSaveBlock1Ptr->pos.y * w + gSaveBlock1Ptr->pos.x;
                while (head < tail)
                {
                    static const s8 dirs[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
                    u32 pos = queue[head++], d;
                    for (d = 0; d < 4; d++)
                    {
                        s32 nx = pos % w + dirs[d][0], ny = pos / w + dirs[d][1];
                        if (IsOpen(nx, ny) && !seen[ny * w + nx])
                        {
                            seen[ny * w + nx] = TRUE;
                            queue[tail++] = ny * w + nx;
                        }
                    }
                }
                for (y = 0; y < h; y++)
                    for (x = 0; x < w; x++)
                        if (IsOpen(x, y) && !InPuzzleBlock(x, y))
                            EXPECT(seen[y * w + x]);
                Free(seen);
                Free(queue);
            }
        }
    }
    EXPECT_GT(fullSeen, 0);
}

TEST("Petalburg Woods puzzles can always be solved, need switches, and never shut the player in")
{
    u32 day, floor, needTwo = 0, total = 0;

    RandomDungeon_ClearRecords();
    for (day = 0; day < 8; day++)
    {
        for (floor = 0; floor < 4; floor++)
        {
            u32 presses;

            LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, day * 31 + 4, floor);
            EXPECT(RandomDungeon_CheckGatePuzzles(&presses));
            EXPECT_GE(presses, 1);
            needTwo += (presses >= 2);
            total++;
        }
    }
    // Almost all need at least two presses.
    EXPECT_GE(needTwo * 10, total * 9);
}

TEST("New Mauville puzzles can always be solved, need switches, and never shut the player in")
{
    u32 day, floor, rooms = 0, hard = 0, floors = 0;

    RandomDungeon_ClearRecords();
    for (day = 0; day < 6; day++)
    {
        for (floor = 0; floor < 4; floor++)
        {
            u32 presses;

            LoadDungeonFloor(MAP_RANDOM_DUNGEON_NEW_MAUVILLE, day * 37 + 2, floor);
            EXPECT(RandomDungeon_CheckGatePuzzles(&presses));
            EXPECT_GE(presses, 2);
            hard += (presses >= 3);
            floors++;
            rooms += RandomDungeon_GetPuzzleCount();
        }
    }
    EXPECT_GT(rooms, 0);
    // On most floors even the easiest room takes three presses or more.
    EXPECT_GE(hard * 3, floors * 2);
}

// Marks New Mauville's raised barrier posts in a chunk: bit 0 green, bit 1 blue.
static void FindRaisedPosts(s32 chunkX, s32 chunkY, u8 raised[16][16])
{
    s32 x, y;

    for (y = 0; y < 16; y++)
    {
        for (x = 0; x < 16; x++)
        {
            u16 id = RandomDungeon_GetFacilityObject(MapGridGetMetatileIdAt(chunkX + x + MAP_OFFSET, chunkY + y + MAP_OFFSET));
            raised[y][x] = (id == 0x301) ? 1 : ((id == 0x303) ? 2 : 0);
        }
    }
}

TEST("New Mauville puzzles: blue and green switches each flip only their own colour of barriers")
{
    u32 day, floor, seenGreen = 0, seenBlue = 0, flipped = 0, changed = 0;

    RandomDungeon_ClearRecords();
    for (day = 0; day < 6 && flipped < 3; day++)
    {
        for (floor = 0; floor < 3; floor++)
        {
            s32 w, h, x, y;

            LoadDungeonFloor(MAP_RANDOM_DUNGEON_NEW_MAUVILLE, day * 13 + 1, floor);
            w = gBackupMapLayout.width - MAP_OFFSET_W;
            h = gBackupMapLayout.height - MAP_OFFSET_H;
            for (y = 0; y < h; y++)
            {
                for (x = 0; x < w; x++)
                {
                    u16 id = RandomDungeon_GetFacilityObject(MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET));
                    u8 before[16][16], after[16][16];
                    s32 tx, ty;
                    struct MapPosition position;
                    bool32 blue = (id == 0x236);

                    seenGreen += (id == 0x301 || id == 0x302);
                    seenBlue += (id == 0x303 || id == 0x304);
                    if ((id != 0x236 && id != 0x22E) || !RandomDungeon_IsPuzzleChunkAt(x, y))
                        continue;
                    FindRaisedPosts(x / 16 * 16, y / 16 * 16, before);
                    position.x = x + MAP_OFFSET;
                    position.y = y + MAP_OFFSET;
                    RandomDungeon_GetStepScript(&position);
                    FindRaisedPosts(x / 16 * 16, y / 16 * 16, after);
                    // The pressed colour's raised posts go down (and others of
                    // that colour may come up); the other colour stays as it was.
                    for (ty = 0; ty < 16; ty++)
                    {
                        for (tx = 0; tx < 16; tx++)
                        {
                            if (before[ty][tx] == (blue ? 2 : 1))
                                EXPECT_EQ(after[ty][tx], 0);
                            if (before[ty][tx] == (blue ? 1 : 2) || after[ty][tx] == (blue ? 1 : 2))
                                EXPECT_EQ(after[ty][tx], before[ty][tx]);
                            changed += (after[ty][tx] != before[ty][tx]);
                        }
                    }
                    EXPECT_GT(changed, 0);
                    changed = 0;
                    flipped++;
                    y = h; // One per floor (the room is now part-flipped).
                    break;
                }
            }
        }
    }
    EXPECT_GT(flipped, 0);
    EXPECT_GT(seenGreen, 0);
    EXPECT_GT(seenBlue, 0);
}

// Grass, tall grass and flowers (with or without a tree's leaves over them).
static bool32 LooksWalkable(u32 id)
{
    return id == METATILE_General_Grass || id == METATILE_General_TallGrass
        || id == METATILE_General_Grass_TreeLeft || id == METATILE_General_Grass_TreeRight
        || id == METATILE_General_TallGrass_TreeLeft || id == METATILE_General_TallGrass_TreeRight;
}

// A raised bush: on open ground, or with the top of the tree below it in front.
static bool32 IsBush(u32 id)
{
    return id == 0x00F || id == 0x35E || id == 0x35F;
}

TEST("Petalburg Woods: no invisible walls, before or after the puzzles are solved")
{
    u32 day, floor, pass;

    for (pass = 0; pass < 2; pass++)
    {
        RandomDungeon_ClearRecords();
        if (pass == 1)
            SolveAllPuzzles();
        for (day = 0; day < 4; day++)
        {
            for (floor = 0; floor < 4; floor++)
            {
                s32 w, h, x, y;

                LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, day * 31 + 4, floor);
                w = gBackupMapLayout.width - MAP_OFFSET_W;
                h = gBackupMapLayout.height - MAP_OFFSET_H;
                for (y = 0; y < h; y++)
                    for (x = 0; x < w; x++)
                        if (LooksWalkable(TileAt(x, y)))
                            EXPECT_EQ(MapGridGetCollisionAt(x + MAP_OFFSET, y + MAP_OFFSET), 0);
            }
        }
    }
}

TEST("Petalburg Woods ponds have their own Pokémon, surfing and fishing")
{
    u32 i, rod;
    u16 species;
    u8 level;

    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 15, 0, OTID_STRUCT_PLAYER_ID);
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, 5, 1);
    EXPECT(RandomDungeon_HasFishingMons());
    for (i = 0; i < 50; i++)
    {
        EXPECT(RandomDungeon_ChooseWaterMon(&species, &level));
        // (Lv. 15 or so: nothing that evolves later yet.)
        EXPECT(species == SPECIES_LOTAD || species == SPECIES_MARILL || species == SPECIES_SURSKIT || species == SPECIES_LOMBRE);
        for (rod = OLD_ROD; rod <= SUPER_ROD; rod++)
        {
            EXPECT(RandomDungeon_ChooseFishingMon(rod, &species, &level));
            if (rod == OLD_ROD)
                EXPECT(species == SPECIES_POLIWAG || species == SPECIES_GOLDEEN);
            else
                EXPECT(species == SPECIES_POLIWAG || species == SPECIES_GOLDEEN || species == SPECIES_KRABBY || species == SPECIES_FEEBAS);
        }
    }
}

TEST("Petalburg Woods puzzles: stepping on flowers flips the bushes, and leaving the room puts them back")
{
    s16 bx, by, switchX = -1, switchY = -1;
    s32 x, y;
    bool32 full;
    u16 before[PUZZLE_ROOM][PUZZLE_ROOM];
    bool8 puzzle[PUZZLE_ROOM][PUZZLE_ROOM];
    u32 changed = 0;

    RandomDungeon_ClearRecords();
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, 77, 1);
    RandomDungeon_GetPuzzleOrigin(0, &bx, &by, &full);
    for (y = 0; y < PUZZLE_ROOM; y++)
    {
        for (x = 0; x < PUZZLE_ROOM; x++)
        {
            before[y][x] = TileAt(bx + x, by + y);
            puzzle[y][x] = RandomDungeon_IsPuzzleTile(bx + x, by + y);
            if (before[y][x] == 0x004 && puzzle[y][x] && switchX < 0)
            {
                switchX = bx + x;
                switchY = by + y;
            }
        }
    }
    ASSUME(switchX >= 0);

    EXPECT(StepOn(switchX, switchY) == NULL);
    for (y = 0; y < PUZZLE_ROOM; y++)
    {
        for (x = 0; x < PUZZLE_ROOM; x++)
        {
            u16 now = TileAt(bx + x, by + y);
            bool32 tallGrass = (before[y][x] == METATILE_General_TallGrass || before[y][x] == METATILE_General_TallGrass_TreeLeft
                             || before[y][x] == METATILE_General_TallGrass_TreeRight);

            if (IsBush(before[y][x]) && now == before[y][x]) // A fixed bush (rock under a tree's leaves).
            {
                EXPECT_NE(MapGridGetCollisionAt(bx + x + MAP_OFFSET, by + y + MAP_OFFSET), 0);
            }
            else if (IsBush(before[y][x])) // Bush: sunk into grass (under leaves, if it's under a tree).
            {
                EXPECT(now == METATILE_General_TallGrass || now == METATILE_General_TallGrass_TreeLeft || now == METATILE_General_TallGrass_TreeRight);
                EXPECT_EQ(MapGridGetCollisionAt(bx + x + MAP_OFFSET, by + y + MAP_OFFSET), 0);
                changed++;
            }
            else if (tallGrass && puzzle[y][x]) // Sunken gate: risen.
            {
                EXPECT(IsBush(now));
                EXPECT_NE(MapGridGetCollisionAt(bx + x + MAP_OFFSET, by + y + MAP_OFFSET), 0);
                changed++;
            }
            else
            {
                EXPECT_EQ(now, before[y][x]);
            }
        }
    }
    EXPECT_GT(changed, 0);

    // Out of the room (the way in is never in a puzzle room): back as it was.
    RandomDungeon_GetEntrancePosition(&bx, &by);
    StepOn(bx, by + 1);
    RandomDungeon_GetPuzzleOrigin(0, &bx, &by, &full);
    for (y = 0; y < PUZZLE_ROOM; y++)
        for (x = 0; x < PUZZLE_ROOM; x++)
            EXPECT_EQ(TileAt(bx + x, by + y), before[y][x]);
}

TEST("Petalburg Woods puzzles: reaching the way down solves the puzzle, and the gates stay down")
{
    u32 day;
    s16 bx, by, stairsX, stairsY;
    s32 x, y;

    RandomDungeon_ClearRecords();
    ASSUME(FindFullPuzzle(MAP_RANDOM_DUNGEON_FOREST, &day, 1, &bx, &by));
    RandomDungeon_GetStairsPosition(&stairsX, &stairsY);
    // The hollow is in a tree of the puzzle room; the tile below it is the goal.
    EXPECT(stairsX >= bx && stairsX < bx + PUZZLE_ROOM && stairsY >= by && stairsY < by + PUZZLE_ROOM);
    StepOn(stairsX, stairsY + 1);
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, day, 1);
    // Only the fixed bushes in front of trees are left.
    for (y = 0; y < PUZZLE_ROOM; y++)
        for (x = 0; x < PUZZLE_ROOM; x++)
            if (IsBush(TileAt(bx + x, by + y)))
                EXPECT(!IsBush(TileAt(bx + x, by + y + 1)) && MapGridGetCollisionAt(bx + x + MAP_OFFSET, by + y + 1 + MAP_OFFSET) != 0);
    RandomDungeon_ClearRecords();
}

TEST("Petalburg Woods: no tree's top is cut off by what stands above it")
{
    u32 day, floor;

    RandomDungeon_ClearRecords();
    for (day = 0; day < 6; day++)
    {
        for (floor = 0; floor < 4; floor++)
        {
            s32 w, h, x, y;

            LoadDungeonFloor(MAP_RANDOM_DUNGEON_FOREST, day * 53 + 7, floor);
            w = gBackupMapLayout.width - MAP_OFFSET_W;
            h = gBackupMapLayout.height - MAP_OFFSET_H;
            for (y = 1; y < h; y++)
            {
                for (x = 0; x < w; x++)
                {
                    u32 id = TileAt(x, y), above = TileAt(x, y - 1);

                    if (above >= 0x1D4 && above <= 0x1E7) // Another tree.
                        continue;
                    if (above == METATILE_General_SecretBase_TreeLeft || above == METATILE_General_SecretBase_TreeRight) // The way down.
                        continue;
                    if (id == 0x1D4 || id == 0x1D6)
                        EXPECT(above == METATILE_General_Grass_TreeLeft || above == METATILE_General_TallGrass_TreeLeft || above == 0x35E);
                    if (id == 0x1D5 || id == 0x1D7)
                        EXPECT(above == METATILE_General_Grass_TreeRight || above == METATILE_General_TallGrass_TreeRight || above == 0x35F);
                }
            }
        }
    }
}

// The cracked tiles of the first puzzle on a Granite Cave floor.
static u32 FindCrackedTiles(s16 *xs, s16 *ys, s16 *boulderX, s16 *boulderY)
{
    s16 bx, by;
    s32 x, y;
    bool32 full;
    u32 count = 0;

    RandomDungeon_GetPuzzleOrigin(0, &bx, &by, &full);
    *boulderX = *boulderY = -1;
    for (y = 0; y < PUZZLE_ROOM; y++)
    {
        for (x = 0; x < PUZZLE_ROOM; x++)
        {
            if (TileAt(bx + x, by + y) == METATILE_Cave_CrackedFloor)
            {
                xs[count] = bx + x;
                ys[count] = by + y;
                count++;
            }
            else if (TileAt(bx + x, by + y) == 0x250)
            {
                *boulderX = bx + x;
                *boulderY = by + y;
            }
        }
    }
    return count;
}

TEST("Granite Cave puzzles: stepping on every cracked tile crumbles the boulder, and it stays gone")
{
    s16 xs[64], ys[64], boulderX, boulderY;
    u32 count, i;

    RandomDungeon_ClearRecords();
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_GRANITE_CAVE, 33, 2);
    count = FindCrackedTiles(xs, ys, &boulderX, &boulderY);
    EXPECT_GE(count, 14);
    EXPECT_GE(boulderX, 0);
    EXPECT_NE(MapGridGetCollisionAt(boulderX + MAP_OFFSET, boulderY + MAP_OFFSET), 0);
    for (i = 0; i < count; i++)
    {
        const u8 *script = StepOn(xs[i], ys[i]);
        if (i + 1 < count)
        {
            EXPECT(script == NULL);
            // The tile stood on holds; the one before has broken.
            EXPECT_EQ(TileAt(xs[i], ys[i]), METATILE_Cave_CrackedFloor);
            if (i > 0)
                EXPECT_EQ(TileAt(xs[i - 1], ys[i - 1]), METATILE_Cave_CrackedFloor_Hole);
        }
        else
        {
            EXPECT(script == RandomDungeon_EventScript_CrackedFloorSolved);
        }
    }
    EXPECT_EQ(TileAt(boulderX, boulderY), 0x201); // Cave floor.
    EXPECT_EQ(MapGridGetCollisionAt(boulderX + MAP_OFFSET, boulderY + MAP_OFFSET), 0);

    // Still open when the floor is generated again.
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_GRANITE_CAVE, 33, 2);
    EXPECT_EQ(TileAt(boulderX, boulderY), 0x201); // Cave floor.
    RandomDungeon_ClearRecords();
}

// The game only runs step scripts for steps it counts (FieldGetPlayerInput);
// cracked floor is normally a forced-movement tile, where it counts none.
TEST("Granite Cave puzzles: steps onto cracked floor count, so the puzzle sees them")
{
    s16 xs[64], ys[64], boulderX, boulderY;
    struct FieldInput input;
    struct ObjectEvent savedPlayer;
    u8 savedId = gPlayerAvatar.objectEventId;
    u8 savedTransition = gPlayerAvatar.tileTransitionState;
    u8 savedRunning = gPlayerAvatar.runningState;

    RandomDungeon_ClearRecords();
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_GRANITE_CAVE, 33, 2);
    ASSUME(FindCrackedTiles(xs, ys, &boulderX, &boulderY) >= 1);
    savedPlayer = gObjectEvents[0];
    gPlayerAvatar.objectEventId = 0;
    gObjectEvents[0].currentCoords.x = xs[0] + MAP_OFFSET;
    gObjectEvents[0].currentCoords.y = ys[0] + MAP_OFFSET;
    gPlayerAvatar.tileTransitionState = T_TILE_CENTER;
    gPlayerAvatar.runningState = MOVING;
    FieldClearPlayerInput(&input);
    FieldGetPlayerInput(&input, 0, DPAD_UP);
    EXPECT(input.tookStep);
    gObjectEvents[0] = savedPlayer;
    gPlayerAvatar.objectEventId = savedId;
    gPlayerAvatar.tileTransitionState = savedTransition;
    gPlayerAvatar.runningState = savedRunning;
}

TEST("Granite Cave puzzles: walking into a hole is a fall, and leaving the room mends the floor")
{
    s16 xs[64], ys[64], boulderX, boulderY, x, y;
    u32 count;

    RandomDungeon_ClearRecords();
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_GRANITE_CAVE, 34, 1);
    count = FindCrackedTiles(xs, ys, &boulderX, &boulderY);
    ASSUME(count >= 2);
    EXPECT(StepOn(xs[0], ys[0]) == NULL);
    EXPECT(StepOn(xs[1], ys[1]) == NULL);
    EXPECT_EQ(TileAt(xs[0], ys[0]), METATILE_Cave_CrackedFloor_Hole);
    EXPECT(StepOn(xs[0], ys[0]) == RandomDungeon_EventScript_PuzzleFall);

    RandomDungeon_GetEntrancePosition(&x, &y);
    StepOn(x, y + 1);
    EXPECT_EQ(TileAt(xs[0], ys[0]), METATILE_Cave_CrackedFloor);
    EXPECT(StepOn(xs[0], ys[0]) == NULL);
}

TEST("Random dungeon puzzles: a side puzzle's prize stays taken")
{
    u32 day, i, count, prize = 0xFF;

    for (day = 1; day < 100 && prize == 0xFF; day++)
    {
        RandomDungeon_ClearRecords();
        LoadDungeonFloor(MAP_RANDOM_DUNGEON_GRANITE_CAVE, day, 0);
        for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
            if (IsPrizeObject(i))
                prize = i;
    }
    day--;
    ASSUME(prize != 0xFF);
    count = RandomDungeon_GetObjectEventCount();
    gSpecialVar_LastTalked = prize + 1;
    RandomDungeon_SetItemFromLastTalked();
    EXPECT_NE(gSpecialVar_0x8000, ITEM_NONE);
    EXPECT_GE(gSpecialVar_0x8001, 1);
    RandomDungeon_MarkItemTaken();
    LoadDungeonFloor(MAP_RANDOM_DUNGEON_GRANITE_CAVE, day, 0);
    EXPECT_EQ(RandomDungeon_GetObjectEventCount(), count - 1);
    for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
        EXPECT(!IsPrizeObject(i) || gSaveBlock1Ptr->objectEventTemplates[i].flagId != FLAG_TEMP_11 + RANDOM_DUNGEON_MAX_ITEMS_PER_FLOOR + (prize - (count - 1)));
    RandomDungeon_ClearRecords();
}

TEST("Random dungeon: Pokémon met in a dungeon or its reward room get the dungeon's own location")
{
    static const u16 maps[] = {MAP_RANDOM_DUNGEON_FOREST, MAP_RANDOM_DUNGEON_FOREST_REWARD,
                               MAP_RANDOM_DUNGEON_GRANITE_CAVE, MAP_RANDOM_DUNGEON_GRANITE_CAVE_REWARD,
                               MAP_RANDOM_DUNGEON_FIERY_PATH, MAP_RANDOM_DUNGEON_FIERY_PATH_REWARD,
                               MAP_RANDOM_DUNGEON_DESERT, MAP_RANDOM_DUNGEON_DESERT_REWARD,
                               MAP_RANDOM_DUNGEON_NEW_MAUVILLE, MAP_RANDOM_DUNGEON_NEW_MAUVILLE_REWARD};
    static const u16 mapsecs[] = {MAPSEC_PETALBURG_DEPTHS, MAPSEC_PETALBURG_DEPTHS,
                                  MAPSEC_GRANITE_DEPTHS, MAPSEC_GRANITE_DEPTHS,
                                  MAPSEC_FIERY_DEPTHS, MAPSEC_FIERY_DEPTHS,
                                  MAPSEC_DESERT_DEPTHS, MAPSEC_DESERT_DEPTHS,
                                  MAPSEC_NEW_MAUVILLE_DEPTHS, MAPSEC_NEW_MAUVILLE_DEPTHS};
    struct WarpData savedLocation = gSaveBlock1Ptr->location;
    u8 name[32];
    u32 i;

    for (i = 0; i < ARRAY_COUNT(maps); i++)
    {
        // Where the game reads a new Pokémon's met location from.
        gSaveBlock1Ptr->location.mapGroup = MAP_GROUP(maps[i]);
        gSaveBlock1Ptr->location.mapNum = MAP_NUM(maps[i]);
        EXPECT_EQ(GetCurrentRegionMapSectionId(), mapsecs[i]);
    }
    gSaveBlock1Ptr->location = savedLocation;
    GetMapName(name, MAPSEC_PETALBURG_DEPTHS, 0);
    EXPECT_EQ(StringCompare(name, COMPOUND_STRING("Petalburg Depths")), 0);
    GetMapName(name, MAPSEC_GRANITE_DEPTHS, 0);
    EXPECT_EQ(StringCompare(name, COMPOUND_STRING("Granite Depths")), 0);
    GetMapName(name, MAPSEC_FIERY_DEPTHS, 0);
    EXPECT_EQ(StringCompare(name, COMPOUND_STRING("Fiery Depths")), 0);
    GetMapName(name, MAPSEC_DESERT_DEPTHS, 0);
    EXPECT_EQ(StringCompare(name, COMPOUND_STRING("Desert Depths")), 0);
    GetMapName(name, MAPSEC_NEW_MAUVILLE_DEPTHS, 0);
    EXPECT_EQ(StringCompare(name, COMPOUND_STRING("Mauville Depths")), 0); // (16 letters at most.)
}

TEST("Fiery Path puzzles: every vent field can be crossed and never shuts the player in")
{
    u32 day, floor, fewest, seen = 0;

    RandomDungeon_ClearRecords();
    for (day = 0; day < 4; day++)
    {
        for (floor = 0; floor < 7; floor++)
        {
            LoadDungeonFloor(MAP_RANDOM_DUNGEON_FIERY_PATH, day * 23 + 4, floor);
            EXPECT(RandomDungeon_CheckVentPuzzles(&fewest));
            if (RandomDungeon_GetPuzzleCount() > 0)
            {
                // Not just a walk: at least a few blasts.
                EXPECT_GE(fewest, 3);
                seen++;
            }
        }
    }
    EXPECT_GT(seen, 0);
}

TEST("Fiery Path puzzles: stepping onto a vent blasts the player on until something stops them")
{
    u32 day, blasts = 0, d;
    s16 bx, by;
    s32 x, y;
    static const s8 dirs[][2] = {[DIR_SOUTH] = {0, 1}, [DIR_NORTH] = {0, -1}, [DIR_WEST] = {-1, 0}, [DIR_EAST] = {1, 0}};

    RandomDungeon_ClearRecords();
    // A full puzzle, so no prize ball lies in the field.
    EXPECT(FindFullPuzzle(MAP_RANDOM_DUNGEON_FIERY_PATH, &day, 2, &bx, &by));
    for (y = by; y < by + PUZZLE_ROOM; y++)
    {
        for (x = bx; x < bx + PUZZLE_ROOM; x++)
        {
            if (!IsVentTile(x, y))
                continue;
            for (d = DIR_SOUTH; d <= DIR_EAST; d++)
            {
                s32 ex = x, ey = y, count = 0, i;
                const u8 *script;
                u8 expected[64];
                u8 slide = (d == DIR_SOUTH) ? MOVEMENT_ACTION_SLIDE_DOWN : (d == DIR_NORTH) ? MOVEMENT_ACTION_SLIDE_UP
                         : (d == DIR_WEST) ? MOVEMENT_ACTION_SLIDE_LEFT : MOVEMENT_ACTION_SLIDE_RIGHT;
                u8 jump2 = (d == DIR_SOUTH) ? MOVEMENT_ACTION_JUMP_2_DOWN : (d == DIR_NORTH) ? MOVEMENT_ACTION_JUMP_2_UP
                         : (d == DIR_WEST) ? MOVEMENT_ACTION_JUMP_2_LEFT : MOVEMENT_ACTION_JUMP_2_RIGHT;
                u8 jump3 = (d == DIR_SOUTH) ? MOVEMENT_ACTION_JUMP_3_DOWN : (d == DIR_NORTH) ? MOVEMENT_ACTION_JUMP_3_UP
                         : (d == DIR_WEST) ? MOVEMENT_ACTION_JUMP_3_LEFT : MOVEMENT_ACTION_JUMP_3_RIGHT;

                // Where the blast should end: on over the vents (and over
                // lava) until the next tile is blocked or plain ground is
                // reached. A slide per tile; lava is leapt like a ledge.
                while (IsVentTile(ex, ey))
                {
                    s32 nx = ex + dirs[d][0], ny = ey + dirs[d][1], span;

                    while (IsPuzzleLava(nx, ny))
                    {
                        nx += dirs[d][0];
                        ny += dirs[d][1];
                    }
                    if (!IsOpen(nx, ny) || !RandomDungeon_IsPuzzleTile(nx, ny))
                        break;
                    span = abs(nx - ex) + abs(ny - ey);
                    if (span == 1)
                        expected[count++] = slide;
                    else if (span == 2)
                        expected[count++] = jump2;
                    else if (span == 3)
                        expected[count++] = jump3;
                    else
                        EXPECT_LE(span, 3); // Lava strips are a cell (2 tiles) wide.
                    ex = nx;
                    ey = ny;
                }
                gObjectEvents[gPlayerAvatar.objectEventId].facingDirection = d;
                script = StepOn(x, y);
                if (count == 0)
                {
                    EXPECT(script == NULL);
                    continue;
                }
                EXPECT(script == RandomDungeon_EventScript_VentBlast);
                for (i = 0; i < count; i++)
                    EXPECT_EQ(gRandomDungeonVentMovement[i], expected[i]);
                EXPECT_EQ(gRandomDungeonVentMovement[count], MOVEMENT_ACTION_STEP_END);
                blasts++;
            }
        }
    }
    EXPECT_GT(blasts, 0);
}

TEST("Random dungeon reward rooms: the way in leads back up a floor, and a separate exit leads out")
{
    static const struct { u16 map; s16 arriveX, arriveY; const u8 *backUp, *exit; } rooms[] =
    {
        {MAP_RANDOM_DUNGEON_FOREST_REWARD, 12, 21, RandomDungeon_ForestReward_EventScript_BackUp, RandomDungeon_ForestReward_EventScript_Exit},
        {MAP_RANDOM_DUNGEON_GRANITE_CAVE_REWARD, 12, 16, RandomDungeon_GraniteCaveReward_EventScript_BackUp, RandomDungeon_GraniteCaveReward_EventScript_Exit},
        {MAP_RANDOM_DUNGEON_FIERY_PATH_REWARD, 12, 16, RandomDungeon_FieryPathReward_EventScript_BackUp, RandomDungeon_FieryPathReward_EventScript_Exit},
        {MAP_RANDOM_DUNGEON_DESERT_REWARD, 12, 16, RandomDungeon_DesertReward_EventScript_BackUp, RandomDungeon_DesertReward_EventScript_Exit},
        {MAP_RANDOM_DUNGEON_NEW_MAUVILLE_REWARD, 12, 16, RandomDungeon_NewMauvilleReward_EventScript_BackUp, RandomDungeon_NewMauvilleReward_EventScript_Exit},
    };
    u32 r, i;

    for (r = 0; r < ARRAY_COUNT(rooms); r++)
    {
        const struct MapHeader *header = Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(rooms[r].map), MAP_NUM(rooms[r].map));
        bool32 backUpInFront = FALSE, exitSeen = FALSE;

        for (i = 0; i < header->events->coordEventCount; i++)
        {
            const struct CoordEvent *event = &header->events->coordEvents[i];
            // The way back is the door the player arrives in front of.
            if (event->script == rooms[r].backUp && event->x == rooms[r].arriveX && event->y == rooms[r].arriveY - 1)
                backUpInFront = TRUE;
            if (event->script == rooms[r].exit)
            {
                exitSeen = TRUE;
                EXPECT_GE(abs(event->x - rooms[r].arriveX) + abs(event->y - rooms[r].arriveY), 3);
            }
        }
        EXPECT(backUpInFront);
        EXPECT(exitSeen);
    }
}

static bool32 IsFacilityObject(u16 id)
{
    static const u16 objects[] = {0x301, 0x302, 0x303, 0x304, 0x22E, 0x236, 0x2C0, 0x2C1, 0x2C2, 0x2C3, 0x247, 0x2F8, 0x2F9};
    u32 i;

    id = RandomDungeon_GetFacilityObject(id);
    for (i = 0; i < ARRAY_COUNT(objects); i++)
        if (id == objects[i])
            return TRUE;
    return FALSE;
}

// The pieces New Mauville's walls are drawn with.
static bool32 IsFacilityWallPiece(u16 id)
{
    static const u16 walls[] = {0x208, 0x21F, 0x227, 0x268, 0x26A, 0x270, 0x272, 0x278, 0x27A, 0x280, 0x282, 0x293, 0x294, 0x295, 0x296,
                                0x35B, 0x35C, 0x35D, 0x35E, 0x35F, 0x364, 0x365, 0x366, 0x367};
    u32 i;

    for (i = 0; i < ARRAY_COUNT(walls); i++)
        if (id == walls[i])
            return TRUE;
    return FALSE;
}

TEST("New Mauville dungeon: nothing stands on a wall's rim, not even a barrier post")
{
    u32 day, floor, solved;

    for (solved = 0; solved < 2; solved++)
    {
        RandomDungeon_ClearRecords();
        if (solved)
            SolveAllPuzzles();
        for (day = 0; day < 3; day++)
        {
            for (floor = 0; floor < 3; floor++)
            {
                s32 x, y, w, h;

                LoadDungeonFloor(MAP_RANDOM_DUNGEON_NEW_MAUVILLE, day * 19 + 3 + solved, floor);
                w = gBackupMapLayout.width - MAP_OFFSET_W;
                h = gBackupMapLayout.height - MAP_OFFSET_H;
                for (y = 0; y < h - 1; y++)
                {
                    for (x = 0; x < w; x++)
                    {
                        u16 id = MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET);
                        u16 below = MapGridGetMetatileIdAt(x + MAP_OFFSET, y + 1 + MAP_OFFSET);
                        bool32 wallBelow = IsFacilityWallPiece(below);

                        if (IsFacilityObject(id) || (id >= 0x353 && id <= 0x35A))
                            EXPECT(!wallBelow);
                    }
                }
            }
        }
    }
}

// Whether a metatile is part of a pond (Woods), rubble (Granite Cave, the
// desert), a lava pool (Fiery Path) or a pile of crates (New Mauville).
static bool32 IsPatchTile(u16 map, u16 id)
{
    if (map == MAP_RANDOM_DUNGEON_NEW_MAUVILLE)
        return (id >= 0x2C0 && id <= 0x2C3) || id == 0x247;
    if (map == MAP_RANDOM_DUNGEON_GRANITE_CAVE || map == MAP_RANDOM_DUNGEON_DESERT)
        return id == 0x202 || id == 0x203;
    if (map == MAP_RANDOM_DUNGEON_FOREST)
        return id == 0x0A1 || (id >= 0x0B0 && id <= 0x0B2) || id == 0x0B8 || id == 0x0BA || id == 0x0C0 || id == 0x0C2;
    return id == 0x2BD || id == 0x333 || (id >= 0x32A && id <= 0x32C) || id == 0x332 || id == 0x334
        || (id >= 0x33A && id <= 0x33C) || id == 0x31E || id == 0x31F || id == 0x324 || id == 0x325;
}

TEST("Random dungeon patches: ponds, rubble and lava pools appear, are walked round and never touch the rock")
{
    static const u16 maps[] = {MAP_RANDOM_DUNGEON_FOREST, MAP_RANDOM_DUNGEON_GRANITE_CAVE, MAP_RANDOM_DUNGEON_FIERY_PATH, MAP_RANDOM_DUNGEON_DESERT};
    u32 m, day, floor;

    SolveAllPuzzles();
    for (m = 0; m < ARRAY_COUNT(maps); m++)
    {
        u32 floorsWithPatches = 0;

        for (day = 0; day < 3; day++)
        {
            for (floor = 0; floor < 3; floor++)
            {
                s32 w, h, x, y;
                u32 patchTiles = 0;

                LoadDungeonFloor(maps[m], day * 31 + 7, floor);
                w = gBackupMapLayout.width - MAP_OFFSET_W;
                h = gBackupMapLayout.height - MAP_OFFSET_H;
                for (y = 0; y < h; y++)
                {
                    for (x = 0; x < w; x++)
                    {
                        s32 dx, dy;

                        // No dark pits outside puzzle rooms (the user didn't want them).
                        if (!RandomDungeon_IsPuzzleChunkAt(x, y))
                            EXPECT_NE(TileAt(x, y), METATILE_Cave_CrackedFloor_Hole);
                        // (Puzzle rooms have rubble of their own.)
                        if (!IsPatchTile(maps[m], TileAt(x, y)) || RandomDungeon_IsPuzzleChunkAt(x, y))
                            continue;
                        patchTiles++;
                        // Blocked (ponds are water a level down: surfed, not walked), and only patch or open ground round it.
                        if (maps[m] == MAP_RANDOM_DUNGEON_FOREST)
                        {
                            EXPECT_EQ(MapGridGetCollisionAt(x + MAP_OFFSET, y + MAP_OFFSET), 0);
                            EXPECT_EQ(MapGridGetElevationAt(x + MAP_OFFSET, y + MAP_OFFSET), 1);
                            EXPECT(MetatileBehavior_IsSurfableWaterOrUnderwater(MapGridGetMetatileBehaviorAt(x + MAP_OFFSET, y + MAP_OFFSET)));
                            continue;
                        }
                        EXPECT_NE(MapGridGetCollisionAt(x + MAP_OFFSET, y + MAP_OFFSET), 0);
                        for (dy = -1; dy <= 1; dy++)
                            for (dx = -1; dx <= 1; dx++)
                                EXPECT(IsPatchTile(maps[m], TileAt(x + dx, y + dy)) || MapGridGetCollisionAt(x + dx + MAP_OFFSET, y + dy + MAP_OFFSET) == 0);
                    }
                }
                floorsWithPatches += (patchTiles > 0);
            }
        }
        EXPECT_GE(floorsWithPatches, 5);
    }
}

TEST("New Mauville dungeon: piles of crates appear, are walked round and never touch the walls")
{
    u32 day, floor, floorsWithPatches = 0;

    SolveAllPuzzles();
    for (day = 0; day < 3; day++) // (Its own test: the shared one would run past the minute.)
    {
        for (floor = 0; floor < 2; floor++)
        {
            s32 w, h, x, y, dx, dy;
            u32 patchTiles = 0;

            LoadDungeonFloor(MAP_RANDOM_DUNGEON_NEW_MAUVILLE, day * 31 + 7, floor);
            w = gBackupMapLayout.width - MAP_OFFSET_W;
            h = gBackupMapLayout.height - MAP_OFFSET_H;
            for (y = 0; y < h; y++)
            {
                for (x = 0; x < w; x++)
                {
                    if (!IsPatchTile(MAP_RANDOM_DUNGEON_NEW_MAUVILLE, TileAt(x, y)) || RandomDungeon_IsPuzzleChunkAt(x, y))
                        continue;
                    patchTiles++;
                    EXPECT_NE(MapGridGetCollisionAt(x + MAP_OFFSET, y + MAP_OFFSET), 0);
                    for (dy = -1; dy <= 1; dy++)
                        for (dx = -1; dx <= 1; dx++)
                            EXPECT(IsPatchTile(MAP_RANDOM_DUNGEON_NEW_MAUVILLE, TileAt(x + dx, y + dy)) || MapGridGetCollisionAt(x + dx + MAP_OFFSET, y + dy + MAP_OFFSET) == 0);
                }
            }
            floorsWithPatches += (patchTiles > 0);
        }
    }
    EXPECT_GE(floorsWithPatches, 3);
}

TEST("Fiery Path puzzles: some vent fields are cut by lava that only a blast can cross")
{
    u32 day, floor, withLava = 0;

    RandomDungeon_ClearRecords();
    for (day = 0; day < 4; day++)
    {
        for (floor = 0; floor < 5; floor++)
        {
            u32 i;
            bool32 lava = FALSE;

            LoadDungeonFloor(MAP_RANDOM_DUNGEON_FIERY_PATH, day * 19 + 3, floor);
            for (i = 0; i < RandomDungeon_GetPuzzleCount(); i++)
            {
                s16 bx, by;
                s32 x, y;
                bool32 full;

                RandomDungeon_GetPuzzleOrigin(i, &bx, &by, &full);
                for (y = by; y < by + PUZZLE_ROOM; y++)
                {
                    for (x = bx; x < bx + PUZZLE_ROOM; x++)
                    {
                        if (!IsPuzzleLava(x, y))
                            continue;
                        lava = TRUE;
                        // Never walked on.
                        EXPECT_NE(MapGridGetCollisionAt(x + MAP_OFFSET, y + MAP_OFFSET), 0);
                    }
                }
            }
            withLava += lava;
        }
    }
    EXPECT_GT(withLava, 0);
}

TEST("Fiery Path puzzles: no cooling lava rooms (switched off) and every way down sits in a straight rock face")
{
    u32 day, floor, count;

    RandomDungeon_ClearRecords();
    for (day = 0; day < 4; day++)
    {
        for (floor = 0; floor < 6; floor++)
        {
            s16 sx, sy;

            LoadDungeonFloor(MAP_RANDOM_DUNGEON_FIERY_PATH, day * 23 + 5, floor);
            EXPECT(RandomDungeon_CheckCrustPuzzles(&count));
            EXPECT_EQ(count, 0);
            // The cave mouth has rock face (or a passage's side wall) beside it, not corners.
            RandomDungeon_GetStairsPosition(&sx, &sy);
            EXPECT_EQ(TileAt(sx, sy), METATILE_Lavaridge_CaveEntrance_Bottom);
            EXPECT(TileAt(sx - 1, sy) == METATILE_Lavaridge_RockWall || TileAt(sx - 1, sy) == 0x307 || TileAt(sx - 1, sy) == 0x271);
            EXPECT(TileAt(sx + 1, sy) == METATILE_Lavaridge_RockWall);
            EXPECT(TileAt(sx + 2, sy) != 0x27B && TileAt(sx + 2, sy) != 0x27C);
            EXPECT(TileAt(sx - 1, sy) != 0x27B && TileAt(sx - 1, sy) != 0x27C);
        }
    }
}

TEST("Granite Cave puzzles: Strength boulder rooms guard side prizes once Strength can be used")
{
    u32 day, floor, count, total = 0;

    RandomDungeon_ClearRecords();
    // Without the Heat Badge and HM04, never.
    for (day = 0; day < 3; day++)
    {
        for (floor = 0; floor < 4; floor++)
        {
            LoadDungeonFloor(MAP_RANDOM_DUNGEON_GRANITE_CAVE, day * 31 + 7, floor);
            EXPECT(RandomDungeon_CheckBoulderPuzzles(&count));
            EXPECT_EQ(count, 0);
        }
    }
    FlagSet(FLAG_BADGE04_GET);
    AddBagItem(ITEM_HM04, 1);
    for (day = 0; day < 4; day++)
    {
        for (floor = 0; floor < 4; floor++)
        {
            LoadDungeonFloor(MAP_RANDOM_DUNGEON_GRANITE_CAVE, day * 31 + 7, floor);
            // Only side puzzles, every one solvable, with its boulders there.
            EXPECT(RandomDungeon_CheckBoulderPuzzles(&count));
            total += count;
        }
    }
    EXPECT_GT(total, 0);
}

TEST("Desert puzzles: 1 to 3 a floor, quicksand and dune rooms both, each solvable and guarding what's behind it")
{
    u32 day, floor, i, quicksand = 0, dunes = 0, fullSeen = 0;

    RandomDungeon_ClearRecords();
    for (day = 0; day < 3; day++) // (Kept short: the test runner allows a minute.)
    {
        for (floor = 0; floor < 4; floor++)
        {
            u32 count, fewest, openTiles;
            bool32 stairsReached, full = FALSE;
            s16 x, y;

            LoadDungeonFloor(MAP_RANDOM_DUNGEON_DESERT, day * 29 + 11, floor);
            EXPECT_GE(RandomDungeon_GetPuzzleCount(), 1);
            EXPECT_LE(RandomDungeon_GetPuzzleCount(), RANDOM_DUNGEON_MAX_PUZZLES_PER_FLOOR);
            RandomDungeon_GetEntrancePosition(&x, &y);
            EXPECT(!RandomDungeon_IsPuzzleChunkAt(x, y));
            EXPECT(RandomDungeon_CheckQuicksandPuzzles(&count, &fewest));
            quicksand += count;
            if (count > 0)
                EXPECT_GE(fewest, 2);
            // Dunes: every room solvable, its dunes there (also for the way down).
            EXPECT(RandomDungeon_CheckBoulderPuzzles(&count));
            dunes += count;
            for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
            {
                const struct ObjectEventTemplate *template = &gSaveBlock1Ptr->objectEventTemplates[i];
                // Only a side puzzle's own prize and dunes are inside a puzzle room.
                if (template->graphicsId == OBJ_EVENT_GFX_SAND_DUNE)
                    EXPECT(InPuzzleBlock(template->x, template->y));
                else
                    EXPECT_EQ(RandomDungeon_IsPuzzleChunkAt(template->x, template->y), IsPrizeObject(i));
            }
            // Without crossing the quicksand or filling a sinkhole, a way down
            // behind a puzzle can't be reached.
            for (i = 0; i < RandomDungeon_GetPuzzleCount(); i++)
            {
                s16 bx, by;
                bool32 isFull;
                RandomDungeon_GetPuzzleOrigin(i, &bx, &by, &isFull);
                full |= isFull;
            }
            sSwitchesBlock = TRUE;
            CountReachable(&stairsReached, &openTiles);
            sSwitchesBlock = FALSE;
            EXPECT_EQ(stairsReached, !full);
            fullSeen += full;
        }
    }
    EXPECT_GT(quicksand, 0);
    EXPECT_GT(dunes, 0);
    EXPECT_GT(fullSeen, 0);
}

TEST("Desert puzzles: quicksand drags the player a tile the way its ripples point, and sinkholes sink them")
{
    u32 day, floor, pulls = 0, sinks = 0;
    s32 x, y;

    RandomDungeon_ClearRecords();
    for (day = 1; day < 40 && (pulls == 0 || sinks == 0); day++)
    {
        for (floor = 0; floor < 3; floor++)
        {
            LoadDungeonFloor(MAP_RANDOM_DUNGEON_DESERT, day, floor);
            for (y = 0; y < gBackupMapLayout.height - MAP_OFFSET_H; y++)
            {
                for (x = 0; x < gBackupMapLayout.width - MAP_OFFSET_W; x++)
                {
                    struct MapPosition position;
                    const u8 *script;
                    u16 id;
                    s32 dx = 0, dy = 0;
                    u8 walk;

                    if (!IsQuicksandTile(x, y))
                        continue;
                    id = MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET);
                    position.x = x + MAP_OFFSET;
                    position.y = y + MAP_OFFSET;
                    position.elevation = 3;
                    script = RandomDungeon_GetStepScript(&position);
                    if (id == 0x3A2)
                    {
                        EXPECT(script == RandomDungeon_EventScript_Sink);
                        sinks++;
                        continue;
                    }
                    switch (id)
                    {
                    case 0x39E: dy = 1;  walk = MOVEMENT_ACTION_WALK_SLOW_DOWN;  break;
                    case 0x39F: dy = -1; walk = MOVEMENT_ACTION_WALK_SLOW_UP;    break;
                    case 0x3A0: dx = -1; walk = MOVEMENT_ACTION_WALK_SLOW_LEFT;  break;
                    default:    dx = 1;  walk = MOVEMENT_ACTION_WALK_SLOW_RIGHT; break;
                    }
                    // Rubble in the way stops the pull.
                    if (MapGridGetMetatileIdAt(x + dx + MAP_OFFSET, y + dy + MAP_OFFSET) == 0x3A2)
                    {
                        EXPECT(script == RandomDungeon_EventScript_QuicksandSink);
                    }
                    else if (!IsOpen(x + dx, y + dy) || !InPuzzleBlock(x + dx, y + dy))
                    {
                        EXPECT(script == NULL);
                        continue;
                    }
                    else
                    {
                        EXPECT(script == RandomDungeon_EventScript_QuicksandPull);
                    }
                    // Facing the way they walked, the player is dragged a tile.
                    EXPECT_EQ(gRandomDungeonVentMovement[0], MOVEMENT_ACTION_LOCK_FACING_DIRECTION);
                    EXPECT_EQ(gRandomDungeonVentMovement[1], walk);
                    EXPECT_EQ(gRandomDungeonVentMovement[2], MOVEMENT_ACTION_UNLOCK_FACING_DIRECTION);
                    EXPECT_EQ(gRandomDungeonVentMovement[3], MOVEMENT_ACTION_STEP_END);
                    pulls++;
                }
            }
        }
    }
    EXPECT_GT(pulls, 0);
    EXPECT_GT(sinks, 0);
}

static bool32 HasObjectAt(s32 x, s32 y, s32 except)
{
    u32 i;

    for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
        if ((s32)i != except && gSaveBlock1Ptr->objectEventTemplates[i].x == x && gSaveBlock1Ptr->objectEventTemplates[i].y == y
         && !FlagGet(gSaveBlock1Ptr->objectEventTemplates[i].flagId))
            return TRUE;
    return FALSE;
}

TEST("Desert puzzles: a dune walked into slides until something stops it, or into a sinkhole")
{
    static const s8 dirs[][2] = {[DIR_SOUTH] = {0, 1}, [DIR_NORTH] = {0, -1}, [DIR_WEST] = {-1, 0}, [DIR_EAST] = {1, 0}};
    struct ObjectEvent dune;
    struct Coords16 savedPlayer = gObjectEvents[gPlayerAvatar.objectEventId].currentCoords;
    u32 day, i, d, slides = 0, stuck = 0;

    RandomDungeon_ClearRecords();
    for (day = 1; day < 60 && slides < 8; day++)
    {
        LoadDungeonFloor(MAP_RANDOM_DUNGEON_DESERT, day, day % 4);
        for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
        {
            const struct ObjectEventTemplate *template = &gSaveBlock1Ptr->objectEventTemplates[i];

            if (template->graphicsId != OBJ_EVENT_GFX_SAND_DUNE)
                continue;
            memset(&dune, 0, sizeof(dune));
            dune.localId = template->localId;
            dune.graphicsId = OBJ_EVENT_GFX_SAND_DUNE;
            dune.currentCoords.x = template->x + MAP_OFFSET;
            dune.currentCoords.y = template->y + MAP_OFFSET;
            for (d = DIR_SOUTH; d <= DIR_EAST; d++)
            {
                s32 px = template->x - dirs[d][0], py = template->y - dirs[d][1], x, y, k;
                u32 steps;

                // The player stands behind it.
                if (!IsOpen(px, py) || HasObjectAt(px, py, -1) || IsQuicksandTile(px, py))
                    continue;
                gObjectEvents[gPlayerAvatar.objectEventId].currentCoords.x = px + MAP_OFFSET;
                gObjectEvents[gPlayerAvatar.objectEventId].currentCoords.y = py + MAP_OFFSET;
                steps = RandomDungeon_GetDuneSlide(&dune, d);
                if (steps == 0)
                {
                    stuck++;
                    continue;
                }
                slides++;
                // Over open sand in the room, no sinkhole on the way...
                for (k = 1; k <= (s32)steps; k++)
                {
                    x = template->x + dirs[d][0] * k;
                    y = template->y + dirs[d][1] * k;
                    EXPECT(InPuzzleBlock(x, y));
                    EXPECT(IsOpen(x, y));
                    EXPECT(!HasObjectAt(x, y, i));
                    if (k < (s32)steps)
                        EXPECT_NE(MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET), 0x3A2);
                }
                // ...to a sinkhole, or until the next tile stops it.
                x = template->x + dirs[d][0] * steps;
                y = template->y + dirs[d][1] * steps;
                if (MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET) != 0x3A2)
                {
                    s16 sx, sy;
                    x += dirs[d][0];
                    y += dirs[d][1];
                    // (Never onto the ladder down.)
                    RandomDungeon_GetStairsPosition(&sx, &sy);
                    EXPECT(!InPuzzleBlock(x, y) || !IsOpen(x, y) || HasObjectAt(x, y, i) || (x == sx && y == sy));
                }
            }
        }
    }
    gObjectEvents[gPlayerAvatar.objectEventId].currentCoords = savedPlayer;
    EXPECT_GT(slides, 0);
}

void SetHiddenItemFlag(void);

TEST("Random dungeon hidden items: 1 or 2 per floor on open ground, found once a day")
{
    u32 map, day, floor, total = 0;
    static const u16 maps[] = {MAP_RANDOM_DUNGEON_FOREST, MAP_RANDOM_DUNGEON_GRANITE_CAVE, MAP_RANDOM_DUNGEON_FIERY_PATH, MAP_RANDOM_DUNGEON_DESERT, MAP_RANDOM_DUNGEON_NEW_MAUVILLE};

    RandomDungeon_ClearRecords();
    for (map = 0; map < ARRAY_COUNT(maps); map++)
    {
        for (day = 0; day < 2; day++)
        {
            for (floor = 0; floor < 2; floor++) // (Kept short: the test runner allows a minute.)
            {
                s16 xs[4], ys[4];
                u32 n, i;
                struct MapPosition position;
                const u8 *script;

                LoadDungeonFloor(maps[map], day * 13 + 4, floor);
                n = RandomDungeon_GetHiddenItems(xs, ys);
                EXPECT_LE(n, 2);
                total += n;
                for (i = 0; i < n; i++)
                {
                    EXPECT_EQ(MapGridGetCollisionAt(xs[i] + MAP_OFFSET, ys[i] + MAP_OFFSET), 0);
                    EXPECT(!RandomDungeon_IsPuzzleChunkAt(xs[i], ys[i]));
                }
                if (n == 0)
                    continue;
                // Pressing A on the first one finds it...
                position.x = xs[0] + MAP_OFFSET;
                position.y = ys[0] + MAP_OFFSET;
                position.elevation = 3;
                script = RandomDungeon_GetHiddenItemScript(&position);
                EXPECT(script == EventScript_HiddenItemScript);
                EXPECT_NE(gSpecialVar_0x8005, ITEM_NONE);
                SetHiddenItemFlag();
                EXPECT(RandomDungeon_GetHiddenItemScript(&position) == NULL);
                // ...and it's still gone when the floor is entered again.
                LoadDungeonFloor(maps[map], day * 13 + 4, floor);
                EXPECT_EQ(RandomDungeon_GetHiddenItems(xs, ys), n - 1);
                EXPECT(RandomDungeon_GetHiddenItemScript(&position) == NULL);
            }
        }
    }
    EXPECT_GT(total, 9);
}

TEST("Random dungeon reward rooms: the reward Pokémon always has at least one perfect IV")
{
    u32 i, stat;

    VarSet(VAR_TEMP_2, SPECIES_LINOONE);
    VarSet(VAR_TEMP_3, 20);
    VarSet(VAR_TEMP_4, FALSE);
    for (i = 0; i < 30; i++)
    {
        RandomDungeon_CreateRewardMon();
        EXPECT_EQ(GetMonData(&gParties[B_TRAINER_OPPONENT_A][0], MON_DATA_SPECIES), SPECIES_LINOONE);
        for (stat = 0; stat < NUM_STATS; stat++)
            if (GetMonData(&gParties[B_TRAINER_OPPONENT_A][0], MON_DATA_HP_IV + stat) == MAX_PER_STAT_IVS)
                break;
        EXPECT_LT(stat, NUM_STATS);
    }
}

// --- HM obstacles ------------------------------------------------------------

static void BlockTile(s32 x, s32 y)
{
    MapGridSetMetatileEntryAt(x + MAP_OFFSET, y + MAP_OFFSET, MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET) | MAPGRID_COLLISION_MASK);
}

static void UnblockTile(s32 x, s32 y)
{
    MapGridSetMetatileEntryAt(x + MAP_OFFSET, y + MAP_OFFSET, MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET));
}

// Whether a tile can be walked to from the player.
static bool32 CanWalkTo(s32 targetX, s32 targetY)
{
    s32 w = gBackupMapLayout.width - MAP_OFFSET_W, h = gBackupMapLayout.height - MAP_OFFSET_H;
    u8 *seen = AllocZeroed(w * h);
    u16 *queue = Alloc(w * h * sizeof(u16));
    u32 head = 0, tail = 0;
    bool32 found = FALSE;

    seen[gSaveBlock1Ptr->pos.y * w + gSaveBlock1Ptr->pos.x] = TRUE;
    queue[tail++] = gSaveBlock1Ptr->pos.y * w + gSaveBlock1Ptr->pos.x;
    while (head < tail && !found)
    {
        static const s8 dirs[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
        u32 i, pos = queue[head++];
        for (i = 0; i < 4; i++)
        {
            s32 nx = (s32)(pos % w) + dirs[i][0], ny = (s32)(pos / w) + dirs[i][1];
            if (nx == targetX && ny == targetY)
                found = TRUE;
            else if (IsOpen(nx, ny) && !seen[ny * w + nx])
            {
                seen[ny * w + nx] = TRUE;
                queue[tail++] = ny * w + nx;
            }
        }
    }
    Free(seen);
    Free(queue);
    return found;
}

static bool32 IsNookItem(const struct ObjectEventTemplate *template)
{
    return template->graphicsId == OBJ_EVENT_GFX_ITEM_BALL && (template->flagId == FLAG_TEMP_9 || template->flagId == FLAG_TEMP_A);
}

// The objects an HM obstacle is made of in each dungeon.
static bool32 IsHMGateObject(u16 map, const struct ObjectEventTemplate *template)
{
    if (map == MAP_RANDOM_DUNGEON_FOREST)
        return template->graphicsId == OBJ_EVENT_GFX_CUTTABLE_TREE && template->script == EventScript_CutTree;
    if (map == MAP_RANDOM_DUNGEON_NEW_MAUVILLE)
        return template->graphicsId == OBJ_EVENT_GFX_HEAVY_CRATE && template->script == RandomDungeon_EventScript_HeavyCrate;
    return template->graphicsId == OBJ_EVENT_GFX_BREAKABLE_ROCK && template->script == EventScript_RockSmash;
}

static bool32 IsAnyHMGateObject(const struct ObjectEventTemplate *template)
{
    return template->graphicsId == OBJ_EVENT_GFX_CUTTABLE_TREE || template->graphicsId == OBJ_EVENT_GFX_BREAKABLE_ROCK
        || template->graphicsId == OBJ_EVENT_GFX_HEAVY_CRATE;
}

TEST("Random dungeon HM obstacles: most floors have one (Cut trees in the woods, crates in New Mauville, Rock Smash rocks elsewhere), and none needs it")
{
    static const u16 maps[] = {MAP_RANDOM_DUNGEON_FOREST, MAP_RANDOM_DUNGEON_GRANITE_CAVE, MAP_RANDOM_DUNGEON_FIERY_PATH, MAP_RANDOM_DUNGEON_DESERT, MAP_RANDOM_DUNGEON_NEW_MAUVILLE};
    u32 map, day, floor, i, floors = 0, gates = 0, nooks = 0, shortcuts = 0;

    RandomDungeon_ClearRecords();
    SolveAllPuzzles();
    for (map = 0; map < ARRAY_COUNT(maps); map++)
    {
        for (day = 0; day < (map == 0 ? 3 : 2); day++) // (Kept short: the test runner allows a minute.)
        {
            for (floor = 0; floor < (map == 0 ? 3 : 2); floor++)
            {
                s16 xs[2], ys[2];
                u32 kind, numGateObjects = 0, numNookItems = 0, openTiles;
                bool32 stairsReached;

                LoadDungeonFloor(maps[map], day * 53 + 7, floor);
                kind = RandomDungeon_GetHMGate(xs, ys);
                floors++;
                if (kind == 0)
                    continue;
                gates++;
                nooks += (kind == 1);
                shortcuts += (kind == 2);
                for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
                {
                    const struct ObjectEventTemplate *template = &gSaveBlock1Ptr->objectEventTemplates[i];

                    if (IsAnyHMGateObject(template))
                    {
                        EXPECT(IsHMGateObject(maps[map], template));
                        EXPECT_EQ(template->x, xs[numGateObjects]);
                        EXPECT_EQ(template->y, ys[numGateObjects]);
                        EXPECT_EQ(MapGridGetCollisionAt(template->x + MAP_OFFSET, template->y + MAP_OFFSET), 0);
                        numGateObjects++;
                    }
                    else if (IsNookItem(template))
                    {
                        numNookItems++;
                    }
                }
                EXPECT_EQ(numGateObjects, 2);
                EXPECT_EQ(numNookItems > 0, kind == 1);

                // Without the HM: the way down can always be reached, and with
                // a shortcut, so can everything else.
                BlockTile(xs[0], ys[0]);
                BlockTile(xs[1], ys[1]);
                if (kind == 2)
                    EXPECT_EQ(CountReachable(&stairsReached, &openTiles), openTiles);
                else
                    EXPECT_LT(CountReachable(&stairsReached, &openTiles), openTiles);
                EXPECT(stairsReached);
                // A nook's balls are behind the obstacle, and so is no trainer.
                for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
                {
                    const struct ObjectEventTemplate *template = &gSaveBlock1Ptr->objectEventTemplates[i];
                    if (IsNookItem(template))
                        EXPECT(!CanWalkTo(template->x, template->y));
                    if (template->trainerType == TRAINER_TYPE_NORMAL)
                        EXPECT(CanWalkTo(template->x, template->y));
                }
                // With it, everything.
                UnblockTile(xs[0], ys[0]);
                UnblockTile(xs[1], ys[1]);
                EXPECT_EQ(CountReachable(&stairsReached, &openTiles), openTiles);
                for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
                    if (IsNookItem(&gSaveBlock1Ptr->objectEventTemplates[i]))
                        EXPECT(CanWalkTo(gSaveBlock1Ptr->objectEventTemplates[i].x, gSaveBlock1Ptr->objectEventTemplates[i].y));
            }
        }
    }
    EXPECT_GE(gates * 2, floors); // Most floors have one (small ones may have no room).
    EXPECT_GE(nooks, 3);
    EXPECT_GE(shortcuts, 3);
}

TEST("Random dungeon HM obstacles: a ball behind one stays gone for the day once taken")
{
    u32 day, i, taken = 0;

    for (day = 0; day < 20 && taken == 0; day++)
    {
        s16 xs[2], ys[2];

        RandomDungeon_ClearRecords();
        LoadDungeonFloor(MAP_RANDOM_DUNGEON_GRANITE_CAVE, day * 19 + 5, 1);
        if (RandomDungeon_GetHMGate(xs, ys) != 1)
            continue;
        for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
        {
            const struct ObjectEventTemplate *template = &gSaveBlock1Ptr->objectEventTemplates[i];
            if (IsNookItem(template) && taken == 0)
            {
                taken = template->flagId;
                gSpecialVar_LastTalked = template->localId;
                RandomDungeon_MarkItemTaken();
            }
        }
        LoadDungeonFloor(MAP_RANDOM_DUNGEON_GRANITE_CAVE, day * 19 + 5, 1);
        for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
        {
            const struct ObjectEventTemplate *template = &gSaveBlock1Ptr->objectEventTemplates[i];
            EXPECT(!(IsNookItem(template) && template->flagId == taken));
        }
        // Another floor's ball isn't affected.
        LoadDungeonFloor(MAP_RANDOM_DUNGEON_GRANITE_CAVE, day * 19 + 5, 2);
    }
    EXPECT_NE(taken, 0);
}


TEST("New Mauville HM obstacles: heavy crates for Strength, pushed only where they shut nothing off")
{
    u32 day, floor, i, heavy = 0, pushes = 0;

    RandomDungeon_ClearRecords();
    for (day = 0; day < 6; day++)
    {
        for (floor = 0; floor < 3; floor++)
        {
            s16 xs[2], ys[2], stairsX, stairsY;
            u32 kind;
            bool32 heavyHere = FALSE;

            LoadDungeonFloor(MAP_RANDOM_DUNGEON_NEW_MAUVILLE, day * 29 + 11, floor);
            kind = RandomDungeon_GetHMGate(xs, ys);
            if (kind == 0)
                continue;
            for (i = 0; i < RandomDungeon_GetObjectEventCount(); i++)
            {
                const struct ObjectEventTemplate *template = &gSaveBlock1Ptr->objectEventTemplates[i];
                heavyHere |= (template->graphicsId == OBJ_EVENT_GFX_HEAVY_CRATE);
            }
            if (!heavyHere)
                continue;
            heavy++;
            // Pushed on through the gap from either side, it goes.
            for (i = 0; i < 2; i++)
            {
                s32 dx = (xs[0] == xs[1]) ? 1 : 0, dy = (xs[0] == xs[1]) ? 0 : 1; // Along the gap.
                bool32 freeAhead = MapGridGetCollisionAt(xs[i] + dx + MAP_OFFSET, ys[i] + dy + MAP_OFFSET) == 0;
                bool32 freeBehind = MapGridGetCollisionAt(xs[i] - dx + MAP_OFFSET, ys[i] - dy + MAP_OFFSET) == 0;

                if (freeAhead && freeBehind)
                {
                    EXPECT(RandomDungeon_CanPushHeavyCrate(xs[i], ys[i], xs[i] + dx, ys[i] + dy, xs[i] - dx, ys[i] - dy));
                    pushes++;
                }
            }
            // Never onto the way down.
            RandomDungeon_GetStairsPosition(&stairsX, &stairsY);
            EXPECT(!RandomDungeon_CanPushHeavyCrate(stairsX, stairsY - 1, stairsX, stairsY, stairsX, stairsY - 2));
        }
    }
    EXPECT_GT(heavy, 0);
    EXPECT_GT(pushes, 0);
}

TEST("New Mauville puzzles: conveyor belt rooms can be solved, need riding, never loop and never shut the player in")
{
    u32 day, floor, belts = 0, rooms = 0;

    RandomDungeon_ClearRecords();
    for (day = 0; day < 5; day++)
    {
        for (floor = 0; floor < 4; floor++)
        {
            u32 moves;
            s32 x, y, w, h;

            LoadDungeonFloor(MAP_RANDOM_DUNGEON_NEW_MAUVILLE, day * 41 + 6, floor);
            EXPECT(RandomDungeon_CheckVentPuzzles(&moves));
            if (moves != 0xFF)
            {
                EXPECT_GE(moves, 3);
                rooms++;
            }
            // Every belt slides the player the way its arrow points.
            w = gBackupMapLayout.width - MAP_OFFSET_W;
            h = gBackupMapLayout.height - MAP_OFFSET_H;
            for (y = 0; y < h; y++)
            {
                for (x = 0; x < w; x++)
                {
                    static const u8 behaviors[] = {MB_SLIDE_NORTH, MB_SLIDE_SOUTH, MB_SLIDE_WEST, MB_SLIDE_EAST};
                    u16 id = MapGridGetMetatileIdAt(x + MAP_OFFSET, y + MAP_OFFSET);

                    if (id < 0x360 || id > 0x363)
                        continue;
                    EXPECT(RandomDungeon_IsPuzzleTile(x, y));
                    EXPECT_EQ(MapGridGetMetatileBehaviorAt(x + MAP_OFFSET, y + MAP_OFFSET), behaviors[id - 0x360]);
                    EXPECT_EQ(MapGridGetCollisionAt(x + MAP_OFFSET, y + MAP_OFFSET), 0);
                    belts++;
                }
            }
        }
    }
    EXPECT_GT(rooms, 0);
    EXPECT_GT(belts, 0);
}

TEST("New Mauville dungeon: no two walls meet in a step, which can't be drawn")
{
    u32 day, floor;

    RandomDungeon_ClearRecords();
    for (day = 0; day < 6; day++)
    {
        for (floor = 0; floor < 3; floor++)
        {
            LoadDungeonFloor(MAP_RANDOM_DUNGEON_NEW_MAUVILLE, day * 31 + 7, floor);
            EXPECT_EQ(RandomDungeon_CountWallSteps(), 0);
        }
    }
}
