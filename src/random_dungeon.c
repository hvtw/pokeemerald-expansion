#include "global.h"
#include "event_data.h"
#include "event_scripts.h"
#include "field_screen_effect.h"
#include "fieldmap.h"
#include "overworld.h"
#include "random_dungeon.h"
#include "rtc.h"
#include "script.h"
#include "constants/layouts.h"
#include "constants/maps.h"
#include "constants/metatile_labels.h"

// Hack: randomly generated dungeons, like the Battle Pyramid's floors. Each
// dungeon has one floor map; whenever it's entered, its layout is rebuilt from
// a seed made of the save's Trainer ID, the dungeon, the day the run's layouts
// were rolled for (VAR_RANDOM_DUNGEON_DAY) and the floor (VAR_RANDOM_DUNGEON_FLOOR),
// so a floor looks the same after saving and reloading, and the same all day.
//
// A floor is a grid of chunks: small hand-drawn layouts (drawn in Porymap) whose
// outer ring of cells is wall except for a doorway in the middle of each side.
// The chunks are linked into a maze, doorways that lead nowhere are walled up,
// and the walls are then redrawn so their edges match (the theme's autotiler).
// The player starts in one chunk; the way to the next floor is in the chunk
// farthest away from it.

struct RandomDungeonTheme
{
    const u16 *chunkLayouts;
    u8 numChunks;
    bool32 (*isWallTile)(u16 metatileId);
    bool32 (*isFlippableTile)(u16 metatileId);
    void (*autotile)(const struct RandomDungeonTheme *theme);
    void (*placeStairs)(s32 x, s32 y); // (x, y) is the top-left tile of a wall cell.
};

struct RandomDungeon
{
    u16 floorLayout;
    u8 mapGroup;
    u8 mapNum;
    u8 minFloors;
    u8 maxFloors;
    u8 minGridWidth;
    u8 maxGridWidth;
    u8 minGridHeight;
    u8 maxGridHeight;
    const struct RandomDungeonTheme *theme;
    const u8 *stairsScript;
    // Where the dungeon is entered from; leaving puts the player back here.
    u8 entranceMapGroup;
    u8 entranceMapNum;
    s8 exitX;
    s8 exitY;
};

// The tiles of the way to the next floor, in map coordinates (without MAP_OFFSET).
// Set by GenerateRandomDungeonFloor.
static EWRAM_DATA s16 sStairsX = 0;
static EWRAM_DATA s16 sStairsY = 0;
static EWRAM_DATA u8 sGridWidth = 0;
static EWRAM_DATA u8 sGridHeight = 0;

static u32 sRngState;

// ---------------------------------------------------------------------------
// Forest theme (Petalburg Woods): 2x2 trees on the General tileset.
// ---------------------------------------------------------------------------

#define FOREST_TREE_RAW(id)  (PACK_COLLISION(1) | (id))

#define METATILE_Forest_Tree_TopLeft              0x1D4
#define METATILE_Forest_Tree_TopRight             0x1D5
#define METATILE_Forest_Tree_TopLeftEnd           0x1D6
#define METATILE_Forest_Tree_TopRightEnd          0x1D7
#define METATILE_Forest_Tree_BottomLeft           0x1DC
#define METATILE_Forest_Tree_BottomRight          0x1DD
#define METATILE_Forest_Tree_TrunkLeft            0x1E4
#define METATILE_Forest_Tree_TrunkRight           0x1E5
#define METATILE_Forest_Tree_TrunkLeftEnd         0x1E6
#define METATILE_Forest_Tree_TrunkRightEnd        0x1E7
#define METATILE_Forest_Tree_HollowLeft           METATILE_General_SecretBase_TreeLeft
#define METATILE_Forest_Tree_HollowRight          METATILE_General_SecretBase_TreeRight

