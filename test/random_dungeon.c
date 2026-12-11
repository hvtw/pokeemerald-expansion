#include "global.h"
#include "event_data.h"
#include "fieldmap.h"
#include "malloc.h"
#include "overworld.h"
#include "random_dungeon.h"
#include "test/test.h"
#include "event_scripts.h"
#include "constants/maps.h"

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