static const u16 sForestChunks[] =
{
    LAYOUT_RANDOM_DUNGEON_FOREST_CHUNK01,
    LAYOUT_RANDOM_DUNGEON_FOREST_CHUNK02,
    LAYOUT_RANDOM_DUNGEON_FOREST_CHUNK03,
    LAYOUT_RANDOM_DUNGEON_FOREST_CHUNK04,
    LAYOUT_RANDOM_DUNGEON_FOREST_CHUNK05,
    LAYOUT_RANDOM_DUNGEON_FOREST_CHUNK06,
    LAYOUT_RANDOM_DUNGEON_FOREST_CHUNK07,
    LAYOUT_RANDOM_DUNGEON_FOREST_CHUNK08,
    LAYOUT_RANDOM_DUNGEON_FOREST_CHUNK09,
    LAYOUT_RANDOM_DUNGEON_FOREST_CHUNK10,
    LAYOUT_RANDOM_DUNGEON_FOREST_CHUNK11,
    LAYOUT_RANDOM_DUNGEON_FOREST_CHUNK12,
};

static bool32 Forest_IsWallTile(u16 metatileId)
{
    switch (metatileId)
    {
    case METATILE_Forest_Tree_TopLeft:
    case METATILE_Forest_Tree_TopRight:
    case METATILE_Forest_Tree_TopLeftEnd:
    case METATILE_Forest_Tree_TopRightEnd:
    case METATILE_Forest_Tree_BottomLeft:
    case METATILE_Forest_Tree_BottomRight:
    case METATILE_Forest_Tree_TrunkLeft:
    case METATILE_Forest_Tree_TrunkRight:
    case METATILE_Forest_Tree_TrunkLeftEnd:
    case METATILE_Forest_Tree_TrunkRightEnd:
    case METATILE_Forest_Tree_HollowLeft:
    case METATILE_Forest_Tree_HollowRight:
        return TRUE;
    default:
        return FALSE;
    }
}

// Chunks made only of these can be mirrored; anything else (ledges, signs...)
// has a direction, so its chunk is used as drawn.
static bool32 Forest_IsFlippableTile(u16 metatileId)
{
    switch (metatileId)
    {
    case METATILE_General_Grass:
    case METATILE_General_TallGrass:
    case METATILE_General_Grass_TreeLeft:
    case METATILE_General_Grass_TreeRight:
    case METATILE_General_TallGrass_TreeLeft:
    case METATILE_General_TallGrass_TreeRight:
        return TRUE;
    default:
        return Forest_IsWallTile(metatileId);
    }
}

static u16 *GetTile(s32 x, s32 y)
{
    return &gBackupMapLayout.map[(y + MAP_OFFSET) * gBackupMapLayout.width + x + MAP_OFFSET];
}

static s32 GetFloorWidth(void)
{
    return sGridWidth * RANDOM_DUNGEON_CHUNK_SIZE;
}

static s32 GetFloorHeight(void)
{
    return sGridHeight * RANDOM_DUNGEON_CHUNK_SIZE;
}

static bool32 IsWallCell(const struct RandomDungeonTheme *theme, s32 cellX, s32 cellY)
{
    if (cellX < 0 || cellY < 0
     || cellX * RANDOM_DUNGEON_CELL_SIZE >= GetFloorWidth()
     || cellY * RANDOM_DUNGEON_CELL_SIZE >= GetFloorHeight())
        return TRUE; // The border around the floor is wall too.
    return theme->isWallTile(*GetTile(cellX * RANDOM_DUNGEON_CELL_SIZE, cellY * RANDOM_DUNGEON_CELL_SIZE) & MAPGRID_METATILE_ID_MASK);
}

// Floor tiles take a leafy edge where a tree stands below them.
static u16 Forest_CanopyFor(u16 floorTile, bool32 right)
{
    u16 id = floorTile & MAPGRID_METATILE_ID_MASK;
    bool32 tallGrass = (id == METATILE_General_TallGrass
                     || id == METATILE_General_TallGrass_TreeLeft
                     || id == METATILE_General_TallGrass_TreeRight);

    if (tallGrass)
        id = right ? METATILE_General_TallGrass_TreeRight : METATILE_General_TallGrass_TreeLeft;
    else
        id = right ? METATILE_General_Grass_TreeRight : METATILE_General_Grass_TreeLeft;
    return (floorTile & ~MAPGRID_METATILE_ID_MASK) | id;
}

// Floor tiles that had a leafy edge but no longer have a tree below.
static u16 Forest_RemoveCanopy(u16 floorTile)
{
    u16 id = floorTile & MAPGRID_METATILE_ID_MASK;

    if (id == METATILE_General_Grass_TreeLeft || id == METATILE_General_Grass_TreeRight)
        id = METATILE_General_Grass;
    else if (id == METATILE_General_TallGrass_TreeLeft || id == METATILE_General_TallGrass_TreeRight)
        id = METATILE_General_TallGrass;
    return (floorTile & ~MAPGRID_METATILE_ID_MASK) | id;
}

static void Forest_Autotile(const struct RandomDungeonTheme *theme)
{
    s32 cellX, cellY;
    s32 cellsW = GetFloorWidth() / RANDOM_DUNGEON_CELL_SIZE;
    s32 cellsH = GetFloorHeight() / RANDOM_DUNGEON_CELL_SIZE;

    // Classify every cell before rewriting any of them.
    u8 walls[RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_CHUNK_CELLS][RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_CHUNK_CELLS];
    for (cellY = 0; cellY < cellsH; cellY++)
        for (cellX = 0; cellX < cellsW; cellX++)
            walls[cellY][cellX] = IsWallCell(theme, cellX, cellY);

#define WALL(cx, cy) (((cx) < 0 || (cy) < 0 || (cx) >= cellsW || (cy) >= cellsH) ? TRUE : walls[cy][cx])

    for (cellY = 0; cellY < cellsH; cellY++)
    {
        for (cellX = 0; cellX < cellsW; cellX++)
        {
            s32 x = cellX * RANDOM_DUNGEON_CELL_SIZE, y = cellY * RANDOM_DUNGEON_CELL_SIZE;

            if (walls[cellY][cellX])
            {
                bool32 up = WALL(cellX, cellY - 1), down = WALL(cellX, cellY + 1);
                bool32 left = WALL(cellX - 1, cellY), right = WALL(cellX + 1, cellY);

                *GetTile(x, y) = FOREST_TREE_RAW((up || left) ? METATILE_Forest_Tree_TopLeft : METATILE_Forest_Tree_TopLeftEnd);
                *GetTile(x + 1, y) = FOREST_TREE_RAW((up || right) ? METATILE_Forest_Tree_TopRight : METATILE_Forest_Tree_TopRightEnd);
                if (down)
                {
                    *GetTile(x, y + 1) = FOREST_TREE_RAW(METATILE_Forest_Tree_BottomLeft);
                    *GetTile(x + 1, y + 1) = FOREST_TREE_RAW(METATILE_Forest_Tree_BottomRight);
                }
                else
                {
                    *GetTile(x, y + 1) = FOREST_TREE_RAW(left ? METATILE_Forest_Tree_TrunkLeft : METATILE_Forest_Tree_TrunkLeftEnd);
                    *GetTile(x + 1, y + 1) = FOREST_TREE_RAW(right ? METATILE_Forest_Tree_TrunkRight : METATILE_Forest_Tree_TrunkRightEnd);
                }
            }
            else
            {
                s32 dx, dy;

                for (dy = 0; dy < RANDOM_DUNGEON_CELL_SIZE; dy++)
                    for (dx = 0; dx < RANDOM_DUNGEON_CELL_SIZE; dx++)
                        *GetTile(x + dx, y + dy) = Forest_RemoveCanopy(*GetTile(x + dx, y + dy));
                if (WALL(cellX, cellY + 1))
                {
                    *GetTile(x, y + 1) = Forest_CanopyFor(*GetTile(x, y + 1), FALSE);
                    *GetTile(x + 1, y + 1) = Forest_CanopyFor(*GetTile(x + 1, y + 1), TRUE);
                }
            }
        }
    }
#undef WALL
}

// The way down is a hollow at the foot of a tree.
static void Forest_PlaceStairs(s32 x, s32 y)
{
    *GetTile(x, y + 1) = FOREST_TREE_RAW(METATILE_Forest_Tree_HollowLeft);
    *GetTile(x + 1, y + 1) = FOREST_TREE_RAW(METATILE_Forest_Tree_HollowRight);
    sStairsX = x;
    sStairsY = y + 1;
}

static const struct RandomDungeonTheme sForestTheme =
{
    .chunkLayouts = sForestChunks,
    .numChunks = ARRAY_COUNT(sForestChunks),
    .isWallTile = Forest_IsWallTile,
    .isFlippableTile = Forest_IsFlippableTile,
    .autotile = Forest_Autotile,
    .placeStairs = Forest_PlaceStairs,
};

// ---------------------------------------------------------------------------
// Dungeons
// ---------------------------------------------------------------------------

static const struct RandomDungeon sRandomDungeons[RANDOM_DUNGEON_COUNT] =
{
    [RANDOM_DUNGEON_PETALBURG_WOODS] =
    {
        .floorLayout = LAYOUT_RANDOM_DUNGEON_FOREST,
        .mapGroup = MAP_GROUP(MAP_RANDOM_DUNGEON_FOREST),
        .mapNum = MAP_NUM(MAP_RANDOM_DUNGEON_FOREST),
        .minFloors = 3,
        .maxFloors = 5,
        .minGridWidth = 3,
        .maxGridWidth = 4,
        .minGridHeight = 2,
        .maxGridHeight = 3,
        .theme = &sForestTheme,
        .stairsScript = RandomDungeon_Forest_EventScript_Hollow,
        // The cave in the rock in the north-east corner of the woods.
        .entranceMapGroup = MAP_GROUP(MAP_PETALBURG_WOODS),
        .entranceMapNum = MAP_NUM(MAP_PETALBURG_WOODS),
        .exitX = 43,
        .exitY = 13,
    },
};

// ---------------------------------------------------------------------------
// Seeded randomness: the same inputs always give the same floor.
// ---------------------------------------------------------------------------

static u32 HashU32(u32 x)
{
    x ^= x >> 16;
    x *= 0x7FEB352D;
    x ^= x >> 15;
    x *= 0x846CA68B;
    x ^= x >> 16;
    return x;
}

static u32 GetDungeonSeed(enum RandomDungeonId dungeon, u32 day, u32 floor)
{
    u32 seed = HashU32(READ_OTID_FROM_SAVE);
    seed = HashU32(seed ^ (dungeon + 1));
    seed = HashU32(seed ^ day);
    return HashU32(seed ^ (floor * 0x9E3779B9));
}

static u32 DungeonRandom(void)
{
    sRngState = sRngState * 1103515245 + 24691;
    return sRngState >> 16;
}

// A random number from min to max, inclusive.
static u32 DungeonRandomRange(u32 min, u32 max)
{
    if (max <= min)
        return min;
    return min + DungeonRandom() % (max - min + 1);
}

// ---------------------------------------------------------------------------
// Floor generation
// ---------------------------------------------------------------------------

enum
{
    SIDE_UP,
    SIDE_DOWN,
    SIDE_LEFT,
    SIDE_RIGHT,
    SIDE_COUNT,
};

static const s8 sSideOffsets[SIDE_COUNT][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};

struct FloorPlan
{
    u8 links[RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_MAX_GRID]; // Bit per side.
    u8 start;
    u8 exit;
};

static u32 GetOppositeSide(u32 side)
{
    return side ^ 1;
}

static bool32 GetNeighborChunk(u32 chunk, u32 side, u32 *neighbor)
{
    s32 x = chunk % sGridWidth + sSideOffsets[side][0];
    s32 y = chunk / sGridWidth + sSideOffsets[side][1];

    if (x < 0 || y < 0 || x >= sGridWidth || y >= sGridHeight)
        return FALSE;
    *neighbor = y * sGridWidth + x;
    return TRUE;
}

static void LinkChunks(struct FloorPlan *plan, u32 chunk, u32 side, u32 neighbor)
{
    plan->links[chunk] |= 1 << side;
    plan->links[neighbor] |= 1 << GetOppositeSide(side);
}

// A random maze over the chunks (every chunk reachable), plus a few extra links
// so there's sometimes more than one way around.
static void PlanFloor(struct FloorPlan *plan)
{
    u32 numChunks = sGridWidth * sGridHeight;
    u8 stack[RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_MAX_GRID];
    u8 dist[RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_MAX_GRID];
    u8 queue[RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_MAX_GRID];
    bool8 visited[RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_MAX_GRID] = {0};
    u32 depth = 0, head = 0, tail = 0;
    u32 i, side, neighbor;

    memset(plan, 0, sizeof(*plan));
    plan->start = DungeonRandom() % numChunks;
    stack[depth++] = plan->start;
    visited[plan->start] = TRUE;
    while (depth > 0)
    {
        u32 chunk = stack[depth - 1];
        u8 options[SIDE_COUNT];
        u32 numOptions = 0;

        for (side = 0; side < SIDE_COUNT; side++)
        {
            if (GetNeighborChunk(chunk, side, &neighbor) && !visited[neighbor])
                options[numOptions++] = side;
        }
        if (numOptions == 0)
        {
            depth--;
            continue;
        }
        side = options[DungeonRandom() % numOptions];
        GetNeighborChunk(chunk, side, &neighbor);
        LinkChunks(plan, chunk, side, neighbor);
        visited[neighbor] = TRUE;
        stack[depth++] = neighbor;
    }

    for (i = 0; i < numChunks; i++)
    {
        for (side = SIDE_DOWN; side < SIDE_COUNT; side += 2) // Down and right, so each pair is tried once.
        {
            if (GetNeighborChunk(i, side, &neighbor) && DungeonRandom() % 5 == 0)
                LinkChunks(plan, i, side, neighbor);
        }
    }

    // The way on is in the chunk farthest from the start.
    memset(dist, 0xFF, sizeof(dist));
    dist[plan->start] = 0;
    queue[tail++] = plan->start;
    plan->exit = plan->start;
    while (head < tail)
    {
        u32 chunk = queue[head++];
        if (dist[chunk] > dist[plan->exit])
            plan->exit = chunk;
        for (side = 0; side < SIDE_COUNT; side++)
        {
            if ((plan->links[chunk] & (1 << side)) && GetNeighborChunk(chunk, side, &neighbor) && dist[neighbor] == 0xFF)
            {
                dist[neighbor] = dist[chunk] + 1;
                queue[tail++] = neighbor;
            }
        }
    }
}

static bool32 CanFlipChunk(const struct RandomDungeonTheme *theme, const struct MapLayout *layout)
{
    s32 i;

    for (i = 0; i < layout->width * layout->height; i++)
    {
        if (!theme->isFlippableTile(layout->map[i] & MAPGRID_METATILE_ID_MASK))
            return FALSE;
    }
    return TRUE;
}

static void CopyChunk(const struct RandomDungeonTheme *theme, u32 chunk)
{
    const struct MapLayout *layout = GetMapLayout(theme->chunkLayouts[DungeonRandom() % theme->numChunks]);
    s32 originX = (chunk % sGridWidth) * RANDOM_DUNGEON_CHUNK_SIZE;
    s32 originY = (chunk / sGridWidth) * RANDOM_DUNGEON_CHUNK_SIZE;
    bool32 flipX = FALSE, flipY = FALSE;
    s32 x, y;

    if (CanFlipChunk(theme, layout))
    {
        flipX = DungeonRandom() & 1;
        flipY = DungeonRandom() & 1;
    }
    for (y = 0; y < RANDOM_DUNGEON_CHUNK_SIZE; y++)
    {
        for (x = 0; x < RANDOM_DUNGEON_CHUNK_SIZE; x++)
        {
            s32 srcX = flipX ? RANDOM_DUNGEON_CHUNK_SIZE - 1 - x : x;
            s32 srcY = flipY ? RANDOM_DUNGEON_CHUNK_SIZE - 1 - y : y;
            *GetTile(originX + x, originY + y) = layout->map[srcY * layout->width + srcX];
        }
    }
}

// Fill a cell with a wall tile; the autotiler fixes up how it looks.
static void SetWallCell(s32 cellX, s32 cellY, u16 wallTile)
{
    s32 x = cellX * RANDOM_DUNGEON_CELL_SIZE, y = cellY * RANDOM_DUNGEON_CELL_SIZE;

    *GetTile(x, y) = wallTile;
    *GetTile(x + 1, y) = wallTile;
    *GetTile(x, y + 1) = wallTile;
    *GetTile(x + 1, y + 1) = wallTile;
}

static void CloseUnusedDoors(const struct FloorPlan *plan, u16 wallTile)
{
    u32 chunk, side, i;

    for (chunk = 0; chunk < (u32)(sGridWidth * sGridHeight); chunk++)
    {
        s32 baseX = (chunk % sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;
        s32 baseY = (chunk / sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;

        for (side = 0; side < SIDE_COUNT; side++)
        {
            if (plan->links[chunk] & (1 << side))
                continue;
            for (i = 0; i < RANDOM_DUNGEON_DOOR_CELLS; i++)
            {
                s32 along = RANDOM_DUNGEON_DOOR_CELL_START + i;
                switch (side)
                {
                case SIDE_UP:
                    SetWallCell(baseX + along, baseY, wallTile);
                    break;
                case SIDE_DOWN:
                    SetWallCell(baseX + along, baseY + RANDOM_DUNGEON_CHUNK_CELLS - 1, wallTile);
                    break;
                case SIDE_LEFT:
                    SetWallCell(baseX, baseY + along, wallTile);
                    break;
                case SIDE_RIGHT:
                    SetWallCell(baseX + RANDOM_DUNGEON_CHUNK_CELLS - 1, baseY + along, wallTile);
                    break;
                }
            }
        }
    }
}

// A wall cell with open ground below it, inside the exit chunk.
static void PlaceStairs(const struct RandomDungeonTheme *theme, u32 chunk)
{
    s32 baseX = (chunk % sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;
    s32 baseY = (chunk / sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;
    u8 candidates[RANDOM_DUNGEON_CHUNK_CELLS * RANDOM_DUNGEON_CHUNK_CELLS];
    u32 numCandidates = 0;
    s32 cx, cy;

    for (cy = 0; cy < RANDOM_DUNGEON_CHUNK_CELLS - 1; cy++)
    {
        for (cx = 1; cx < RANDOM_DUNGEON_CHUNK_CELLS - 1; cx++)
        {
            if (IsWallCell(theme, baseX + cx, baseY + cy) && !IsWallCell(theme, baseX + cx, baseY + cy + 1))
                candidates[numCandidates++] = cy * RANDOM_DUNGEON_CHUNK_CELLS + cx;
        }
    }
    if (numCandidates == 0) // Every chunk has wall above open ground, but just in case.
        candidates[numCandidates++] = RANDOM_DUNGEON_DOOR_CELL_START;

    cx = candidates[DungeonRandom() % numCandidates];
    cy = cx / RANDOM_DUNGEON_CHUNK_CELLS;
    cx %= RANDOM_DUNGEON_CHUNK_CELLS;
    theme->placeStairs((baseX + cx) * RANDOM_DUNGEON_CELL_SIZE, (baseY + cy) * RANDOM_DUNGEON_CELL_SIZE);
}

// The open tile nearest the middle of the start chunk.
static void PlacePlayer(u32 chunk)
{
    s32 originX = (chunk % sGridWidth) * RANDOM_DUNGEON_CHUNK_SIZE;
    s32 originY = (chunk / sGridWidth) * RANDOM_DUNGEON_CHUNK_SIZE;
    s32 centre = RANDOM_DUNGEON_CHUNK_SIZE / 2;
    s32 radius, x, y;

    for (radius = 0; radius < centre; radius++)
    {
        for (y = centre - radius; y <= centre + radius; y++)
        {
            for (x = centre - radius; x <= centre + radius; x++)
            {
                u16 tile = *GetTile(originX + x, originY + y);
                if (UNPACK_COLLISION(tile) == 0)
                {
                    gSaveBlock1Ptr->pos.x = originX + x;
                    gSaveBlock1Ptr->pos.y = originY + y;
                    return;
                }
            }
        }
    }
    gSaveBlock1Ptr->pos.x = originX + centre;
    gSaveBlock1Ptr->pos.y = originY + centre;
}

enum RandomDungeonId GetCurrentRandomDungeon(void)
{
    u32 i;

    for (i = 0; i < RANDOM_DUNGEON_COUNT; i++)
    {
        if (gMapHeader.mapLayoutId == sRandomDungeons[i].floorLayout)
            return i;
    }
    return RANDOM_DUNGEON_NONE;
}

bool32 InRandomDungeon(void)
{
    return GetCurrentRandomDungeon() != RANDOM_DUNGEON_NONE;
}

u32 RandomDungeon_GetFloorCount(enum RandomDungeonId dungeon, u32 day)
{
    const struct RandomDungeon *data = &sRandomDungeons[dungeon];

    sRngState = GetDungeonSeed(dungeon, day, 0xFFFF);
    return DungeonRandomRange(data->minFloors, data->maxFloors);
}

void GenerateRandomDungeonFloor(u16 *backupMapData, bool32 fromSave)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();
    const struct RandomDungeon *data = &sRandomDungeons[dungeon];
    const struct RandomDungeonTheme *theme = data->theme;
    struct FloorPlan plan;
    u32 chunk;
    u16 wallTile = *GetMapLayout(theme->chunkLayouts[0])->map; // Every chunk's corner is wall.

    sRngState = GetDungeonSeed(dungeon, VarGet(VAR_RANDOM_DUNGEON_DAY), VarGet(VAR_RANDOM_DUNGEON_FLOOR));
    sGridWidth = DungeonRandomRange(data->minGridWidth, data->maxGridWidth);
    sGridHeight = DungeonRandomRange(data->minGridHeight, data->maxGridHeight);

    gBackupMapLayout.map = backupMapData;
    gBackupMapLayout.width = GetFloorWidth() + MAP_OFFSET_W;
    gBackupMapLayout.height = GetFloorHeight() + MAP_OFFSET_H;

    PlanFloor(&plan);
    for (chunk = 0; chunk < (u32)(sGridWidth * sGridHeight); chunk++)
        CopyChunk(theme, chunk);
    CloseUnusedDoors(&plan, wallTile);
    theme->autotile(theme);
    PlaceStairs(theme, plan.exit);
    if (!fromSave)
        PlacePlayer(plan.start);
    RunOnLoadMapScript();
}

const u8 *RandomDungeon_GetInteractionScript(struct MapPosition *position)
{
    s32 x = position->x - MAP_OFFSET, y = position->y - MAP_OFFSET;
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();

    if (dungeon == RANDOM_DUNGEON_NONE)
        return NULL;
    if (y == sStairsY && (x == sStairsX || x == sStairsX + 1))
        return sRandomDungeons[dungeon].stairsScript;
    return NULL;
}

void RandomDungeon_GetStairsPosition(s16 *x, s16 *y)
{
    *x = sStairsX;
    *y = sStairsY;
}

void RandomDungeon_IsLastFloor(void)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();

    gSpecialVar_Result = (dungeon != RANDOM_DUNGEON_NONE
        && VarGet(VAR_RANDOM_DUNGEON_FLOOR) + 1 >= RandomDungeon_GetFloorCount(dungeon, VarGet(VAR_RANDOM_DUNGEON_DAY)));
}

// Go down a floor, or out of the dungeon from the last one.
void RandomDungeon_AdvanceFloor(void)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();
    const struct RandomDungeon *data;
    u32 floor;

    if (dungeon == RANDOM_DUNGEON_NONE)
        return;
    data = &sRandomDungeons[dungeon];
    floor = VarGet(VAR_RANDOM_DUNGEON_FLOOR) + 1;
    if (floor >= RandomDungeon_GetFloorCount(dungeon, VarGet(VAR_RANDOM_DUNGEON_DAY)))
    {
        VarSet(VAR_RANDOM_DUNGEON_FLOOR, 0);
        SetWarpDestination(data->entranceMapGroup, data->entranceMapNum, WARP_ID_NONE, data->exitX, data->exitY);
    }
    else
    {
        VarSet(VAR_RANDOM_DUNGEON_FLOOR, floor);
        // The floor generator moves the player to the start of the new floor.
        SetWarpDestination(data->mapGroup, data->mapNum, WARP_ID_NONE, 0, 0);
    }
    DoWarp();
    ResetInitialPlayerAvatarState();
}

// Enter the dungeon whose entrance is on the current map. Every run starts on
// the first floor; the layouts are those of the day the run starts, so a run
// that goes past midnight keeps its floors.
void RandomDungeon_Enter(void)
{
    u32 i;

    for (i = 0; i < RANDOM_DUNGEON_COUNT; i++)
    {
        const struct RandomDungeon *data = &sRandomDungeons[i];

        if (gSaveBlock1Ptr->location.mapGroup == data->entranceMapGroup
         && gSaveBlock1Ptr->location.mapNum == data->entranceMapNum)
        {
            VarSet(VAR_RANDOM_DUNGEON_DAY, RtcGetLocalDayCount());
            VarSet(VAR_RANDOM_DUNGEON_FLOOR, 0);
            // The floor generator moves the player to the start of the floor.
            SetWarpDestination(data->mapGroup, data->mapNum, WARP_ID_NONE, 0, 0);
            DoWarp();
            ResetInitialPlayerAvatarState();
            return;
        }
    }
}
