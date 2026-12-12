#include "global.h"
#include "data.h"
#include "constants/moves.h"
#include "constants/battle_ai.h"
#include "constants/abilities.h"
#include "trainer_pools.h"
#include "battle.h"
#include "event_data.h"
#include "event_scripts.h"
#include "field_camera.h"
#include "field_player_avatar.h"
#include "field_screen_effect.h"
#include "fieldmap.h"
#include "malloc.h"
#include "pokemon.h"
#include "random.h"
#include "overworld.h"
#include "random_dungeon.h"
#include "script_pokemon_util.h"
#include "rtc.h"
#include "script.h"
#include "sound.h"
#include "constants/event_object_movement.h"
#include "constants/event_objects.h"
#include "constants/flags.h"
#include "constants/items.h"
#include "constants/opponents.h"
#include "constants/layouts.h"
#include "constants/maps.h"
#include "constants/metatile_labels.h"
#include "constants/songs.h"
#include "constants/species.h"
#include "constants/trainer_types.h"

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
// The way in (a cave in a lump of rock, placed on open ground) is in one chunk;
// the way to the next floor is in the chunk farthest away from it. The way in
// leads back up a floor, or out of the dungeon from the first floor.

struct RandomDungeonTheme
{
    const u16 *chunkLayouts;
    u8 numChunks;
    bool32 (*isWallTile)(u16 metatileId);
    bool32 (*isFlippableTile)(u16 metatileId);
    void (*autotile)(const struct RandomDungeonTheme *theme);
    // (x, y) is the top-left tile of a wall cell, or of a floor cell if stairsOnFloor.
    void (*placeStairs)(s32 x, s32 y);
    // The way down is a tile on open ground that's stepped onto (a ladder), not
    // a doorway at the foot of a wall that's walked into (a hollow in a tree).
    bool8 stairsOnFloor;
    // The way in: a block of tiles placed on open ground, entered by walking
    // into its mouth (on its bottom row) from below.
    const u16 *entranceTiles;
    u8 entranceWidth;
    u8 entranceHeight;
    u8 entranceMouthX;
    // Puzzle rooms are generated rather than drawn, on this open ground.
    u16 floorTile;
    u8 puzzleType;
};

// A species also never appears below the level it evolves at (GetSpeciesMinLevel).
struct RandomDungeonWildMon
{
    u16 species;
    u8 weight;
    u8 minFloor; // 0 = from the first floor.
};

// The reward room's prize. Rarer tiers get likelier the more floors the run had.
struct RandomDungeonRewardItem
{
    u16 item;
    u8 quantity;
    u8 tier;
    u8 weight; // Within its tier.
};

struct RandomDungeonRewardMon
{
    u16 species;
    u8 tier;
};

// Item odds change with depth, so going deeper is worth it.
enum
{
    ITEM_TIER_FIRST_FLOOR,
    ITEM_TIER_MIDDLE_FLOORS,
    ITEM_TIER_LAST_FLOOR,
    ITEM_TIER_COUNT,
};

struct RandomDungeonItem
{
    u16 item;
    u8 weights[ITEM_TIER_COUNT];
};

struct RandomDungeonTrainer
{
    u8 poolId; // In src/data/random_dungeon_trainers.party.
    u16 graphicsId;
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
    const u8 *entranceScript;
    const u8 *trainerScript; // Starts with the trainerbattle the dungeon's trainers use.
    bool8 allowDig; // Escape Rope always works; Dig only where it makes sense.
    // Wild Pokémon in tall grass. Levels follow the party's strongest Pokémon
    // (a little below it on the first floor, rising a level per floor), kept
    // within minLevel..maxLevel.
    const struct RandomDungeonWildMon *wildMons;
    u8 numWildMons;
    u8 encounterRate;
    u8 minLevel;
    u8 maxLevel;
    // Item balls lying around each floor.
    const struct RandomDungeonItem *items;
    u8 numItems;
    u8 minItemsPerFloor;
    u8 maxItemsPerFloor;
    // Trainers standing around each floor, no two the same on a floor. Their
    // strongest Pokémon is a level above the wild ones.
    const struct RandomDungeonTrainer *trainers;
    u8 numTrainers;
    u8 minTrainersPerFloor;
    u8 maxTrainersPerFloor;
    // The fixed room the last floor leads to, where the player arrives, and its prize.
    u8 rewardMapGroup;
    u8 rewardMapNum;
    s8 rewardX;
    s8 rewardY;
    const struct RandomDungeonRewardItem *rewardItems;
    u8 numRewardItems;
    const struct RandomDungeonRewardMon *rewardMons;
    u8 numRewardMons;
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
static EWRAM_DATA s16 sEntranceX = 0; // The mouth of the way in.
static EWRAM_DATA s16 sEntranceY = 0;
static EWRAM_DATA bool8 sArriveAtExit = FALSE; // Coming back up from the floor below.
static EWRAM_DATA u8 sNumObjects = 0;
static EWRAM_DATA u8 sNumItemObjects = 0; // Items come first, then trainers.
static EWRAM_DATA u8 sObjectTrainers[RANDOM_DUNGEON_MAX_TRAINERS_PER_FLOOR]; // Pool IDs.
static EWRAM_DATA u8 sObjectTrainerSlots[RANDOM_DUNGEON_MAX_TRAINERS_PER_FLOOR];
// The trainer being fought, with levels scaled to the player's party.
static EWRAM_DATA struct Trainer sBattleTrainer = {0};
static EWRAM_DATA struct TrainerMon sBattleTrainerParty[PARTY_SIZE] = {0};
static EWRAM_DATA u8 sBattleTrainerSlot = 0;
// Item balls, then side puzzles' prizes. Slots from 32 up are prizes.
#define MAX_ITEM_OBJECTS (RANDOM_DUNGEON_MAX_ITEMS_PER_FLOOR + RANDOM_DUNGEON_MAX_PRIZES_PER_FLOOR)
#define PRIZE_SLOT_START 32
static EWRAM_DATA u16 sObjectItems[MAX_ITEM_OBJECTS]; // By local ID - 1.
static EWRAM_DATA u8 sObjectItemSlots[MAX_ITEM_OBJECTS];
static EWRAM_DATA u8 sObjectItemQuantities[MAX_ITEM_OBJECTS];
// Every spot given to an object this floor, including items already taken, so
// the other objects keep their places once one is gone.
#define MAX_OBJECT_SPOTS 16
static EWRAM_DATA s16 sSpotX[MAX_OBJECT_SPOTS] = {0};
static EWRAM_DATA s16 sSpotY[MAX_OBJECT_SPOTS] = {0};
static EWRAM_DATA u8 sNumSpots = 0;
static EWRAM_DATA u8 sGridWidth = 0;
static EWRAM_DATA u8 sGridHeight = 0;

static u32 sRngState;

STATIC_ASSERT(RANDOM_DUNGEON_COUNT <= RANDOM_DUNGEON_SAVE_SLOTS, RandomDungeonSaveSlots);

// What the dungeon remembers for the day: items taken, trainers beaten, reward claimed.
// Outside any dungeon this is a scratch record nothing reads.
static struct RandomDungeonRecord *GetDungeonRecord(enum RandomDungeonId dungeon)
{
    static EWRAM_DATA struct RandomDungeonRecord sNoRecord = {0};

    if (dungeon >= RANDOM_DUNGEON_COUNT)
        return &sNoRecord;
    return &gSaveBlock3Ptr->randomDungeons[dungeon];
}

void RandomDungeon_ClearRecords(void)
{
    memset(gSaveBlock3Ptr->randomDungeons, 0, sizeof(gSaveBlock3Ptr->randomDungeons));
}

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

// The way in is a cave in a lump of rock, like the one outside the woods.
static const u16 sForestEntranceTiles[] =
{
    PACK_COLLISION(1) | 0x068, PACK_COLLISION(1) | 0x069, PACK_COLLISION(1) | 0x06A,
    PACK_COLLISION(1) | 0x070, PACK_COLLISION(1) | 0x064, PACK_COLLISION(1) | 0x072,
    PACK_COLLISION(1) | 0x078, METATILE_General_CaveEntrance_Bottom, PACK_COLLISION(1) | 0x07A,
};

static const struct RandomDungeonTheme sForestTheme =
{
    .chunkLayouts = sForestChunks,
    .numChunks = ARRAY_COUNT(sForestChunks),
    .isWallTile = Forest_IsWallTile,
    .isFlippableTile = Forest_IsFlippableTile,
    .autotile = Forest_Autotile,
    .placeStairs = Forest_PlaceStairs,
    .entranceTiles = sForestEntranceTiles,
    .entranceWidth = 3,
    .entranceHeight = 3,
    .entranceMouthX = 1,
    .floorTile = 0x3000 | METATILE_General_Grass, // Elevation 3.
    .puzzleType = PUZZLE_TYPE_GATES,
};

// ---------------------------------------------------------------------------
// Cave theme (Granite Cave): raised rock on the Cave tileset. The way in is a
// ladder up and the way down a ladder into a hole, both stepped onto.
// ---------------------------------------------------------------------------

#define CAVE_WALL_RAW(id)  (PACK_COLLISION(1) | (id))
#define CAVE_FLOOR_RAW     0x3201 // Elevation 3.

#define METATILE_Cave_Rock_TopLeft          0x208
#define METATILE_Cave_Rock_Top              0x209
#define METATILE_Cave_Rock_TopRight         0x20A
#define METATILE_Cave_Rock_Left             0x210 // Open ground to the west.
#define METATILE_Cave_Rock                  0x211
#define METATILE_Cave_Rock_Right            0x212 // Open ground to the east.
#define METATILE_Cave_Rock_BottomLeft       0x218
#define METATILE_Cave_Rock_Face             0x219 // Open ground to the south.
#define METATILE_Cave_Rock_BottomRight      0x21A
#define METATILE_Cave_Rock_InnerSouthEast   0x21B
#define METATILE_Cave_Rock_InnerSouthWest   0x21C
#define METATILE_Cave_Rock_InnerNorthEast   0x223
#define METATILE_Cave_Rock_InnerNorthWest   0x224
#define METATILE_Cave_Floor                 0x201

static const u16 sCaveChunks[] =
{
    LAYOUT_RANDOM_DUNGEON_CAVE_CHUNK01,
    LAYOUT_RANDOM_DUNGEON_CAVE_CHUNK02,
    LAYOUT_RANDOM_DUNGEON_CAVE_CHUNK03,
    LAYOUT_RANDOM_DUNGEON_CAVE_CHUNK04,
    LAYOUT_RANDOM_DUNGEON_CAVE_CHUNK05,
    LAYOUT_RANDOM_DUNGEON_CAVE_CHUNK06,
    LAYOUT_RANDOM_DUNGEON_CAVE_CHUNK07,
    LAYOUT_RANDOM_DUNGEON_CAVE_CHUNK08,
    LAYOUT_RANDOM_DUNGEON_CAVE_CHUNK09,
    LAYOUT_RANDOM_DUNGEON_CAVE_CHUNK10,
    LAYOUT_RANDOM_DUNGEON_CAVE_CHUNK11,
    LAYOUT_RANDOM_DUNGEON_CAVE_CHUNK12,
};

static bool32 Cave_IsWallTile(u16 metatileId)
{
    switch (metatileId)
    {
    case METATILE_Cave_Rock_TopLeft:
    case METATILE_Cave_Rock_Top:
    case METATILE_Cave_Rock_TopRight:
    case METATILE_Cave_Rock_Left:
    case METATILE_Cave_Rock:
    case METATILE_Cave_Rock_Right:
    case METATILE_Cave_Rock_BottomLeft:
    case METATILE_Cave_Rock_Face:
    case METATILE_Cave_Rock_BottomRight:
    case METATILE_Cave_Rock_InnerSouthEast:
    case METATILE_Cave_Rock_InnerSouthWest:
    case METATILE_Cave_Rock_InnerNorthEast:
    case METATILE_Cave_Rock_InnerNorthWest:
        return TRUE;
    default:
        return FALSE;
    }
}

static bool32 Cave_IsFlippableTile(u16 metatileId)
{
    return metatileId == METATILE_Cave_Floor || Cave_IsWallTile(metatileId);
}

// The rock piece for a wall tile, from which of its neighbours are rock (the same
// rules the Granite Cave maps follow; the cliff face is on the south side).
static u16 Cave_RockFor(bool32 n, bool32 ne, bool32 e, bool32 se, bool32 s, bool32 sw, bool32 w, bool32 nw)
{
    if (!n && !w) return METATILE_Cave_Rock_TopLeft;
    if (!n && !e) return METATILE_Cave_Rock_TopRight;
    if (!s && !w) return METATILE_Cave_Rock_BottomLeft;
    if (!s && !e) return METATILE_Cave_Rock_BottomRight;
    if (!n)       return METATILE_Cave_Rock_Top;
    if (!s)       return METATILE_Cave_Rock_Face;
    if (!w)       return METATILE_Cave_Rock_Left;
    if (!e)       return METATILE_Cave_Rock_Right;
    if (!se)      return METATILE_Cave_Rock_InnerSouthEast;
    if (!sw)      return METATILE_Cave_Rock_InnerSouthWest;
    if (!ne)      return METATILE_Cave_Rock_InnerNorthEast;
    if (!nw)      return METATILE_Cave_Rock_InnerNorthWest;
    return METATILE_Cave_Rock;
}

static void Cave_Autotile(const struct RandomDungeonTheme *theme)
{
    s32 x, y;
    s32 cellsW = GetFloorWidth() / RANDOM_DUNGEON_CELL_SIZE;
    s32 cellsH = GetFloorHeight() / RANDOM_DUNGEON_CELL_SIZE;
    u8 walls[RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_CHUNK_CELLS][RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_CHUNK_CELLS];

    for (y = 0; y < cellsH; y++)
        for (x = 0; x < cellsW; x++)
            walls[y][x] = IsWallCell(theme, x, y);

    // Rock is decided per cell, but drawn per tile.
#define ROCK(tx, ty) (((tx) < 0 || (ty) < 0 || (tx) >= GetFloorWidth() || (ty) >= GetFloorHeight()) \
                      ? TRUE : walls[(ty) / RANDOM_DUNGEON_CELL_SIZE][(tx) / RANDOM_DUNGEON_CELL_SIZE])

    for (y = 0; y < GetFloorHeight(); y++)
    {
        for (x = 0; x < GetFloorWidth(); x++)
        {
            if (ROCK(x, y))
                *GetTile(x, y) = CAVE_WALL_RAW(Cave_RockFor(ROCK(x, y - 1), ROCK(x + 1, y - 1), ROCK(x + 1, y), ROCK(x + 1, y + 1),
                                                            ROCK(x, y + 1), ROCK(x - 1, y + 1), ROCK(x - 1, y), ROCK(x - 1, y - 1)));
            else
                *GetTile(x, y) = CAVE_FLOOR_RAW;
        }
    }
#undef ROCK
}

static void Cave_PlaceStairs(s32 x, s32 y)
{
    *GetTile(x, y) = (CAVE_FLOOR_RAW & ~MAPGRID_METATILE_ID_MASK) | METATILE_Cave_LadderDown;
    sStairsX = x;
    sStairsY = y;
}

static const u16 sCaveEntranceTiles[] =
{
    (CAVE_FLOOR_RAW & ~MAPGRID_METATILE_ID_MASK) | METATILE_Cave_LadderUp,
};

static const struct RandomDungeonTheme sCaveTheme =
{
    .chunkLayouts = sCaveChunks,
    .numChunks = ARRAY_COUNT(sCaveChunks),
    .isWallTile = Cave_IsWallTile,
    .isFlippableTile = Cave_IsFlippableTile,
    .autotile = Cave_Autotile,
    .placeStairs = Cave_PlaceStairs,
    .stairsOnFloor = TRUE,
    .entranceTiles = sCaveEntranceTiles,
    .entranceWidth = 1,
    .entranceHeight = 1,
    .entranceMouthX = 0,
    .floorTile = CAVE_FLOOR_RAW,
    .puzzleType = PUZZLE_TYPE_CRACKED_FLOOR,
};

// ---------------------------------------------------------------------------
// Dungeons
// ---------------------------------------------------------------------------

// Evolved forms only appear deeper in; Raichu and Shiftry are extremely rare.
static const struct RandomDungeonWildMon sPetalburgWoodsWildMons[] =
{
    {SPECIES_WURMPLE,   12, 0},
    {SPECIES_SHROOMISH, 12, 0},
    {SPECIES_SEEDOT,    10, 0},
    {SPECIES_SLAKOTH,    8, 0},
    {SPECIES_TAILLOW,    8, 0},
    {SPECIES_ZIGZAGOON,  8, 0},
    {SPECIES_LEDYBA,     8, 0},
    {SPECIES_TEDDIURSA,  7, 0},
    {SPECIES_ODDISH,     7, 0},
    {SPECIES_MEOWTH,     6, 0},
    {SPECIES_NINCADA,    6, 0},
    {SPECIES_SPINARAK,   6, 0},
    {SPECIES_PICHU,      5, 0},
    {SPECIES_HOOTHOOT,   5, 0},
    {SPECIES_POOCHYENA,  6, 0},
    {SPECIES_ZUBAT,      6, 0},
    {SPECIES_NIDORAN_M,  6, 0},
    {SPECIES_NIDORAN_F,  6, 0},
    {SPECIES_MANKEY,     6, 0},
    {SPECIES_SUNKERN,    6, 0},
    {SPECIES_SILCOON,    4, 0},
    {SPECIES_CASCOON,    4, 0},
    // Evolved forms, from the level they evolve at.
    {SPECIES_PIKACHU,    3, 0},
    {SPECIES_NUZLEAF,    3, 0}, // Lv. 13+
    {SPECIES_NIDORINO,   3, 0}, // Lv. 16+
    {SPECIES_NIDORINA,   3, 0}, // Lv. 16+
    {SPECIES_LEDIAN,     2, 0}, // Lv. 14+
    {SPECIES_LINOONE,    2, 0}, // Lv. 18+
    {SPECIES_NINJASK,    2, 0}, // Lv. 20
    {SPECIES_BEAUTIFLY,  2, 0}, // Lv. 10+
    {SPECIES_DUSTOX,     2, 0}, // Lv. 10+
    {SPECIES_SUNFLORA,   1, 0}, // Lv. 20
    {SPECIES_HERACROSS,  1, 1},
    {SPECIES_PINSIR,     1, 1},
    {SPECIES_RAICHU,     1, 0}, // Lv. 20
    {SPECIES_SHIFTRY,    1, 0}, // Lv. 20
};

//                                   First  Middle  Last floor
static const struct RandomDungeonItem sPetalburgWoodsItems[] =
{
    {ITEM_POTION,        {16, 10,  4}},
    {ITEM_POKE_BALL,     {14,  8,  3}},
    {ITEM_ORAN_BERRY,    {12,  8,  4}},
    {ITEM_ETHER,         {10, 10,  6}},
    {ITEM_ANTIDOTE,      { 6,  4,  2}},
    {ITEM_PARALYZE_HEAL, { 5,  4,  2}},
    {ITEM_AWAKENING,     { 5,  4,  2}},
    {ITEM_TINY_MUSHROOM, { 6,  6,  3}},
    {ITEM_REPEL,         { 4,  3,  2}},
    {ITEM_ESCAPE_ROPE,   { 3,  3,  2}},
    {ITEM_SUPER_POTION,  { 3,  8,  8}},
    {ITEM_GREAT_BALL,    { 2,  7,  8}},
    {ITEM_NEST_BALL,     { 2,  6,  6}},
    {ITEM_SUPER_ETHER,   { 0,  4,  6}},
    {ITEM_BIG_MUSHROOM,  { 0,  3,  6}},
    {ITEM_REVIVE,        { 0,  2,  5}},
    {ITEM_ULTRA_BALL,    { 0,  1,  5}},
    {ITEM_MIRACLE_SEED,  { 0,  1,  3}},
    {ITEM_LEAF_STONE,    { 0,  1,  2}}, // The Woods' evolution stone.
};

// The reward room's item (MP Up, PP Down and Rare Candy are only found here).
static const struct RandomDungeonRewardItem sPetalburgWoodsRewardItems[] =
{
    {ITEM_RARE_CANDY,    1, REWARD_TIER_COMMON,    6},
    {ITEM_ELIXIR,        1, REWARD_TIER_COMMON,    6}, // MP Up
    {ITEM_PP_UP,         1, REWARD_TIER_COMMON,    6}, // PP Down
    {ITEM_ULTRA_BALL,    3, REWARD_TIER_COMMON,    6},
    {ITEM_REVIVE,        2, REWARD_TIER_COMMON,    6},
    {ITEM_BIG_MUSHROOM,  1, REWARD_TIER_COMMON,    6},
    {ITEM_HP_UP,         1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_PROTEIN,       1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_IRON,          1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_CALCIUM,       1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_ZINC,          1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_CARBOS,        1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_MIRACLE_SEED,  1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_SILVER_POWDER, 1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_MAX_REVIVE,    1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_RARE_CANDY,    2, REWARD_TIER_UNCOMMON,  6},
    {ITEM_PP_MAX,        1, REWARD_TIER_RARE,      1}, // PP Min
    {ITEM_LUCKY_EGG,     1, REWARD_TIER_RARE,      1},
    {ITEM_QUICK_CLAW,    1, REWARD_TIER_RARE,      1},
    {ITEM_LEAF_STONE,    1, REWARD_TIER_RARE,      1},
    {ITEM_MAX_ELIXIR,    1, REWARD_TIER_VERY_RARE, 1}, // MP Max
    {ITEM_LEFTOVERS,     1, REWARD_TIER_VERY_RARE, 1},
};

// The reward room's Pokémon, at a level a little above the trainers'. Each only
// appears from the level it evolves at; the very rare tier is a shiny one of these.
static const struct RandomDungeonRewardMon sPetalburgWoodsRewardMons[] =
{
    {SPECIES_BEAUTIFLY, REWARD_TIER_COMMON},
    {SPECIES_DUSTOX,    REWARD_TIER_COMMON},
    {SPECIES_LEDIAN,    REWARD_TIER_COMMON},
    {SPECIES_LINOONE,   REWARD_TIER_COMMON},
    {SPECIES_VIGOROTH,  REWARD_TIER_COMMON},
    {SPECIES_NINJASK,   REWARD_TIER_COMMON},
    {SPECIES_SUNFLORA,  REWARD_TIER_COMMON},
    {SPECIES_HERACROSS, REWARD_TIER_UNCOMMON},
    {SPECIES_PINSIR,    REWARD_TIER_UNCOMMON},
    {SPECIES_BELLOSSOM, REWARD_TIER_RARE},
    {SPECIES_NIDOKING,  REWARD_TIER_RARE},
    {SPECIES_NIDOQUEEN, REWARD_TIER_RARE},
    {SPECIES_RAICHU,    REWARD_TIER_RARE},
    {SPECIES_SHIFTRY,   REWARD_TIER_RARE},
};

static const struct Trainer sDungeonTrainerPool[DIFFICULTY_COUNT][RANDOM_DUNGEON_TRAINERS_COUNT] =
{
#include "data/random_dungeon_trainers.h"
};

static const struct RandomDungeonTrainer sPetalburgWoodsTrainers[] =
{
    {RANDOM_DUNGEON_WOODS_1,  OBJ_EVENT_GFX_BUG_CATCHER},
    {RANDOM_DUNGEON_WOODS_2,  OBJ_EVENT_GFX_BUG_CATCHER},
    {RANDOM_DUNGEON_WOODS_3,  OBJ_EVENT_GFX_MANIAC},
    {RANDOM_DUNGEON_WOODS_4,  OBJ_EVENT_GFX_LASS},
    {RANDOM_DUNGEON_WOODS_5,  OBJ_EVENT_GFX_CAMPER},
    {RANDOM_DUNGEON_WOODS_6,  OBJ_EVENT_GFX_PICNICKER},
    {RANDOM_DUNGEON_WOODS_7,  OBJ_EVENT_GFX_YOUNGSTER},
    {RANDOM_DUNGEON_WOODS_8,  OBJ_EVENT_GFX_WOMAN_2},
    {RANDOM_DUNGEON_WOODS_9,  OBJ_EVENT_GFX_NINJA_BOY},
    {RANDOM_DUNGEON_WOODS_10, OBJ_EVENT_GFX_PICNICKER},
};

// Granite Cave. Evolved forms appear from the level they evolve at.
static const struct RandomDungeonWildMon sGraniteCaveWildMons[] =
{
    {SPECIES_ZUBAT,      12, 0},
    {SPECIES_GEODUDE,    12, 0},
    {SPECIES_MAKUHITA,   10, 0},
    {SPECIES_ARON,       10, 0},
    {SPECIES_SABLEYE,     8, 0},
    {SPECIES_MAWILE,      8, 0},
    {SPECIES_WHISMUR,     8, 0},
    {SPECIES_DIGLETT,     6, 0},
    {SPECIES_ABRA,        6, 0},
    {SPECIES_NOSEPASS,    5, 0},
    {SPECIES_ONIX,        5, 0},
    {SPECIES_MISDREAVUS,  4, 0},
    {SPECIES_SHUCKLE,     2, 0},
    {SPECIES_LOUDRED,     3, 0}, // Lv. 16+
    {SPECIES_GOLBAT,      3, 0}, // Lv. 22+
    {SPECIES_GRAVELER,    3, 0}, // Lv. 24+
    {SPECIES_DUGTRIO,     2, 0}, // Lv. 20+
    {SPECIES_KADABRA,     2, 0}, // Lv. 22+
    {SPECIES_LAIRON,      2, 0}, // Lv. 26+
    {SPECIES_STEELIX,     1, 0}, // Lv. 20+
    {SPECIES_PROBOPASS,   1, 0}, // Lv. 25+
    {SPECIES_BELDUM,      1, 3}, // Only from the 4th floor.
};

//                                   First  Middle  Last floor
static const struct RandomDungeonItem sGraniteCaveItems[] =
{
    {ITEM_POTION,        {16, 10,  4}},
    {ITEM_POKE_BALL,     {14,  8,  3}},
    {ITEM_ETHER,         {10, 10,  6}},
    {ITEM_STARDUST,      { 8,  8,  6}},
    {ITEM_ESCAPE_ROPE,   { 6,  4,  2}},
    {ITEM_REPEL,         { 6,  4,  2}},
    {ITEM_ANTIDOTE,      { 5,  3,  2}},
    {ITEM_PARALYZE_HEAL, { 5,  3,  2}},
    {ITEM_AWAKENING,     { 4,  3,  2}},
    {ITEM_SUPER_POTION,  { 3,  8,  8}},
    {ITEM_GREAT_BALL,    { 2,  7,  8}},
    {ITEM_SUPER_ETHER,   { 0,  4,  6}},
    {ITEM_REVIVE,        { 0,  2,  5}},
    {ITEM_ULTRA_BALL,    { 0,  1,  5}},
    {ITEM_HARD_STONE,    { 0,  2,  3}},
    {ITEM_EVERSTONE,     { 0,  2,  3}},
    {ITEM_STAR_PIECE,    { 0,  1,  3}},
};

static const struct RandomDungeonRewardItem sGraniteCaveRewardItems[] =
{
    {ITEM_RARE_CANDY,    1, REWARD_TIER_COMMON,    6},
    {ITEM_ELIXIR,        1, REWARD_TIER_COMMON,    6}, // MP Up
    {ITEM_PP_UP,         1, REWARD_TIER_COMMON,    6}, // PP Down
    {ITEM_STAR_PIECE,    1, REWARD_TIER_COMMON,    6},
    {ITEM_ULTRA_BALL,    3, REWARD_TIER_COMMON,    6},
    {ITEM_HP_UP,         1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_PROTEIN,       1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_IRON,          1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_CALCIUM,       1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_ZINC,          1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_CARBOS,        1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_HARD_STONE,    1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_MAX_REVIVE,    1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_NUGGET,        1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_PP_MAX,        1, REWARD_TIER_RARE,      1}, // PP Min
    {ITEM_METAL_COAT,    1, REWARD_TIER_RARE,      1},
    {ITEM_MAX_ELIXIR,    1, REWARD_TIER_VERY_RARE, 1}, // MP Max
    {ITEM_LEFTOVERS,     1, REWARD_TIER_VERY_RARE, 1},
};

static const struct RandomDungeonRewardMon sGraniteCaveRewardMons[] =
{
    {SPECIES_LOUDRED,    REWARD_TIER_COMMON},
    {SPECIES_GOLBAT,     REWARD_TIER_COMMON},
    {SPECIES_MAWILE,     REWARD_TIER_COMMON},
    {SPECIES_SABLEYE,    REWARD_TIER_COMMON},
    {SPECIES_ONIX,       REWARD_TIER_COMMON},
    {SPECIES_MISDREAVUS, REWARD_TIER_COMMON},
    {SPECIES_KADABRA,    REWARD_TIER_COMMON},
    {SPECIES_DUGTRIO,    REWARD_TIER_UNCOMMON},
    {SPECIES_GRAVELER,   REWARD_TIER_UNCOMMON},
    {SPECIES_STEELIX,    REWARD_TIER_UNCOMMON},
    {SPECIES_PROBOPASS,  REWARD_TIER_UNCOMMON},
    {SPECIES_LAIRON,     REWARD_TIER_RARE},
    {SPECIES_METANG,     REWARD_TIER_RARE},
    {SPECIES_ALAKAZAM,   REWARD_TIER_RARE},
};

static const struct RandomDungeonTrainer sGraniteCaveTrainers[] =
{
    {RANDOM_DUNGEON_GRANITE_1,  OBJ_EVENT_GFX_HIKER},
    {RANDOM_DUNGEON_GRANITE_2,  OBJ_EVENT_GFX_HIKER},
    {RANDOM_DUNGEON_GRANITE_3,  OBJ_EVENT_GFX_HIKER},
    {RANDOM_DUNGEON_GRANITE_4,  OBJ_EVENT_GFX_MANIAC},
    {RANDOM_DUNGEON_GRANITE_5,  OBJ_EVENT_GFX_MANIAC},
    {RANDOM_DUNGEON_GRANITE_6,  OBJ_EVENT_GFX_BLACK_BELT},
    {RANDOM_DUNGEON_GRANITE_7,  OBJ_EVENT_GFX_GIRL_3},
    {RANDOM_DUNGEON_GRANITE_8,  OBJ_EVENT_GFX_CAMPER},
    {RANDOM_DUNGEON_GRANITE_9,  OBJ_EVENT_GFX_PICNICKER},
    {RANDOM_DUNGEON_GRANITE_10, OBJ_EVENT_GFX_HEX_MANIAC},
};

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
        .entranceScript = RandomDungeon_Forest_EventScript_Cave,
        .trainerScript = RandomDungeon_EventScript_Trainer,
        .allowDig = FALSE, // There's no digging out from under trees.
        .wildMons = sPetalburgWoodsWildMons,
        .numWildMons = ARRAY_COUNT(sPetalburgWoodsWildMons),
        .encounterRate = 20,
        .minLevel = 7,
        .maxLevel = 20,
        .items = sPetalburgWoodsItems,
        .numItems = ARRAY_COUNT(sPetalburgWoodsItems),
        .minItemsPerFloor = 2,
        .maxItemsPerFloor = 4,
        .trainers = sPetalburgWoodsTrainers,
        .numTrainers = ARRAY_COUNT(sPetalburgWoodsTrainers),
        .minTrainersPerFloor = 1,
        .maxTrainersPerFloor = 3,
        .rewardMapGroup = MAP_GROUP(MAP_RANDOM_DUNGEON_FOREST_REWARD),
        .rewardMapNum = MAP_NUM(MAP_RANDOM_DUNGEON_FOREST_REWARD),
        .rewardX = 12,
        .rewardY = 16,
        .rewardItems = sPetalburgWoodsRewardItems,
        .numRewardItems = ARRAY_COUNT(sPetalburgWoodsRewardItems),
        .rewardMons = sPetalburgWoodsRewardMons,
        .numRewardMons = ARRAY_COUNT(sPetalburgWoodsRewardMons),
        // The cave in the rock in the north-east corner of the woods.
        .entranceMapGroup = MAP_GROUP(MAP_PETALBURG_WOODS),
        .entranceMapNum = MAP_NUM(MAP_PETALBURG_WOODS),
        .exitX = 43,
        .exitY = 13,
    },
    [RANDOM_DUNGEON_GRANITE_CAVE] =
    {
        .floorLayout = LAYOUT_RANDOM_DUNGEON_GRANITE_CAVE,
        .mapGroup = MAP_GROUP(MAP_RANDOM_DUNGEON_GRANITE_CAVE),
        .mapNum = MAP_NUM(MAP_RANDOM_DUNGEON_GRANITE_CAVE),
        .minFloors = 4,
        .maxFloors = 7,
        .minGridWidth = 3,
        .maxGridWidth = 4,
        .minGridHeight = 2,
        .maxGridHeight = 3,
        .theme = &sCaveTheme,
        .stairsScript = RandomDungeon_GraniteCave_EventScript_LadderDown,
        .entranceScript = RandomDungeon_GraniteCave_EventScript_LadderUp,
        .trainerScript = RandomDungeon_GraniteCave_EventScript_Trainer,
        .allowDig = TRUE,
        .wildMons = sGraniteCaveWildMons,
        .numWildMons = ARRAY_COUNT(sGraniteCaveWildMons),
        .encounterRate = 10, // Pokémon can be met anywhere in a cave, not just in grass.
        .minLevel = 10,
        .maxLevel = 30,
        .items = sGraniteCaveItems,
        .numItems = ARRAY_COUNT(sGraniteCaveItems),
        .minItemsPerFloor = 2,
        .maxItemsPerFloor = 4,
        .trainers = sGraniteCaveTrainers,
        .numTrainers = ARRAY_COUNT(sGraniteCaveTrainers),
        .minTrainersPerFloor = 1,
        .maxTrainersPerFloor = 3,
        .rewardMapGroup = MAP_GROUP(MAP_RANDOM_DUNGEON_GRANITE_CAVE_REWARD),
        .rewardMapNum = MAP_NUM(MAP_RANDOM_DUNGEON_GRANITE_CAVE_REWARD),
        .rewardX = 12,
        .rewardY = 16,
        .rewardItems = sGraniteCaveRewardItems,
        .numRewardItems = ARRAY_COUNT(sGraniteCaveRewardItems),
        .rewardMons = sGraniteCaveRewardMons,
        .numRewardMons = ARRAY_COUNT(sGraniteCaveRewardMons),
        // The ladder Steven found at the back of his room.
        .entranceMapGroup = MAP_GROUP(MAP_GRANITE_CAVE_STEVENS_ROOM),
        .entranceMapNum = MAP_NUM(MAP_GRANITE_CAVE_STEVENS_ROOM),
        .exitX = 9,
        .exitY = 10,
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
    bool8 visited[RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_MAX_GRID] = {0};
    u32 depth = 0;
    u32 i, side, neighbor;

    memset(plan, 0, sizeof(*plan));
    i = DungeonRandom() % numChunks;
    stack[depth++] = i;
    visited[i] = TRUE;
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

}

// The way on is in the chunk farthest from the start.
static void FindExitChunk(struct FloorPlan *plan)
{
    u8 dist[RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_MAX_GRID];
    u8 queue[RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_MAX_GRID];
    u32 head = 0, tail = 0, side, neighbor;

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
            if (theme->stairsOnFloor)
            {
                // Inside the chunk's ring, on open ground the player can stand below.
                if (cy > 0 && !IsWallCell(theme, baseX + cx, baseY + cy))
                    candidates[numCandidates++] = cy * RANDOM_DUNGEON_CHUNK_CELLS + cx;
            }
            else if (IsWallCell(theme, baseX + cx, baseY + cy) && !IsWallCell(theme, baseX + cx, baseY + cy + 1))
            {
                candidates[numCandidates++] = cy * RANDOM_DUNGEON_CHUNK_CELLS + cx;
            }
        }
    }
    if (numCandidates == 0) // Every chunk has wall above open ground, but just in case.
        candidates[numCandidates++] = RANDOM_DUNGEON_DOOR_CELL_START;

    cx = candidates[DungeonRandom() % numCandidates];
    cy = cx / RANDOM_DUNGEON_CHUNK_CELLS;
    cx %= RANDOM_DUNGEON_CHUNK_CELLS;
    theme->placeStairs((baseX + cx) * RANDOM_DUNGEON_CELL_SIZE, (baseY + cy) * RANDOM_DUNGEON_CELL_SIZE);
}

static bool32 IsOpenTile(s32 x, s32 y)
{
    if (x < 0 || y < 0 || x >= GetFloorWidth() || y >= GetFloorHeight())
        return FALSE;
    return UNPACK_COLLISION(*GetTile(x, y)) == 0;
}

// Whether every open tile can be reached from (startX, startY).
static bool32 IsFloorConnected(s32 startX, s32 startY)
{
    s32 w = GetFloorWidth(), h = GetFloorHeight();
    u8 *seen = AllocZeroed(w * h);
    u16 *queue = Alloc(w * h * sizeof(u16));
    u32 head = 0, tail = 0, open = 0;
    s32 x, y;

    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
            if (IsOpenTile(x, y))
                open++;
    seen[startY * w + startX] = TRUE;
    queue[tail++] = startY * w + startX;
    while (head < tail)
    {
        u32 i, pos = queue[head++];
        for (i = 0; i < SIDE_COUNT; i++)
        {
            s32 nx = pos % w + sSideOffsets[i][0], ny = pos / w + sSideOffsets[i][1];
            if (IsOpenTile(nx, ny) && !seen[ny * w + nx])
            {
                seen[ny * w + nx] = TRUE;
                queue[tail++] = ny * w + nx;
            }
        }
    }
    Free(seen);
    Free(queue);
    return tail == open;
}

// Puts the way in on open ground in the chunk, somewhere it doesn't cut the
// floor in two. Returns FALSE if the chunk has no such spot.
static bool32 TryPlaceEntrance(const struct RandomDungeonTheme *theme, u32 chunk)
{
    s32 originX = (chunk % sGridWidth) * RANDOM_DUNGEON_CHUNK_SIZE;
    s32 originY = (chunk / sGridWidth) * RANDOM_DUNGEON_CHUNK_SIZE;
    s32 w = theme->entranceWidth, h = theme->entranceHeight;
    s32 span = RANDOM_DUNGEON_CHUNK_SIZE - w + 1;
    s32 numSpots = span * (RANDOM_DUNGEON_CHUNK_SIZE - h);
    s32 first = DungeonRandom() % numSpots;
    s32 n, dx, dy, checks = 0;
    u16 saved[16];

    for (n = 0; n < numSpots; n++)
    {
        s32 x = originX + (first + n) % numSpots % span;
        s32 y = originY + (first + n) % numSpots / span;
        bool32 clear = TRUE;

        // The block and the row in front of it must be open ground, so nothing
        // (like the leafy edge above a tree) is drawn under the rock.
        for (dy = 0; dy <= h && clear; dy++)
            for (dx = 0; dx < w && clear; dx++)
                clear = IsOpenTile(x + dx, y + dy);
        if (!clear)
            continue;

        for (dy = 0; dy < h; dy++)
        {
            for (dx = 0; dx < w; dx++)
            {
                saved[dy * w + dx] = *GetTile(x + dx, y + dy);
                *GetTile(x + dx, y + dy) = theme->entranceTiles[dy * w + dx];
            }
        }
        // Checking connectivity is the slow part, so only try a few spots per chunk.
        if (++checks > 8)
        {
            clear = FALSE;
        }
        else if (IsFloorConnected(x + theme->entranceMouthX, y + h))
        {
            sEntranceX = x + theme->entranceMouthX;
            sEntranceY = y + h - 1;
            return TRUE;
        }
        for (dy = 0; dy < h; dy++)
            for (dx = 0; dx < w; dx++)
                *GetTile(x + dx, y + dy) = saved[dy * w + dx];
        if (!clear)
            break;
    }
    return FALSE;
}

// The first chunk (from a random one) with room for the way in starts the floor.
static void PlaceEntrance(const struct RandomDungeonTheme *theme, struct FloorPlan *plan)
{
    u32 numChunks = sGridWidth * sGridHeight;
    u32 first = DungeonRandom() % numChunks;
    u32 i;

    for (i = 0; i < numChunks; i++)
    {
        plan->start = (first + i) % numChunks;
        if (TryPlaceEntrance(theme, plan->start))
            return;
    }
    // No chunk had room (the chunks are drawn so this can't happen): the
    // floor just has no way back up.
    plan->start = first;
    sEntranceX = sEntranceY = -1;
}

// ---------------------------------------------------------------------------
// Puzzle rooms. Every floor has at least one: the room with the way down is
// sometimes a full puzzle room, with the way down behind the puzzle, and one
// or two other rooms are side puzzles guarding a prize ball.
//
// A puzzle room is generated rather than drawn: the chunk's walls and
// doorways, a one-tile walkway round the inside of the walls (so its doorways
// always connect), and in the middle a 10x10 block holding the puzzle, a ring
// of obstacles around 8x8 tiles with an opening or two. The puzzle's tiles are
// laid over the floor once the walls are drawn, and redrawn as it changes.
//
// Gates (forest): every switch (a flower patch) flips every gate: raised ones
// (thorn bushes) sink into tufts of grass and sunken ones rise. The prize, or
// the hollow in a tree that leads down, sits in the block's top corner.
// Cracked floor (cave): a field of cracked tiles, each breaking into a hole
// once the player steps off it. Stepping on every one crumbles the boulder in
// front of the prize or the ladder down; walking into a hole drops the player
// back outside the field to try again.
//
// A solved puzzle stays solved all day (gates stay down, the boulder stays
// gone); leaving a room unsolved puts it back as it was.
// ---------------------------------------------------------------------------

#define PUZZLE_BLOCK_SIZE   10
#define PUZZLE_BLOCK_OFFSET 3 // The block's top-left tile within its chunk.
#define PUZZLE_INNER_SIZE   8
#define PUZZLE_NONE         0xFF

#define METATILE_Forest_Bush       0x00F
#define METATILE_Forest_ThornBush  0x016
#define METATILE_Forest_Flowers    0x004
#define METATILE_Cave_Rubble       0x202
#define METATILE_Cave_Rubble2      0x203
#define METATILE_Cave_Boulder      0x250

enum
{
    PUZZLE_TILE_FLOOR,    // Left as drawn.
    PUZZLE_TILE_OBSTACLE,
    PUZZLE_TILE_CRACKED,
    PUZZLE_TILE_GATE_A,   // Raised at first.
    PUZZLE_TILE_GATE_B,   // Sunken at first.
    PUZZLE_TILE_SWITCH,
    PUZZLE_TILE_BARRIER,  // Gone once the puzzle is solved.
    PUZZLE_TILE_GOAL,     // Stepping here solves a gate puzzle.
    PUZZLE_TILE_TREE,     // Holds the way down (forest).
};

struct PuzzleRoom
{
    u8 chunk;
    u8 index;          // 0: the full puzzle, then side puzzles (the bit in the day record).
    u8 numCracked;
    s8 prizeX, prizeY; // In the block: the prize ball, or the way down (a ladder, or a tree's top-left).
    u8 tiles[PUZZLE_BLOCK_SIZE][PUZZLE_BLOCK_SIZE]; // [y][x]
};

static EWRAM_DATA struct PuzzleRoom sPuzzleRooms[RANDOM_DUNGEON_MAX_PUZZLES_PER_FLOOR] = {0};
static EWRAM_DATA u8 sNumPuzzleRooms = 0;
// Where a fall through cracked floor puts the player.
static EWRAM_DATA bool8 sPuzzleArrive = FALSE;
static EWRAM_DATA s16 sPuzzleArriveX = 0;
static EWRAM_DATA s16 sPuzzleArriveY = 0;

static const s8 sPuzzleDirs[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};

static u32 GetChunkAt(s32 x, s32 y)
{
    if (x < 0 || y < 0 || x >= GetFloorWidth() || y >= GetFloorHeight())
        return PUZZLE_NONE;
    return (y / RANDOM_DUNGEON_CHUNK_SIZE) * sGridWidth + x / RANDOM_DUNGEON_CHUNK_SIZE;
}

static struct PuzzleRoom *GetPuzzleRoom(u32 chunk)
{
    u32 i;

    for (i = 0; i < sNumPuzzleRooms; i++)
    {
        if (sPuzzleRooms[i].chunk == chunk)
            return &sPuzzleRooms[i];
    }
    return NULL;
}

static bool32 IsPuzzleChunk(u32 chunk)
{
    return GetPuzzleRoom(chunk) != NULL;
}

// The floor coordinates of the block's top-left tile.
static void GetBlockOrigin(const struct PuzzleRoom *room, s32 *x, s32 *y)
{
    *x = (room->chunk % sGridWidth) * RANDOM_DUNGEON_CHUNK_SIZE + PUZZLE_BLOCK_OFFSET;
    *y = (room->chunk / sGridWidth) * RANDOM_DUNGEON_CHUNK_SIZE + PUZZLE_BLOCK_OFFSET;
}

static u32 GetPuzzleBit(const struct PuzzleRoom *room)
{
    return VarGet(VAR_RANDOM_DUNGEON_FLOOR) * RANDOM_DUNGEON_MAX_PUZZLES_PER_FLOOR + room->index;
}

static bool32 IsPuzzleSolved(const struct PuzzleRoom *room)
{
    u32 bit = GetPuzzleBit(room);
    return bit < 32 && ((GetDungeonRecord(GetCurrentRandomDungeon())->puzzlesSolved >> bit) & 1);
}

static void SetPuzzleSolved(const struct PuzzleRoom *room)
{
    u32 bit = GetPuzzleBit(room);
    if (bit < 32)
        GetDungeonRecord(GetCurrentRandomDungeon())->puzzlesSolved |= 1u << bit;
}

static void ClearPuzzleProgress(void)
{
    struct RandomDungeonPuzzleProgress *progress = &gSaveBlock3Ptr->randomDungeonPuzzle;

    memset(progress, 0, sizeof(*progress));
    progress->chunk = PUZZLE_NONE;
}

// Each puzzle has its own seed, so it doesn't change with anything else on the floor.
static void SeedPuzzleRandom(u32 chunk)
{
    sRngState = HashU32(GetDungeonSeed(GetCurrentRandomDungeon(), VarGet(VAR_RANDOM_DUNGEON_DAY), VarGet(VAR_RANDOM_DUNGEON_FLOOR))
                        ^ ((chunk + 1) * 0x85EBCA6B));
}

static void MirrorPuzzle(struct PuzzleRoom *room, bool32 flipX, bool32 flipY)
{
    s32 x, y;
    u8 tile;

    for (y = 0; y < PUZZLE_BLOCK_SIZE; y++)
    {
        for (x = 0; x < PUZZLE_BLOCK_SIZE / 2 && flipX; x++)
        {
            tile = room->tiles[y][x];
            room->tiles[y][x] = room->tiles[y][PUZZLE_BLOCK_SIZE - 1 - x];
            room->tiles[y][PUZZLE_BLOCK_SIZE - 1 - x] = tile;
        }
    }
    for (y = 0; y < PUZZLE_BLOCK_SIZE / 2 && flipY; y++)
    {
        for (x = 0; x < PUZZLE_BLOCK_SIZE; x++)
        {
            tile = room->tiles[y][x];
            room->tiles[y][x] = room->tiles[PUZZLE_BLOCK_SIZE - 1 - y][x];
            room->tiles[PUZZLE_BLOCK_SIZE - 1 - y][x] = tile;
        }
    }
    if (flipX)
        room->prizeX = PUZZLE_BLOCK_SIZE - 1 - room->prizeX;
    if (flipY)
        room->prizeY = PUZZLE_BLOCK_SIZE - 1 - room->prizeY;
}

static bool32 IsInnerTile(s32 x, s32 y)
{
    return x >= 1 && y >= 1 && x <= PUZZLE_INNER_SIZE && y <= PUZZLE_INNER_SIZE;
}

static u32 GetInnerIndex(s32 x, s32 y)
{
    return (y - 1) * PUZZLE_INNER_SIZE + (x - 1);
}

// --- Gates ------------------------------------------------------------------

#define GATE_NODE(x, y, flipped) ((((y) * PUZZLE_BLOCK_SIZE) + (x)) * 2 + (flipped))
#define GATE_NODES (PUZZLE_BLOCK_SIZE * PUZZLE_BLOCK_SIZE * 2)

static bool32 Gates_IsPassable(const struct PuzzleRoom *room, s32 x, s32 y, u32 flipped)
{
    if (x < 0 || y < 0 || x >= PUZZLE_BLOCK_SIZE || y >= PUZZLE_BLOCK_SIZE)
        return FALSE;
    switch (room->tiles[y][x])
    {
    case PUZZLE_TILE_FLOOR:
    case PUZZLE_TILE_SWITCH:
    case PUZZLE_TILE_GOAL:
        return TRUE;
    case PUZZLE_TILE_GATE_A:
        return flipped;
    case PUZZLE_TILE_GATE_B:
        return !flipped;
    default:
        return FALSE;
    }
}

// Searches the puzzle from its opening (gates as they start). Returns the fewest
// switch presses needed to reach the goal, or -1 if it can't be reached; dist
// gets the fewest presses to reach each (tile, gates flipped), 0xFF if never.
static s32 Gates_Solve(const struct PuzzleRoom *room, s32 openX, s32 openY, u8 *dist)
{
    u8 queue[GATE_NODES], next[GATE_NODES];
    u32 head, tail, numNext, level, i, d;
    s32 best = -1;

    // Breadth-first over free moves, one layer per press.
    memset(dist, 0xFF, GATE_NODES);
    dist[GATE_NODE(openX, openY, 0)] = 0;
    queue[0] = GATE_NODE(openX, openY, 0);
    tail = 1;
    for (level = 0; tail > 0 && level < 0xFE; level++)
    {
        numNext = 0;
        for (head = 0; head < tail; head++)
        {
            u32 node = queue[head];
            s32 x = (node >> 1) % PUZZLE_BLOCK_SIZE, y = (node >> 1) / PUZZLE_BLOCK_SIZE;
            u32 flipped = node & 1;

            if (dist[node] != level)
                continue;
            for (d = 0; d < 4; d++)
            {
                s32 nx = x + sPuzzleDirs[d][0], ny = y + sPuzzleDirs[d][1];
                bool32 press;
                u32 to;

                if (!Gates_IsPassable(room, nx, ny, flipped))
                    continue;
                press = (room->tiles[ny][nx] == PUZZLE_TILE_SWITCH);
                to = GATE_NODE(nx, ny, flipped ^ press);
                if (!press && dist[to] > level)
                {
                    dist[to] = level;
                    queue[tail++] = to;
                }
                else if (press && dist[to] > level + 1)
                {
                    dist[to] = level + 1;
                    next[numNext++] = to;
                }
            }
        }
        memcpy(queue, next, numNext);
        tail = numNext;
    }

    for (i = 0; i < GATE_NODES; i++)
    {
        if (dist[i] != 0xFF && room->tiles[(i >> 1) / PUZZLE_BLOCK_SIZE][(i >> 1) % PUZZLE_BLOCK_SIZE] == PUZZLE_TILE_GOAL
         && (best < 0 || dist[i] < best))
            best = dist[i];
    }
    return best;
}

// Whether the opening can be reached again from everywhere the player can get
// to (dist from Gates_Solve), so they can never be shut in.
static bool32 Gates_CanAlwaysLeave(const struct PuzzleRoom *room, s32 openX, s32 openY, const u8 *dist)
{
    bool8 canReturn[GATE_NODES];
    u8 queue[GATE_NODES];
    u32 head, tail, i, d;

    // Backwards from the opening.
    memset(canReturn, FALSE, sizeof(canReturn));
    canReturn[GATE_NODE(openX, openY, 0)] = canReturn[GATE_NODE(openX, openY, 1)] = TRUE;
    queue[0] = GATE_NODE(openX, openY, 0);
    queue[1] = GATE_NODE(openX, openY, 1);
    tail = 2;
    for (head = 0; head < tail; head++)
    {
        u32 node = queue[head];
        s32 x = (node >> 1) % PUZZLE_BLOCK_SIZE, y = (node >> 1) / PUZZLE_BLOCK_SIZE;
        // The state before stepping here.
        u32 flipped = (node & 1) ^ (room->tiles[y][x] == PUZZLE_TILE_SWITCH);

        if (!Gates_IsPassable(room, x, y, flipped))
            continue;
        for (d = 0; d < 4; d++)
        {
            s32 px = x + sPuzzleDirs[d][0], py = y + sPuzzleDirs[d][1];
            u32 from;

            if (!Gates_IsPassable(room, px, py, flipped))
                continue;
            from = GATE_NODE(px, py, flipped);
            if (!canReturn[from])
            {
                canReturn[from] = TRUE;
                queue[tail++] = from;
            }
        }
    }
    for (i = 0; i < GATE_NODES; i++)
    {
        if (dist[i] != 0xFF && !canReturn[i])
            return FALSE;
    }
    return TRUE;
}

// Laid out with the tree in the top-left corner, then mirrored.
static void Gates_Fill(struct PuzzleRoom *room, s32 *openX, s32 *openY)
{
    s32 x, y, startX, startY, i;
    u32 numSwitches;

    memset(room->tiles, PUZZLE_TILE_OBSTACLE, sizeof(room->tiles));
    // The tree with the prize or the way down at its foot. The ring above it
    // is left open: it's under the tree's leaves and leads nowhere.
    for (y = 1; y <= 2; y++)
        for (x = 1; x <= 2; x++)
            room->tiles[y][x] = PUZZLE_TILE_TREE;
    room->tiles[0][1] = room->tiles[0][2] = PUZZLE_TILE_FLOOR;
    room->tiles[3][1] = room->tiles[3][2] = PUZZLE_TILE_GOAL;

    // The opening, on the bottom or the far side.
    if (DungeonRandom() & 1)
    {
        *openX = DungeonRandomRange(2, PUZZLE_INNER_SIZE);
        *openY = PUZZLE_BLOCK_SIZE - 1;
        startX = *openX;
        startY = *openY - 1;
    }
    else
    {
        *openX = PUZZLE_BLOCK_SIZE - 1;
        *openY = DungeonRandomRange(3, PUZZLE_INNER_SIZE);
        startX = *openX - 1;
        startY = *openY;
    }
    room->tiles[*openY][*openX] = PUZZLE_TILE_FLOOR;

    for (y = 1; y <= PUZZLE_INNER_SIZE; y++)
    {
        for (x = 1; x <= PUZZLE_INNER_SIZE; x++)
        {
            u32 roll;

            if (room->tiles[y][x] == PUZZLE_TILE_TREE || room->tiles[y][x] == PUZZLE_TILE_GOAL)
                continue;
            // Below the corner of the prize's spot stays shut, so the prize is
            // only reached along the row.
            if (x == 1 && y == 4)
                continue;
            // These odds (with four switches) give a puzzle needing two or more
            // presses in about 9 tries on average.
            roll = DungeonRandom() % 100;
            if (roll < 15)
                room->tiles[y][x] = PUZZLE_TILE_OBSTACLE;
            else if (roll < 35)
                room->tiles[y][x] = PUZZLE_TILE_GATE_A;
            else if (roll < 55)
                room->tiles[y][x] = PUZZLE_TILE_GATE_B;
            else
                room->tiles[y][x] = PUZZLE_TILE_FLOOR;
        }
    }
    room->tiles[startY][startX] = PUZZLE_TILE_FLOOR;

    numSwitches = 4;
    for (i = 0; i < 40 && numSwitches > 0; i++)
    {
        x = DungeonRandomRange(1, PUZZLE_INNER_SIZE);
        y = DungeonRandomRange(1, PUZZLE_INNER_SIZE);
        if (room->tiles[y][x] == PUZZLE_TILE_FLOOR && !(x == startX && y == startY))
        {
            room->tiles[y][x] = PUZZLE_TILE_SWITCH;
            numSwitches--;
        }
    }
}

// Tiles that can't be reached even with every gate down become obstacles.
static void Gates_FillPockets(struct PuzzleRoom *room, s32 openX, s32 openY)
{
    bool8 seen[PUZZLE_BLOCK_SIZE * PUZZLE_BLOCK_SIZE] = {0};
    u8 queue[PUZZLE_BLOCK_SIZE * PUZZLE_BLOCK_SIZE];
    u32 head = 0, tail = 0, d;
    s32 x, y;

    seen[openY * PUZZLE_BLOCK_SIZE + openX] = TRUE;
    queue[tail++] = openY * PUZZLE_BLOCK_SIZE + openX;
    while (head < tail)
    {
        u32 pos = queue[head++];
        for (d = 0; d < 4; d++)
        {
            x = pos % PUZZLE_BLOCK_SIZE + sPuzzleDirs[d][0];
            y = pos / PUZZLE_BLOCK_SIZE + sPuzzleDirs[d][1];
            if (!IsInnerTile(x, y) || seen[y * PUZZLE_BLOCK_SIZE + x])
                continue;
            if (Gates_IsPassable(room, x, y, 0) || Gates_IsPassable(room, x, y, 1))
            {
                seen[y * PUZZLE_BLOCK_SIZE + x] = TRUE;
                queue[tail++] = y * PUZZLE_BLOCK_SIZE + x;
            }
        }
    }
    for (y = 1; y <= PUZZLE_INNER_SIZE; y++)
    {
        for (x = 1; x <= PUZZLE_INNER_SIZE; x++)
        {
            if (!seen[y * PUZZLE_BLOCK_SIZE + x] && room->tiles[y][x] != PUZZLE_TILE_TREE && room->tiles[y][x] != PUZZLE_TILE_GOAL)
                room->tiles[y][x] = PUZZLE_TILE_OBSTACLE;
        }
    }
}

// Tries random layouts until one needs at least two switch presses, keeping the
// best one found; the player can always walk back out.
static void Gates_Generate(struct PuzzleRoom *room, bool32 full)
{
    u8 best[PUZZLE_BLOCK_SIZE][PUZZLE_BLOCK_SIZE];
    s32 bestPresses = 0, bestOpenX = 0, bestOpenY = 0, openX, openY;
    const s32 wanted = 2;
    u32 attempt;
    bool32 flipX = DungeonRandom() & 1;

    for (attempt = 0; attempt < 32 && bestPresses < wanted; attempt++)
    {
        u8 dist[GATE_NODES];
        s32 presses;

        Gates_Fill(room, &openX, &openY);
        presses = Gates_Solve(room, openX, openY, dist);
        if (presses > bestPresses && Gates_CanAlwaysLeave(room, openX, openY, dist))
        {
            memcpy(best, room->tiles, sizeof(best));
            bestPresses = presses;
            bestOpenX = openX;
            bestOpenY = openY;
        }
    }
    if (bestPresses > 0)
    {
        memcpy(room->tiles, best, sizeof(best));
        Gates_FillPockets(room, bestOpenX, bestOpenY);
    }
    else
    {
        // Nothing worked (very unlikely): an open room with the prize in its corner.
        Gates_Fill(room, &openX, &openY);
        for (openY = 1; openY <= PUZZLE_INNER_SIZE; openY++)
            for (openX = 1; openX <= PUZZLE_INNER_SIZE; openX++)
                if (room->tiles[openY][openX] != PUZZLE_TILE_TREE && room->tiles[openY][openX] != PUZZLE_TILE_GOAL)
                    room->tiles[openY][openX] = PUZZLE_TILE_FLOOR;
    }
    if (full)
    {
        // The way down is a hollow in the tree, placed from its top-left tile.
        room->prizeX = flipX ? 2 : 1;
        room->prizeY = 1;
    }
    else
    {
        // The prize lies in the corner, reached from the other goal tile.
        room->prizeX = 1;
        room->prizeY = 3;
    }
    MirrorPuzzle(room, flipX, FALSE);
}

// --- Cracked floor ----------------------------------------------------------

// The field is the inside of the block except the vault in one corner.
static bool32 Cracked_InField(s32 x, s32 y)
{
    return IsInnerTile(x, y) && !(x <= 3 && y <= 3);
}

static bool32 Cracked_OnEdge(s32 x, s32 y)
{
    return Cracked_InField(x, y) && (x == 1 || y == 1 || x == PUZZLE_INNER_SIZE || y == PUZZLE_INNER_SIZE);
}

static u32 Cracked_CountFreeNeighbors(const bool8 *used, s32 x, s32 y)
{
    u32 d, count = 0;

    for (d = 0; d < 4; d++)
    {
        s32 nx = x + sPuzzleDirs[d][0], ny = y + sPuzzleDirs[d][1];
        if (Cracked_InField(nx, ny) && !used[ny * PUZZLE_BLOCK_SIZE + nx])
            count++;
    }
    return count;
}

// Opens the ring next to an end of the path.
static void Cracked_OpenRing(struct PuzzleRoom *room, s32 x, s32 y)
{
    u8 options[4];
    u32 d, count = 0;

    for (d = 0; d < 4; d++)
    {
        s32 nx = x + sPuzzleDirs[d][0], ny = y + sPuzzleDirs[d][1];
        if (!IsInnerTile(nx, ny) && nx >= 0 && ny >= 0 && nx < PUZZLE_BLOCK_SIZE && ny < PUZZLE_BLOCK_SIZE)
            options[count++] = d;
    }
    if (count == 0)
        return;
    d = options[DungeonRandom() % count];
    room->tiles[y + sPuzzleDirs[d][1]][x + sPuzzleDirs[d][0]] = PUZZLE_TILE_FLOOR;
}

// A random path that keeps to itself (it mostly goes where it has the fewest ways
// on, so it winds through the field), from one edge of the field to another. Its
// tiles are the cracked floor; the rest of the field is rubble. Tiles of the path
// that touch without being next to each other on it are what make it a puzzle.
static void Cracked_Generate(struct PuzzleRoom *room, bool32 full)
{
    u8 path[PUZZLE_INNER_SIZE * PUZZLE_INNER_SIZE];
    bool8 used[PUZZLE_BLOCK_SIZE * PUZZLE_BLOCK_SIZE];
    u32 floor = VarGet(VAR_RANDOM_DUNGEON_FLOOR);
    u32 minLength = min(14 + 2 * floor, 28u), maxLength = minLength + 10;
    u32 attempt, length = 0, i;
    bool32 flipX = DungeonRandom() & 1, flipY = DungeonRandom() & 1;
    s32 x, y;

    memset(room->tiles, PUZZLE_TILE_OBSTACLE, sizeof(room->tiles));
    // The vault: 2x2 tiles in the corner, shut in by rubble, with a boulder in
    // the ring between it and the walkway.
    for (y = 1; y <= 2; y++)
        for (x = 1; x <= 2; x++)
            room->tiles[y][x] = PUZZLE_TILE_FLOOR;
    switch (DungeonRandom() % 4)
    {
    case 0: room->tiles[1][0] = PUZZLE_TILE_BARRIER; break;
    case 1: room->tiles[2][0] = PUZZLE_TILE_BARRIER; break;
    case 2: room->tiles[0][1] = PUZZLE_TILE_BARRIER; break;
    default: room->tiles[0][2] = PUZZLE_TILE_BARRIER; break;
    }
    // The prize or the ladder, on the vault's top row once mirrored (a ladder
    // needs open ground below it).
    room->prizeX = DungeonRandomRange(1, 2);
    room->prizeY = flipY ? 2 : 1;

    for (attempt = 0; attempt < 40 && length == 0; attempt++)
    {
        u32 len = 0;

        memset(used, FALSE, sizeof(used));
        do
        {
            x = DungeonRandomRange(1, PUZZLE_INNER_SIZE);
            y = DungeonRandomRange(1, PUZZLE_INNER_SIZE);
        } while (!Cracked_OnEdge(x, y));
        while (len < maxLength)
        {
            u8 options[4];
            u32 d, count = 0, fewest = 5;

            path[len++] = y * PUZZLE_BLOCK_SIZE + x;
            used[y * PUZZLE_BLOCK_SIZE + x] = TRUE;
            for (d = 0; d < 4; d++)
            {
                s32 nx = x + sPuzzleDirs[d][0], ny = y + sPuzzleDirs[d][1];
                if (Cracked_InField(nx, ny) && !used[ny * PUZZLE_BLOCK_SIZE + nx])
                    options[count++] = d;
            }
            if (count == 0)
                break;
            if (DungeonRandom() % 4 != 0)
            {
                // Keep only the steps with the fewest ways on.
                u32 kept = 0;
                for (i = 0; i < count; i++)
                    fewest = min(fewest, Cracked_CountFreeNeighbors(used, x + sPuzzleDirs[options[i]][0], y + sPuzzleDirs[options[i]][1]));
                for (i = 0; i < count; i++)
                    if (Cracked_CountFreeNeighbors(used, x + sPuzzleDirs[options[i]][0], y + sPuzzleDirs[options[i]][1]) == fewest)
                        options[kept++] = options[i];
                count = kept;
            }
            d = options[DungeonRandom() % count];
            x += sPuzzleDirs[d][0];
            y += sPuzzleDirs[d][1];
        }
        // End on the edge of the field, so the player can walk out.
        while (len >= minLength && !Cracked_OnEdge(path[len - 1] % PUZZLE_BLOCK_SIZE, path[len - 1] / PUZZLE_BLOCK_SIZE))
            len--;
        if (len >= minLength)
            length = len;
    }

    room->numCracked = length;
    if (length == 0)
    {
        // Nothing worked (very unlikely): no field, and the vault is open.
        for (y = 0; y < PUZZLE_BLOCK_SIZE; y++)
            for (x = 0; x < PUZZLE_BLOCK_SIZE; x++)
                if (room->tiles[y][x] == PUZZLE_TILE_BARRIER)
                    room->tiles[y][x] = PUZZLE_TILE_FLOOR;
    }
    else
    {
        for (i = 0; i < length; i++)
            room->tiles[path[i] / PUZZLE_BLOCK_SIZE][path[i] % PUZZLE_BLOCK_SIZE] = PUZZLE_TILE_CRACKED;
        Cracked_OpenRing(room, path[0] % PUZZLE_BLOCK_SIZE, path[0] / PUZZLE_BLOCK_SIZE);
        Cracked_OpenRing(room, path[length - 1] % PUZZLE_BLOCK_SIZE, path[length - 1] / PUZZLE_BLOCK_SIZE);
    }
    MirrorPuzzle(room, flipX, flipY);
}

// --- Setting up a floor's puzzles ------------------------------------------

static void WritePuzzleRoomFrame(const struct RandomDungeonTheme *theme, const struct FloorPlan *plan, const struct PuzzleRoom *room, u16 wallTile)
{
    s32 baseX = (room->chunk % sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;
    s32 baseY = (room->chunk / sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;
    u8 links = plan->links[room->chunk];
    s32 cx, cy, x, y;

    for (cy = 0; cy < RANDOM_DUNGEON_CHUNK_CELLS; cy++)
    {
        for (cx = 0; cx < RANDOM_DUNGEON_CHUNK_CELLS; cx++)
        {
            bool32 doorX = (cx >= RANDOM_DUNGEON_DOOR_CELL_START && cx < RANDOM_DUNGEON_DOOR_CELL_START + RANDOM_DUNGEON_DOOR_CELLS);
            bool32 doorY = (cy >= RANDOM_DUNGEON_DOOR_CELL_START && cy < RANDOM_DUNGEON_DOOR_CELL_START + RANDOM_DUNGEON_DOOR_CELLS);
            bool32 wall = (cx == 0 || cy == 0 || cx == RANDOM_DUNGEON_CHUNK_CELLS - 1 || cy == RANDOM_DUNGEON_CHUNK_CELLS - 1);

            // The ring is wall except the doorways the floor plan uses.
            if ((cy == 0 && doorX && (links & (1 << SIDE_UP)))
             || (cy == RANDOM_DUNGEON_CHUNK_CELLS - 1 && doorX && (links & (1 << SIDE_DOWN)))
             || (cx == 0 && doorY && (links & (1 << SIDE_LEFT)))
             || (cx == RANDOM_DUNGEON_CHUNK_CELLS - 1 && doorY && (links & (1 << SIDE_RIGHT))))
                wall = FALSE;

            if (wall)
            {
                SetWallCell(baseX + cx, baseY + cy, wallTile);
            }
            else
            {
                for (y = 0; y < RANDOM_DUNGEON_CELL_SIZE; y++)
                    for (x = 0; x < RANDOM_DUNGEON_CELL_SIZE; x++)
                        *GetTile((baseX + cx) * RANDOM_DUNGEON_CELL_SIZE + x, (baseY + cy) * RANDOM_DUNGEON_CELL_SIZE + y) = theme->floorTile;
            }
        }
    }
    // A tree in the block is a wall cell (its tiles line up with the cells).
    for (y = 0; y < PUZZLE_BLOCK_SIZE; y++)
    {
        for (x = 0; x < PUZZLE_BLOCK_SIZE; x++)
        {
            s32 tileX = baseX * RANDOM_DUNGEON_CELL_SIZE + PUZZLE_BLOCK_OFFSET + x;
            s32 tileY = baseY * RANDOM_DUNGEON_CELL_SIZE + PUZZLE_BLOCK_OFFSET + y;
            if (room->tiles[y][x] == PUZZLE_TILE_TREE && tileX % 2 == 0 && tileY % 2 == 0)
                SetWallCell(tileX / RANDOM_DUNGEON_CELL_SIZE, tileY / RANDOM_DUNGEON_CELL_SIZE, wallTile);
        }
    }
}

static void AddPuzzleRoom(const struct RandomDungeonTheme *theme, u32 chunk, u32 index)
{
    struct PuzzleRoom *room = &sPuzzleRooms[sNumPuzzleRooms++];
    u32 savedRng = sRngState;

    memset(room, 0, sizeof(*room));
    room->chunk = chunk;
    room->index = index;
    SeedPuzzleRandom(chunk);
    if (theme->puzzleType == PUZZLE_TYPE_GATES)
        Gates_Generate(room, index == 0);
    else
        Cracked_Generate(room, index == 0);
    sRngState = savedRng;
}

// Picks the floor's puzzle rooms (never the one with the way in) and rebuilds them.
static void SetUpPuzzleRooms(const struct RandomDungeonTheme *theme, const struct FloorPlan *plan, u16 wallTile)
{
    u32 numChunks = sGridWidth * sGridHeight;
    u32 numSide, i, attempt;
    s32 x, y, entranceX, entranceY;
    u16 saved[16];

    sNumPuzzleRooms = 0;
    if (theme->puzzleType == PUZZLE_TYPE_NONE)
        return;
    if (plan->exit != plan->start && DungeonRandom() % 100 < RANDOM_DUNGEON_FULL_PUZZLE_CHANCE)
        AddPuzzleRoom(theme, plan->exit, 0);
    numSide = DungeonRandomRange(1, RANDOM_DUNGEON_MAX_PRIZES_PER_FLOOR);
    for (i = 0, attempt = 0; i < numSide && attempt < 20; attempt++)
    {
        u32 chunk = DungeonRandom() % numChunks;
        if (chunk == plan->start || chunk == plan->exit || IsPuzzleChunk(chunk))
            continue;
        AddPuzzleRoom(theme, chunk, 1 + i);
        i++;
    }
    if (sNumPuzzleRooms == 0)
        return;

    for (i = 0; i < sNumPuzzleRooms; i++)
        WritePuzzleRoomFrame(theme, plan, &sPuzzleRooms[i], wallTile);
    // Redraw the walls, keeping the way in (drawn over them already).
    entranceX = sEntranceX - theme->entranceMouthX;
    entranceY = sEntranceY - (theme->entranceHeight - 1);
    if (sEntranceX >= 0)
        for (y = 0; y < theme->entranceHeight; y++)
            for (x = 0; x < theme->entranceWidth; x++)
                saved[y * theme->entranceWidth + x] = *GetTile(entranceX + x, entranceY + y);
    theme->autotile(theme);
    if (sEntranceX >= 0)
        for (y = 0; y < theme->entranceHeight; y++)
            for (x = 0; x < theme->entranceWidth; x++)
                *GetTile(entranceX + x, entranceY + y) = saved[y * theme->entranceWidth + x];
}

static void PlacePuzzleStairs(const struct RandomDungeonTheme *theme, const struct PuzzleRoom *room)
{
    s32 x, y;

    GetBlockOrigin(room, &x, &y);
    theme->placeStairs(x + room->prizeX, y + room->prizeY);
}

// What a puzzle tile shows now: FALSE to leave it as drawn.
static bool32 GetPuzzleMetatile(const struct RandomDungeonTheme *theme, const struct PuzzleRoom *room, s32 x, s32 y,
                                bool32 playerHere, u16 *metatile, bool32 *blocked)
{
    const struct RandomDungeonPuzzleProgress *progress = &gSaveBlock3Ptr->randomDungeonPuzzle;
    bool32 active = (progress->chunk == room->chunk);
    bool32 solved = IsPuzzleSolved(room);
    bool32 forest = (theme->puzzleType == PUZZLE_TYPE_GATES);
    u8 tile = room->tiles[y][x];

    *blocked = FALSE;
    switch (tile)
    {
    case PUZZLE_TILE_OBSTACLE:
        if (forest)
            *metatile = METATILE_Forest_Bush;
        else
            *metatile = ((x * 7 + y * 3) & 2) ? METATILE_Cave_Rubble2 : METATILE_Cave_Rubble;
        *blocked = TRUE;
        return TRUE;
    case PUZZLE_TILE_CRACKED:
    {
        u32 i = GetInnerIndex(x, y);
        bool32 broken = !playerHere && (solved || (active && ((progress->visited[i / 32] >> (i % 32)) & 1)));
        *metatile = broken ? METATILE_Cave_CrackedFloor_Hole : METATILE_Cave_CrackedFloor;
        return TRUE;
    }
    case PUZZLE_TILE_GATE_A:
    case PUZZLE_TILE_GATE_B:
    {
        bool32 flipped = active && progress->gatesFlipped;
        bool32 raised = !solved && ((tile == PUZZLE_TILE_GATE_A) != flipped);
        *metatile = raised ? METATILE_Forest_ThornBush : METATILE_General_TallGrass;
        *blocked = raised;
        return TRUE;
    }
    case PUZZLE_TILE_SWITCH:
        *metatile = METATILE_Forest_Flowers;
        return TRUE;
    case PUZZLE_TILE_BARRIER:
        *metatile = solved ? METATILE_Cave_Floor : METATILE_Cave_Boulder;
        *blocked = !solved;
        return TRUE;
    default:
        return FALSE;
    }
}

// (playerX, playerY): the player's floor coordinates. Draws to the screen too
// if the map is already showing.
static void DrawPuzzleRoom(const struct RandomDungeonTheme *theme, const struct PuzzleRoom *room, s32 playerX, s32 playerY, bool32 onScreen)
{
    s32 originX, originY, x, y;

    GetBlockOrigin(room, &originX, &originY);
    for (y = 0; y < PUZZLE_BLOCK_SIZE; y++)
    {
        for (x = 0; x < PUZZLE_BLOCK_SIZE; x++)
        {
            u16 metatile, raw, *tile;
            bool32 blocked;

            if (!GetPuzzleMetatile(theme, room, x, y, (originX + x == playerX && originY + y == playerY), &metatile, &blocked))
                continue;
            tile = GetTile(originX + x, originY + y);
            raw = (*tile & ~(MAPGRID_METATILE_ID_MASK | MAPGRID_COLLISION_MASK)) | metatile | (blocked ? PACK_COLLISION(1) : 0);
            if (raw == *tile)
                continue;
            *tile = raw;
            // (The map isn't on screen when tests generate floors.)
            if (onScreen && gOverworldTilemapBuffer_Bg2 != NULL)
                CurrentMapDrawMetatileAt(originX + x + MAP_OFFSET, originY + y + MAP_OFFSET);
        }
    }
}

static void DrawPuzzleRooms(const struct RandomDungeonTheme *theme, bool32 onScreen)
{
    u32 i;

    for (i = 0; i < sNumPuzzleRooms; i++)
        DrawPuzzleRoom(theme, &sPuzzleRooms[i], gSaveBlock1Ptr->pos.x, gSaveBlock1Ptr->pos.y, onScreen);
}

// The ring tile the player can leave the cracked field by, next to (x, y) in the block.
static bool32 FindFieldOpening(const struct PuzzleRoom *room, s32 x, s32 y, s32 *outX, s32 *outY)
{
    u32 d;

    for (d = 0; d < 4; d++)
    {
        s32 nx = x + sPuzzleDirs[d][0], ny = y + sPuzzleDirs[d][1];
        if (nx >= 0 && ny >= 0 && nx < PUZZLE_BLOCK_SIZE && ny < PUZZLE_BLOCK_SIZE
         && !IsInnerTile(nx, ny) && room->tiles[ny][nx] == PUZZLE_TILE_FLOOR)
        {
            *outX = nx;
            *outY = ny;
            return TRUE;
        }
    }
    return FALSE;
}

static const u8 *Cracked_OnStep(const struct RandomDungeonTheme *theme, const struct PuzzleRoom *room, s32 x, s32 y, s32 playerX, s32 playerY)
{
    struct RandomDungeonPuzzleProgress *progress = &gSaveBlock3Ptr->randomDungeonPuzzle;
    u32 i = GetInnerIndex(x, y), count = 0, n;
    s32 originX, originY, openX, openY;

    if (IsPuzzleSolved(room) || ((progress->visited[i / 32] >> (i % 32)) & 1))
        return RandomDungeon_EventScript_PuzzleFall;

    GetBlockOrigin(room, &originX, &originY);
    for (n = 0; n < PUZZLE_INNER_SIZE * PUZZLE_INNER_SIZE; n++)
        count += (progress->visited[n / 32] >> (n % 32)) & 1;
    // The first step in: a fall puts the player back where they came in.
    if (count == 0 && FindFieldOpening(room, x, y, &openX, &openY))
    {
        progress->returnX = originX + openX;
        progress->returnY = originY + openY;
    }
    progress->visited[i / 32] |= 1u << (i % 32);
    if (count + 1 >= room->numCracked)
    {
        SetPuzzleSolved(room);
        DrawPuzzleRoom(theme, room, playerX, playerY, TRUE);
        return RandomDungeon_EventScript_CrackedFloorSolved;
    }
    DrawPuzzleRoom(theme, room, playerX, playerY, TRUE);
    return NULL;
}

// Called for every step on a floor with puzzles.
static const u8 *Puzzle_OnStep(const struct RandomDungeonTheme *theme, s32 playerX, s32 playerY)
{
    struct RandomDungeonPuzzleProgress *progress = &gSaveBlock3Ptr->randomDungeonPuzzle;
    u32 chunk = GetChunkAt(playerX, playerY);
    struct PuzzleRoom *room;
    s32 x, y;

    // Leaving a room puts an unsolved puzzle back as it was.
    if (progress->chunk != PUZZLE_NONE && progress->chunk != chunk)
    {
        room = GetPuzzleRoom(progress->chunk);
        ClearPuzzleProgress();
        if (room != NULL)
            DrawPuzzleRoom(theme, room, playerX, playerY, TRUE);
    }
    room = GetPuzzleRoom(chunk);
    if (room == NULL)
        return NULL;
    progress->chunk = chunk;
    GetBlockOrigin(room, &x, &y);
    x = playerX - x;
    y = playerY - y;
    if (x >= 0 && y >= 0 && x < PUZZLE_BLOCK_SIZE && y < PUZZLE_BLOCK_SIZE)
    {
        switch (room->tiles[y][x])
        {
        case PUZZLE_TILE_CRACKED:
            return Cracked_OnStep(theme, room, x, y, playerX, playerY);
        case PUZZLE_TILE_SWITCH:
            if (!IsPuzzleSolved(room))
            {
                progress->gatesFlipped ^= 1;
                PlaySE(SE_SWITCH);
            }
            break;
        case PUZZLE_TILE_GOAL:
            if (!IsPuzzleSolved(room))
            {
                SetPuzzleSolved(room);
                PlaySE(SE_SUCCESS);
            }
            break;
        }
    }
    // Stepping off cracked floor breaks it.
    DrawPuzzleRoom(theme, room, playerX, playerY, TRUE);
    return NULL;
}

// The prize of a side puzzle: half the time one of the dungeon's rarest finds
// (the items that never turn up on its first floor), otherwise one of its reward
// room's common prizes.
static void RollPuzzlePrize(const struct RandomDungeon *data, u16 *item, u8 *quantity)
{
    u32 i, total = 0, roll;

    for (i = 0; i < data->numItems; i++)
        if (data->items[i].weights[ITEM_TIER_FIRST_FLOOR] == 0)
            total += data->items[i].weights[ITEM_TIER_LAST_FLOOR];
    if (total > 0 && (DungeonRandom() & 1))
    {
        roll = DungeonRandom() % total;
        for (i = 0; i < data->numItems; i++)
        {
            if (data->items[i].weights[ITEM_TIER_FIRST_FLOOR] != 0)
                continue;
            if (roll < data->items[i].weights[ITEM_TIER_LAST_FLOOR])
            {
                *item = data->items[i].item;
                *quantity = 1;
                return;
            }
            roll -= data->items[i].weights[ITEM_TIER_LAST_FLOOR];
        }
    }
    total = 0;
    for (i = 0; i < data->numRewardItems; i++)
        if (data->rewardItems[i].tier == REWARD_TIER_COMMON)
            total += data->rewardItems[i].weight;
    roll = (total > 0) ? DungeonRandom() % total : 0;
    for (i = 0; i < data->numRewardItems; i++)
    {
        if (data->rewardItems[i].tier != REWARD_TIER_COMMON)
            continue;
        if (roll < data->rewardItems[i].weight)
        {
            *item = data->rewardItems[i].item;
            *quantity = data->rewardItems[i].quantity;
            return;
        }
        roll -= data->rewardItems[i].weight;
    }
    *item = ITEM_POTION;
    *quantity = 1;
}

static bool32 IsItemTaken(u32 slot)
{
    u32 taken = GetDungeonRecord(GetCurrentRandomDungeon())->itemsTaken;
    return (taken >> slot) & 1;
}

static u32 GetItemSlot(u32 floor, u32 index)
{
    return floor * RANDOM_DUNGEON_MAX_ITEMS_PER_FLOOR + index;
}

static bool32 IsObjectAt(s32 x, s32 y)
{
    u32 i;

    for (i = 0; i < sNumSpots; i++)
    {
        if (sSpotX[i] == x && sSpotY[i] == y)
            return TRUE;
    }
    return FALSE;
}

static void SetSpotCollision(bool32 blocked)
{
    u32 i;

    for (i = 0; i < sNumSpots; i++)
    {
        u16 *tile = GetTile(sSpotX[i], sSpotY[i]);
        if (blocked)
            *tile |= PACK_COLLISION(1);
        else
            *tile &= ~MAPGRID_COLLISION_MASK;
    }
}

// Tiles where nothing may be put: the way in, the way down, and in front of them.
static bool32 IsReservedTile(s32 x, s32 y)
{
    if (x == sEntranceX && (y == sEntranceY || y == sEntranceY + 1))
        return TRUE;
    if ((x == sStairsX || x == sStairsX + 1) && (y == sStairsY || y == sStairsY + 1))
        return TRUE;
    return FALSE;
}

// Finds an open tile for an object outside the start chunk (where possible)
// that doesn't cut the floor in two.
static bool32 FindObjectSpot(const struct FloorPlan *plan, s16 *outX, s16 *outY)
{
    u32 numChunks = sGridWidth * sGridHeight;
    u32 attempt;

    for (attempt = 0; attempt < 24; attempt++)
    {
        u32 chunk = DungeonRandom() % numChunks;
        s32 x, y;
        u16 *tile;
        bool32 connected;

        if ((chunk == plan->start && numChunks > 1) || IsPuzzleChunk(chunk))
            continue;
        x = (chunk % sGridWidth) * RANDOM_DUNGEON_CHUNK_SIZE + DungeonRandom() % RANDOM_DUNGEON_CHUNK_SIZE;
        y = (chunk / sGridWidth) * RANDOM_DUNGEON_CHUNK_SIZE + DungeonRandom() % RANDOM_DUNGEON_CHUNK_SIZE;
        if (!IsOpenTile(x, y) || IsReservedTile(x, y) || IsObjectAt(x, y))
            continue;

        // Objects block the way, so check the floor still holds together with
        // it (and every object so far) treated as a wall.
        tile = GetTile(x, y);
        *tile |= PACK_COLLISION(1);
        SetSpotCollision(TRUE);
        connected = IsFloorConnected(sStairsX, sStairsY + 1);
        SetSpotCollision(FALSE);
        *tile &= ~MAPGRID_COLLISION_MASK;
        if (connected && sNumSpots < MAX_OBJECT_SPOTS)
        {
            sSpotX[sNumSpots] = *outX = x;
            sSpotY[sNumSpots] = *outY = y;
            sNumSpots++;
            return TRUE;
        }
    }
    return FALSE;
}

static u32 PickWeighted(const u8 *weights, u32 count, u32 stride, u32 roll)
{
    u32 i, total = 0;

    for (i = 0; i < count; i++)
        total += weights[i * stride];
    if (total == 0)
        return 0;
    roll %= total;
    for (i = 0; i < count; i++)
    {
        if (roll < weights[i * stride])
            return i;
        roll -= weights[i * stride];
    }
    return 0;
}

static u32 GetItemTier(enum RandomDungeonId dungeon, u32 floor)
{
    u32 floorCount = RandomDungeon_GetFloorCount(dungeon, VarGet(VAR_RANDOM_DUNGEON_DAY));

    if (floor == 0)
        return ITEM_TIER_FIRST_FLOOR;
    if (floor + 1 >= floorCount)
        return ITEM_TIER_LAST_FLOOR;
    return ITEM_TIER_MIDDLE_FLOORS;
}

static bool32 IsPrizeTaken(u32 prize)
{
    return prize < 16 && ((GetDungeonRecord(GetCurrentRandomDungeon())->puzzlePrizesTaken >> prize) & 1);
}

// Each side puzzle's prize ball, in its vault.
static void PlacePuzzlePrizes(const struct RandomDungeon *data)
{
    u32 floor = VarGet(VAR_RANDOM_DUNGEON_FLOOR);
    u32 savedRng = sRngState;
    u32 i;

    for (i = 0; i < sNumPuzzleRooms; i++)
    {
        const struct PuzzleRoom *room = &sPuzzleRooms[i];
        u32 prize = floor * RANDOM_DUNGEON_MAX_PRIZES_PER_FLOOR + room->index - 1;
        struct ObjectEventTemplate *template;
        s32 x, y;
        u16 item;
        u8 quantity;

        if (room->index == 0 || IsPrizeTaken(prize))
            continue;
        SeedPuzzleRandom(room->chunk + 0x40);
        RollPuzzlePrize(data, &item, &quantity);
        GetBlockOrigin(room, &x, &y);
        template = &gSaveBlock1Ptr->objectEventTemplates[sNumObjects];
        template->localId = sNumObjects + 1;
        template->graphicsId = OBJ_EVENT_GFX_ITEM_BALL;
        template->kind = OBJ_KIND_NORMAL;
        template->x = x + room->prizeX;
        template->y = y + room->prizeY;
        template->elevation = 3;
        template->movementType = MOVEMENT_TYPE_FACE_DOWN;
        template->trainerType = TRAINER_TYPE_NONE;
        template->script = RandomDungeon_EventScript_ItemBall;
        template->flagId = FLAG_TEMP_11 + RANDOM_DUNGEON_MAX_ITEMS_PER_FLOOR + room->index - 1;
        sObjectItems[sNumObjects] = item;
        sObjectItemSlots[sNumObjects] = PRIZE_SLOT_START + prize;
        sObjectItemQuantities[sNumObjects] = quantity;
        sNumObjects++;
    }
    sRngState = savedRng;
}

static void PlaceItems(const struct RandomDungeon *data, const struct FloorPlan *plan)
{
    u32 floor = VarGet(VAR_RANDOM_DUNGEON_FLOOR);
    u32 count, tier, i;
    u32 savedRng = sRngState;

    // Working out the floor count reseeds the generator, so keep our place.
    tier = GetItemTier(data - sRandomDungeons, floor);
    sRngState = savedRng;
    count = DungeonRandomRange(data->minItemsPerFloor, data->maxItemsPerFloor);

    CpuFill32(0, gSaveBlock1Ptr->objectEventTemplates, sizeof(gSaveBlock1Ptr->objectEventTemplates));
    sNumObjects = 0;
    sBattleTrainer.party = NULL;
    sNumSpots = 0;
    if (count > RANDOM_DUNGEON_MAX_ITEMS_PER_FLOOR)
        count = RANDOM_DUNGEON_MAX_ITEMS_PER_FLOOR;
    for (i = 0; i < count; i++)
    {
        // Rolled whether or not the item was already taken, so the rest of the
        // floor stays the same once it's gone.
        u32 itemIndex = PickWeighted(&data->items[0].weights[tier], data->numItems, sizeof(struct RandomDungeonItem), DungeonRandom());
        struct ObjectEventTemplate *template;
        s16 x, y;

        if (!FindObjectSpot(plan, &x, &y) || IsItemTaken(GetItemSlot(floor, i)))
            continue;
        template = &gSaveBlock1Ptr->objectEventTemplates[sNumObjects];
        template->localId = sNumObjects + 1;
        template->graphicsId = OBJ_EVENT_GFX_ITEM_BALL;
        template->kind = OBJ_KIND_NORMAL;
        template->x = x;
        template->y = y;
        template->elevation = 3;
        template->movementType = MOVEMENT_TYPE_FACE_DOWN;
        template->trainerType = TRAINER_TYPE_NONE;
        template->script = RandomDungeon_EventScript_ItemBall;
        // Picking it up sets this flag, which keeps it hidden for the rest of
        // the visit (it's tied to the item's place in the floor's list, not to
        // the object, so it still fits after reloading with items missing).
        template->flagId = FLAG_TEMP_11 + i;
        sObjectItems[sNumObjects] = data->items[itemIndex].item;
        sObjectItemSlots[sNumObjects] = GetItemSlot(floor, i);
        sObjectItemQuantities[sNumObjects] = 1;
        sNumObjects++;
    }
    PlacePuzzlePrizes(data);
}

u32 RandomDungeon_GetObjectEventCount(void)
{
    return sNumObjects;
}

// Sets up STD_FIND_ITEM for the item ball the player just talked to.
void RandomDungeon_SetItemFromLastTalked(void)
{
    u32 index = gSpecialVar_LastTalked - 1;

    gSpecialVar_0x8000 = (index < sNumObjects) ? sObjectItems[index] : ITEM_NONE;
    gSpecialVar_0x8001 = (index < sNumObjects) ? sObjectItemQuantities[index] : 1;
}

// The item stays gone for the rest of the day, even on a new run.
void RandomDungeon_MarkItemTaken(void)
{
    u32 index = gSpecialVar_LastTalked - 1;
    u32 slot;

    if (index >= sNumObjects)
        return;
    slot = sObjectItemSlots[index];
    if (slot < PRIZE_SLOT_START)
        GetDungeonRecord(GetCurrentRandomDungeon())->itemsTaken |= 1u << slot;
    else if (slot - PRIZE_SLOT_START < 16)
        GetDungeonRecord(GetCurrentRandomDungeon())->puzzlePrizesTaken |= 1u << (slot - PRIZE_SLOT_START);
}

// ---------------------------------------------------------------------------
// Evolution levels: nothing in a dungeon appears below the level it evolves at.
// ---------------------------------------------------------------------------

// Each species' pre-evolution and the level that evolution needs, found in one
// pass over the species table (GetSpeciesPreEvolution scans it every call).
struct EvoLookup
{
    u16 *preEvolution;
    u8 *evoLevel;
};

static u32 GetEvolutionLevel(const struct Evolution *evolution)
{
    u32 i, level = 0;
    bool32 hasMinLevel = FALSE;

    if (evolution->method == EVO_LEVEL)
        level = evolution->param;
    for (i = 0; evolution->params != NULL && evolution->params[i].condition != CONDITIONS_END; i++)
    {
        if (evolution->params[i].condition == IF_MIN_LEVEL)
        {
            level = max(level, (u32)evolution->params[i].arg1);
            hasMinLevel = TRUE;
        }
    }
    if (evolution->method == EVO_ITEM && !hasMinLevel)
        level = RANDOM_DUNGEON_STONE_EVO_LEVEL;
    return level;
}

static void BuildEvoLookup(struct EvoLookup *lookup)
{
    u32 i, j;

    lookup->preEvolution = AllocZeroed(NUM_SPECIES * sizeof(u16));
    lookup->evoLevel = AllocZeroed(NUM_SPECIES);
    if (lookup->preEvolution == NULL || lookup->evoLevel == NULL)
        return;
    for (i = SPECIES_BULBASAUR; i < NUM_SPECIES; i++)
    {
        const struct Evolution *evolutions;

        if (!IsSpeciesEnabled(i))
            continue;
        evolutions = GetSpeciesEvolutions(i);
        for (j = 0; evolutions != NULL && evolutions[j].method != EVOLUTIONS_END; j++)
        {
            u32 target = evolutions[j].targetSpecies;

            // The first way of evolving into a species is the one that counts.
            if (target < NUM_SPECIES && lookup->preEvolution[target] == SPECIES_NONE)
            {
                lookup->preEvolution[target] = i;
                lookup->evoLevel[target] = GetEvolutionLevel(&evolutions[j]);
            }
        }
    }
}

static void FreeEvoLookup(struct EvoLookup *lookup)
{
    TRY_FREE_AND_SET_NULL(lookup->preEvolution);
    TRY_FREE_AND_SET_NULL(lookup->evoLevel);
}

// The lowest level a species can be met at: that of its own evolution and of
// every one before it (Raichu needs Lv. 20, even though Pikachu needs none).
static u32 GetSpeciesMinLevel(const struct EvoLookup *lookup, u32 species)
{
    u32 level = 0, depth;

    if (lookup->preEvolution == NULL || lookup->evoLevel == NULL)
        return 0;
    for (depth = 0; depth < 4 && species < NUM_SPECIES && lookup->preEvolution[species] != SPECIES_NONE; depth++)
    {
        level = max(level, (u32)lookup->evoLevel[species]);
        species = lookup->preEvolution[species];
    }
    return level;
}

// A Pokémon too low-level for its species becomes the stage it would still be.
static u32 DevolveToLevel(const struct EvoLookup *lookup, u32 species, u32 level)
{
    u32 depth;

    for (depth = 0; depth < 4 && GetSpeciesMinLevel(lookup, species) > level; depth++)
        species = lookup->preEvolution[species];
    return species;
}

static s32 GetPartyMaxLevel(void)
{
    u32 i, partyMax = 1;

    for (i = 0; i < PARTY_SIZE; i++)
    {
        u32 species = GetMonData(&gParties[B_TRAINER_PLAYER][i], MON_DATA_SPECIES_OR_EGG);
        if (species != SPECIES_NONE && species != SPECIES_EGG)
            partyMax = max(partyMax, GetMonData(&gParties[B_TRAINER_PLAYER][i], MON_DATA_LEVEL));
    }
    return partyMax;
}

static u32 ClampDungeonLevel(const struct RandomDungeon *data, s32 level)
{
    return min(max(level, (s32)data->minLevel), (s32)data->maxLevel);
}

// The level of a wild Pokémon here: around the party's strongest, higher on
// deeper floors, within the dungeon's range.
static u32 GetWildLevel(const struct RandomDungeon *data)
{
    return ClampDungeonLevel(data, GetPartyMaxLevel() - 3 + VarGet(VAR_RANDOM_DUNGEON_FLOOR) + Random() % 3);
}

// ---------------------------------------------------------------------------
// Trainers
// ---------------------------------------------------------------------------

static bool32 IsTrainerSlotBeaten(u32 slot)
{
    u32 beaten = GetDungeonRecord(GetCurrentRandomDungeon())->trainersBeaten;
    return (beaten >> slot) & 1;
}

static void PlaceTrainers(const struct RandomDungeon *data, const struct FloorPlan *plan)
{
    static const u8 sFacingTypes[] = {MOVEMENT_TYPE_LOOK_AROUND, MOVEMENT_TYPE_FACE_DOWN_AND_UP, MOVEMENT_TYPE_FACE_LEFT_AND_RIGHT};
    u32 floor = VarGet(VAR_RANDOM_DUNGEON_FLOOR);
    u32 count, i, j;
    u8 picked[RANDOM_DUNGEON_MAX_TRAINERS_PER_FLOOR];

    sNumItemObjects = sNumObjects;
    if (data->numTrainers == 0)
        return;
    count = DungeonRandomRange(data->minTrainersPerFloor, data->maxTrainersPerFloor);
    count = min(count, min((u32)RANDOM_DUNGEON_MAX_TRAINERS_PER_FLOOR, (u32)data->numTrainers));
    for (i = 0; i < count; i++)
    {
        struct ObjectEventTemplate *template;
        u32 index;
        s16 x, y;

        // No two the same on one floor.
        do
        {
            index = DungeonRandom() % data->numTrainers;
            for (j = 0; j < i && picked[j] != index; j++)
                ;
        } while (j < i);
        picked[i] = index;

        if (!FindObjectSpot(plan, &x, &y))
            continue;
        template = &gSaveBlock1Ptr->objectEventTemplates[sNumObjects];
        template->localId = sNumObjects + 1;
        template->graphicsId = data->trainers[index].graphicsId;
        template->kind = OBJ_KIND_NORMAL;
        template->x = x;
        template->y = y;
        template->elevation = 3;
        template->movementType = sFacingTypes[DungeonRandom() % ARRAY_COUNT(sFacingTypes)];
        template->trainerType = TRAINER_TYPE_NORMAL;
        template->trainerRange_berryTreeId = 3;
        template->script = data->trainerScript;
        sObjectTrainers[sNumObjects - sNumItemObjects] = data->trainers[index].poolId;
        sObjectTrainerSlots[sNumObjects - sNumItemObjects] = floor * RANDOM_DUNGEON_MAX_TRAINERS_PER_FLOOR + i;
        sNumObjects++;
    }
}

// Which of this floor's trainers an object is, or -1 if it isn't one.
static s32 GetTrainerIndexOfObject(u32 objectEventId)
{
    s32 index;

    if (objectEventId >= OBJECT_EVENTS_COUNT)
        return -1;
    index = (s32)gObjectEvents[objectEventId].localId - 1 - sNumItemObjects;
    if (index < 0 || index >= sNumObjects - sNumItemObjects)
        return -1;
    return index;
}

bool32 IsRandomDungeonTrainer(u32 trainerId)
{
    return trainerId == TRAINER_RANDOM_DUNGEON;
}

bool32 RandomDungeon_IsTrainerBeaten(u32 objectEventId)
{
    s32 index = GetTrainerIndexOfObject(objectEventId);

    return index >= 0 && IsTrainerSlotBeaten(sObjectTrainerSlots[index]);
}

// The trainer the player is facing (gSelectedObjectEvent, set both when talking to
// them and when they spot the player), with their strongest Pokémon a level above
// the wild ones here and the rest keeping their gap below it.
const struct Trainer *GetRandomDungeonTrainer(void)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();
    s32 index = GetTrainerIndexOfObject(gSelectedObjectEvent);
    const struct Trainer *base;
    struct EvoLookup lookup;
    u32 i, topLevel = 1;
    s32 target;

    if (dungeon == RANDOM_DUNGEON_NONE || index < 0)
        return &sDungeonTrainerPool[DIFFICULTY_NORMAL][0];

    // Keep the team fixed once the battle is on, even if the player's
    // Pokémon level up during it.
    if (gMain.inBattle && sBattleTrainer.party == sBattleTrainerParty && sBattleTrainerSlot == sObjectTrainerSlots[index])
        return &sBattleTrainer;

    base = &sDungeonTrainerPool[DIFFICULTY_NORMAL][sObjectTrainers[index]];
    sBattleTrainer = *base;
    sBattleTrainerSlot = sObjectTrainerSlots[index];
    for (i = 0; i < base->partySize; i++)
        topLevel = max(topLevel, base->party[i].lvl);
    target = ClampDungeonLevel(&sRandomDungeons[dungeon], GetPartyMaxLevel() - 1 + VarGet(VAR_RANDOM_DUNGEON_FLOOR));
    BuildEvoLookup(&lookup);
    for (i = 0; i < base->partySize && i < PARTY_SIZE; i++)
    {
        sBattleTrainerParty[i] = base->party[i];
        sBattleTrainerParty[i].lvl = max(2, target - (s32)(topLevel - base->party[i].lvl));
        sBattleTrainerParty[i].species = DevolveToLevel(&lookup, base->party[i].species, sBattleTrainerParty[i].lvl);
    }
    FreeEvoLookup(&lookup);
    sBattleTrainer.party = sBattleTrainerParty;
    return &sBattleTrainer;
}

// Beaten trainers stay beaten for the rest of the day, even on a new run.
void RandomDungeon_MarkTrainerBeaten(void)
{
    u32 slot = sBattleTrainerSlot;

    sBattleTrainer.party = NULL;
    if (slot < 32)
        GetDungeonRecord(GetCurrentRandomDungeon())->trainersBeaten |= 1u << slot;
}

u32 RandomDungeon_GetEncounterRate(void)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();
    s16 x, y;

    if (dungeon == RANDOM_DUNGEON_NONE || sRandomDungeons[dungeon].numWildMons == 0)
        return 0;
    // Puzzle rooms are left in peace.
    PlayerGetDestCoords(&x, &y);
    if (IsPuzzleChunk(GetChunkAt(x - MAP_OFFSET, y - MAP_OFFSET)))
        return 0;
    return sRandomDungeons[dungeon].encounterRate;
}

bool32 RandomDungeon_ChooseWildMon(u16 *species, u8 *level)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();
    const struct RandomDungeon *data;
    struct EvoLookup lookup;
    u32 i, total = 0, floor = VarGet(VAR_RANDOM_DUNGEON_FLOOR), roll;
    u8 allowed[64];

    if (dungeon == RANDOM_DUNGEON_NONE || sRandomDungeons[dungeon].numWildMons == 0)
        return FALSE;
    data = &sRandomDungeons[dungeon];
    *level = GetWildLevel(data);

    BuildEvoLookup(&lookup);
    for (i = 0; i < data->numWildMons && i < ARRAY_COUNT(allowed); i++)
    {
        allowed[i] = (data->wildMons[i].minFloor <= floor
                   && GetSpeciesMinLevel(&lookup, data->wildMons[i].species) <= *level);
        if (allowed[i])
            total += data->wildMons[i].weight;
    }
    FreeEvoLookup(&lookup);
    if (total == 0)
        return FALSE;

    roll = Random() % total;
    for (i = 0; i < data->numWildMons; i++)
    {
        if (!allowed[i])
            continue;
        if (roll < data->wildMons[i].weight)
            break;
        roll -= data->wildMons[i].weight;
    }
    *species = data->wildMons[i].species;
    return TRUE;
}

// In front of the way in, or of the way down when coming back up.
static void PlacePlayer(void)
{
    if (sPuzzleArrive)
    {
        // Fell through cracked floor: back where the player walked onto it.
        gSaveBlock1Ptr->pos.x = sPuzzleArriveX;
        gSaveBlock1Ptr->pos.y = sPuzzleArriveY;
        sPuzzleArrive = FALSE;
    }
    else if (sArriveAtExit)
    {
        gSaveBlock1Ptr->pos.x = sStairsX;
        gSaveBlock1Ptr->pos.y = sStairsY + 1;
    }
    else if (sEntranceX >= 0)
    {
        gSaveBlock1Ptr->pos.x = sEntranceX;
        gSaveBlock1Ptr->pos.y = sEntranceY + 1;
    }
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
    PlaceEntrance(theme, &plan);
    FindExitChunk(&plan);
    SetUpPuzzleRooms(theme, &plan, wallTile);
    if (IsPuzzleChunk(plan.exit))
        PlacePuzzleStairs(theme, GetPuzzleRoom(plan.exit));
    else
        PlaceStairs(theme, plan.exit);
    PlaceItems(data, &plan);
    PlaceTrainers(data, &plan);
    if (!fromSave)
    {
        // A new arrival starts every puzzle afresh.
        ClearPuzzleProgress();
        PlacePlayer();
    }
    DrawPuzzleRooms(theme, FALSE);
    RunOnLoadMapScript();
}

const u8 *RandomDungeon_GetInteractionScript(struct MapPosition *position)
{
    s32 x = position->x - MAP_OFFSET, y = position->y - MAP_OFFSET;
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();

    if (dungeon == RANDOM_DUNGEON_NONE || sRandomDungeons[dungeon].theme->stairsOnFloor)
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

void RandomDungeon_GetEntrancePosition(s16 *x, s16 *y)
{
    *x = sEntranceX;
    *y = sEntranceY;
}

void RandomDungeon_SetArriveAtExit(bool32 arriveAtExit)
{
    sArriveAtExit = arriveAtExit;
}

// Walking into the mouth of the way in.
const u8 *RandomDungeon_GetStepScript(struct MapPosition *position)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();
    const u8 *script;

    if (dungeon == RANDOM_DUNGEON_NONE)
        return NULL;
    script = Puzzle_OnStep(sRandomDungeons[dungeon].theme, position->x - MAP_OFFSET, position->y - MAP_OFFSET);
    if (script != NULL)
        return script;
    if (position->x - MAP_OFFSET == sEntranceX && position->y - MAP_OFFSET == sEntranceY)
        return sRandomDungeons[dungeon].entranceScript;
    if (sRandomDungeons[dungeon].theme->stairsOnFloor
     && position->x - MAP_OFFSET == sStairsX && position->y - MAP_OFFSET == sStairsY)
        return sRandomDungeons[dungeon].stairsScript;
    return NULL;
}

bool32 RandomDungeon_CanDig(void)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();

    return dungeon == RANDOM_DUNGEON_NONE || sRandomDungeons[dungeon].allowDig;
}

void RandomDungeon_IsFirstFloor(void)
{
    gSpecialVar_Result = (VarGet(VAR_RANDOM_DUNGEON_FLOOR) == 0);
}

static void LeaveDungeon(const struct RandomDungeon *data)
{
    VarSet(VAR_RANDOM_DUNGEON_FLOOR, 0);
    SetWarpDestination(data->entranceMapGroup, data->entranceMapNum, WARP_ID_NONE, data->exitX, data->exitY);
}

// Back up a floor (arriving at its way down), or out of the dungeon from the first.
void RandomDungeon_GoBack(void)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();
    const struct RandomDungeon *data;
    u32 floor;

    if (dungeon == RANDOM_DUNGEON_NONE)
        return;
    data = &sRandomDungeons[dungeon];
    floor = VarGet(VAR_RANDOM_DUNGEON_FLOOR);
    if (floor == 0)
    {
        LeaveDungeon(data);
    }
    else
    {
        VarSet(VAR_RANDOM_DUNGEON_FLOOR, floor - 1);
        sArriveAtExit = TRUE;
        SetWarpDestination(data->mapGroup, data->mapNum, WARP_ID_NONE, 0, 0);
    }
    DoWarp();
    ResetInitialPlayerAvatarState();
}

void RandomDungeon_IsLastFloor(void)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();

    gSpecialVar_Result = (dungeon != RANDOM_DUNGEON_NONE
        && VarGet(VAR_RANDOM_DUNGEON_FLOOR) + 1 >= RandomDungeon_GetFloorCount(dungeon, VarGet(VAR_RANDOM_DUNGEON_DAY)));
}

// Go down a floor, or to the reward room from the last one.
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
        // The last floor leads to the reward room.
        SetWarpDestination(data->rewardMapGroup, data->rewardMapNum, WARP_ID_NONE, data->rewardX, data->rewardY);
    }
    else
    {
        VarSet(VAR_RANDOM_DUNGEON_FLOOR, floor);
        sArriveAtExit = FALSE;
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
            // Items picked up stay gone and beaten trainers stay beaten all day,
            // so leaving and coming back in can't be used to farm them.
            // Each dungeon keeps its own record, so one doesn't affect another.
            struct RandomDungeonRecord *record = GetDungeonRecord(i);

            if (record->day != (u16)RtcGetLocalDayCount())
            {
                memset(record, 0, sizeof(*record));
                record->day = RtcGetLocalDayCount();
            }
            VarSet(VAR_RANDOM_DUNGEON_DAY, RtcGetLocalDayCount());
            VarSet(VAR_RANDOM_DUNGEON_FLOOR, 0);
            sArriveAtExit = FALSE;
            // An Escape Rope (or Dig) brings the player back out in front of the entrance.
            // The warp from before is put back once the player is out (RandomDungeon_OnMapLoad),
            // or an Escape Rope used later would lead back to the dungeon.
            if (!gSaveBlock3Ptr->randomDungeonEscapeWarpSaved)
            {
                gSaveBlock3Ptr->randomDungeonSavedEscapeWarp = gSaveBlock1Ptr->escapeWarp;
                gSaveBlock3Ptr->randomDungeonEscapeWarpSaved = TRUE;
            }
            SetEscapeWarp(data->entranceMapGroup, data->entranceMapNum, WARP_ID_NONE, data->exitX, data->exitY);
            // The floor generator moves the player to the start of the floor.
            SetWarpDestination(data->mapGroup, data->mapNum, WARP_ID_NONE, 0, 0);
            DoWarp();
            ResetInitialPlayerAvatarState();
            return;
        }
    }
}

// ---------------------------------------------------------------------------
// Reward room: the end of the dungeon, a fixed map with one prize, an item or a
// Pokémon. The prize is the same all day; it can be claimed once a day, but a
// Pokémon that's knocked out or run from comes back when the dungeon is cleared again.
// ---------------------------------------------------------------------------

//                                          Common  Uncommon  Rare  Very rare
static const u8 sRewardTierWeights[REWARD_TIER_COUNT]    = {55, 30, 12, 3};
// Each floor past the dungeon's fewest moves the odds this way.
static const s8 sRewardTierPerFloor[REWARD_TIER_COUNT]   = {-10, 4, 4, 2};

static enum RandomDungeonId GetRewardRoomDungeon(void)
{
    u32 i;

    for (i = 0; i < RANDOM_DUNGEON_COUNT; i++)
    {
        if (gSaveBlock1Ptr->location.mapGroup == sRandomDungeons[i].rewardMapGroup
         && gSaveBlock1Ptr->location.mapNum == sRandomDungeons[i].rewardMapNum)
            return i;
    }
    return RANDOM_DUNGEON_NONE;
}

static bool32 IsRewardClaimed(enum RandomDungeonId dungeon)
{
    return GetDungeonRecord(dungeon)->rewardClaimed;
}

static void SeedReward(enum RandomDungeonId dungeon)
{
    sRngState = GetDungeonSeed(dungeon, VarGet(VAR_RANDOM_DUNGEON_DAY), 0xFFFE);
}

static u32 RollRewardTier(enum RandomDungeonId dungeon)
{
    const struct RandomDungeon *data = &sRandomDungeons[dungeon];
    u32 rngState = sRngState;
    u32 extraFloors = RandomDungeon_GetFloorCount(dungeon, VarGet(VAR_RANDOM_DUNGEON_DAY)) - data->minFloors;
    u8 weights[REWARD_TIER_COUNT];
    u32 i;

    sRngState = rngState; // GetFloorCount reseeds.
    for (i = 0; i < REWARD_TIER_COUNT; i++)
        weights[i] = max(0, (s32)sRewardTierWeights[i] + sRewardTierPerFloor[i] * (s32)extraFloors);
    return PickWeighted(weights, REWARD_TIER_COUNT, 1, DungeonRandom());
}

// The reward Pokémon's level: a little above the trainers', within the dungeon's range.
static u32 GetRewardMonLevel(const struct RandomDungeon *data, enum RandomDungeonId dungeon)
{
    u32 rngState = sRngState;
    u32 floors = RandomDungeon_GetFloorCount(dungeon, VarGet(VAR_RANDOM_DUNGEON_DAY));

    sRngState = rngState;
    return ClampDungeonLevel(data, GetPartyMaxLevel() + 1 + (s32)floors - 1);
}

// Picks one of the tier's Pokémon that can appear at this level; if none can,
// tries the tiers below it, then those above it.
static u32 PickRewardMon(const struct RandomDungeon *data, const struct EvoLookup *lookup, u32 tier, u32 level)
{
    u32 order[REWARD_TIER_COUNT], numOrder = 0, i, n;
    s32 t;

    for (t = tier; t >= 0; t--)
        order[numOrder++] = t;
    for (t = tier + 1; t < REWARD_TIER_COUNT; t++)
        order[numOrder++] = t;
    for (n = 0; n < numOrder; n++)
    {
        u32 count = 0, pick;

        for (i = 0; i < data->numRewardMons; i++)
        {
            // The very rare tier is any of them, shiny.
            if ((order[n] == REWARD_TIER_VERY_RARE || data->rewardMons[i].tier == order[n])
             && GetSpeciesMinLevel(lookup, data->rewardMons[i].species) <= level)
                count++;
        }
        if (count == 0)
            continue;
        pick = DungeonRandom() % count;
        for (i = 0; i < data->numRewardMons; i++)
        {
            if ((order[n] == REWARD_TIER_VERY_RARE || data->rewardMons[i].tier == order[n])
             && GetSpeciesMinLevel(lookup, data->rewardMons[i].species) <= level
             && pick-- == 0)
                return data->rewardMons[i].species;
        }
    }
    return SPECIES_NONE;
}

static const struct RandomDungeonRewardItem *PickRewardItem(const struct RandomDungeon *data, u32 tier)
{
    u32 i, total = 0, roll;

    for (i = 0; i < data->numRewardItems; i++)
    {
        if (data->rewardItems[i].tier == tier)
            total += data->rewardItems[i].weight;
    }
    if (total == 0)
        return &data->rewardItems[0];
    roll = DungeonRandom() % total;
    for (i = 0; i < data->numRewardItems; i++)
    {
        if (data->rewardItems[i].tier != tier)
            continue;
        if (roll < data->rewardItems[i].weight)
            return &data->rewardItems[i];
        roll -= data->rewardItems[i].weight;
    }
    return &data->rewardItems[0];
}

// Whether today's prize is a Pokémon, and which tier it's from.
static bool32 RollReward(enum RandomDungeonId dungeon, u32 *tier)
{
    bool32 isMon;

    SeedReward(dungeon);
    isMon = (DungeonRandom() % 100 < RANDOM_DUNGEON_REWARD_MON_CHANCE && sRandomDungeons[dungeon].numRewardMons > 0);
    *tier = RollRewardTier(dungeon);
    return isMon;
}

// The reward room's on-transition script: shows today's prize unless it's been
// claimed (FLAG_TEMP_1 hides the item ball, FLAG_TEMP_2 the Pokémon; FLAG_TEMP_3
// is set once the Pokémon has been battled on this visit).
void RandomDungeon_SetupRewardRoom(void)
{
    enum RandomDungeonId dungeon = GetRewardRoomDungeon();
    const struct RandomDungeon *data;
    struct EvoLookup lookup;
    u32 tier, species = SPECIES_NONE, level;

    FlagSet(FLAG_TEMP_1);
    FlagSet(FLAG_TEMP_2);
    if (dungeon == RANDOM_DUNGEON_NONE || IsRewardClaimed(dungeon))
        return;
    data = &sRandomDungeons[dungeon];

    if (!RollReward(dungeon, &tier))
    {
        FlagClear(FLAG_TEMP_1);
        return;
    }
    level = GetRewardMonLevel(data, dungeon);
    BuildEvoLookup(&lookup);
    species = PickRewardMon(data, &lookup, tier, level);
    FreeEvoLookup(&lookup);
    if (species == SPECIES_NONE)
    {
        FlagClear(FLAG_TEMP_1);
        return;
    }
    // The room's scripts read these (VAR_TEMP_4: shiny).
    VarSet(VAR_TEMP_2, species);
    VarSet(VAR_TEMP_3, level);
    VarSet(VAR_TEMP_4, tier == REWARD_TIER_VERY_RARE);
    VarSet(VAR_OBJ_GFX_ID_0, species + OBJ_EVENT_MON + (tier == REWARD_TIER_VERY_RARE ? OBJ_EVENT_MON_SHINY : 0));
    if (!FlagGet(FLAG_TEMP_3))
        FlagClear(FLAG_TEMP_2);
}

// Puts today's reward item in VAR_0x8000 and its quantity in VAR_0x8001.
void RandomDungeon_SetRewardItem(void)
{
    enum RandomDungeonId dungeon = GetRewardRoomDungeon();
    const struct RandomDungeonRewardItem *reward;
    u32 tier;

    gSpecialVar_0x8000 = ITEM_NONE;
    gSpecialVar_0x8001 = 0;
    if (dungeon == RANDOM_DUNGEON_NONE)
        return;
    RollReward(dungeon, &tier);
    reward = PickRewardItem(&sRandomDungeons[dungeon], tier);
    gSpecialVar_0x8000 = reward->item;
    gSpecialVar_0x8001 = reward->quantity;
}

// Replaces the placeholder from the script's setwildbattle with the reward Pokémon.
void RandomDungeon_CreateRewardMon(void)
{
    CreateScriptedWildMon(VarGet(VAR_TEMP_2), VarGet(VAR_TEMP_3), ITEM_NONE);
    if (VarGet(VAR_TEMP_4))
    {
        bool32 shiny = TRUE;
        SetMonData(&gParties[B_TRAINER_OPPONENT_A][0], MON_DATA_IS_SHINY, &shiny);
    }
}

void RandomDungeon_MarkRewardClaimed(void)
{
    enum RandomDungeonId dungeon = GetRewardRoomDungeon();

    if (dungeon != RANDOM_DUNGEON_NONE)
        GetDungeonRecord(dungeon)->rewardClaimed = TRUE;
}

// The way out of the reward room, back to where the dungeon was entered.
void RandomDungeon_LeaveRewardRoom(void)
{
    enum RandomDungeonId dungeon = GetRewardRoomDungeon();

    if (dungeon == RANDOM_DUNGEON_NONE)
        return;
    LeaveDungeon(&sRandomDungeons[dungeon]);
    DoWarp();
    ResetInitialPlayerAvatarState();
}

// The script the current dungeon's trainers run (and the sight check reads).
const u8 *RandomDungeon_GetTrainerScript(void)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();

    if (dungeon == RANDOM_DUNGEON_NONE)
        return RandomDungeon_EventScript_Trainer;
    return sRandomDungeons[dungeon].trainerScript;
}

// Called on every map load. Once the player is out of the dungeon and its reward
// room (by its exit, an Escape Rope, Dig or whiting out), the Escape Rope leads
// where it did before they went in.
void RandomDungeon_OnMapLoad(void)
{
    if (!gSaveBlock3Ptr->randomDungeonEscapeWarpSaved || InRandomDungeon() || GetRewardRoomDungeon() != RANDOM_DUNGEON_NONE)
        return;
    gSaveBlock1Ptr->escapeWarp = gSaveBlock3Ptr->randomDungeonSavedEscapeWarp;
    gSaveBlock3Ptr->randomDungeonEscapeWarpSaved = FALSE;
}

// Falling through cracked floor: back to where the player walked onto it, with
// the puzzle put back as it was (unless it's solved). The floor is reloaded.
void RandomDungeon_FallThroughFloor(void)
{
    struct RandomDungeonPuzzleProgress *progress = &gSaveBlock3Ptr->randomDungeonPuzzle;
    s16 playerX, playerY;
    s32 x = progress->returnX, y = progress->returnY;

    PlayerGetDestCoords(&playerX, &playerY);
    if (x == 0 && y == 0)
    {
        // Not known (the puzzle was solved earlier): the nearest opening of the field.
        const struct PuzzleRoom *room = GetPuzzleRoom(GetChunkAt(playerX - MAP_OFFSET, playerY - MAP_OFFSET));
        s32 originX, originY, bx, by, bestDist = 0x7FFF;

        x = playerX - MAP_OFFSET;
        y = playerY - MAP_OFFSET;
        if (room != NULL)
        {
            GetBlockOrigin(room, &originX, &originY);
            for (by = 0; by < PUZZLE_BLOCK_SIZE; by++)
            {
                for (bx = 0; bx < PUZZLE_BLOCK_SIZE; bx++)
                {
                    s32 openX, openY, dist;
                    if (room->tiles[by][bx] != PUZZLE_TILE_CRACKED || !FindFieldOpening(room, bx, by, &openX, &openY))
                        continue;
                    dist = abs(originX + openX - (playerX - MAP_OFFSET)) + abs(originY + openY - (playerY - MAP_OFFSET));
                    if (dist < bestDist)
                    {
                        bestDist = dist;
                        x = originX + openX;
                        y = originY + openY;
                    }
                }
            }
        }
    }
    sPuzzleArrive = TRUE;
    sPuzzleArriveX = x;
    sPuzzleArriveY = y;
    SetWarpDestination(gSaveBlock1Ptr->location.mapGroup, gSaveBlock1Ptr->location.mapNum, WARP_ID_NONE, x, y);
    DoWarp();
    ResetInitialPlayerAvatarState();
}

// For tests: the floor's puzzle rooms.
u32 RandomDungeon_GetPuzzleCount(void)
{
    return sNumPuzzleRooms;
}

// The puzzle's block (its top-left tile and size), and whether it's the full puzzle.
void RandomDungeon_GetPuzzleBlock(u32 i, s16 *x, s16 *y, bool32 *full)
{
    s32 originX, originY;

    GetBlockOrigin(&sPuzzleRooms[i], &originX, &originY);
    *x = originX;
    *y = originY;
    *full = (sPuzzleRooms[i].index == 0);
}

bool32 RandomDungeon_IsPuzzleChunkAt(s16 x, s16 y)
{
    return IsPuzzleChunk(GetChunkAt(x, y));
}

// Whether every gate puzzle on the floor can be solved and never shuts the player in.
bool32 RandomDungeon_CheckGatePuzzles(u32 *fewestPresses)
{
    u32 i;

    *fewestPresses = 0xFF;
    for (i = 0; i < sNumPuzzleRooms; i++)
    {
        const struct PuzzleRoom *room = &sPuzzleRooms[i];
        s32 x, y, presses = -1;
        bool32 canLeave = FALSE;
        u8 dist[GATE_NODES];

        // The opening is the ring tile that's open and leads inside.
        for (y = 0; y < PUZZLE_BLOCK_SIZE && presses < 0; y++)
        {
            for (x = 0; x < PUZZLE_BLOCK_SIZE && presses < 0; x++)
            {
                if (IsInnerTile(x, y) || room->tiles[y][x] != PUZZLE_TILE_FLOOR)
                    continue;
                if (y == 0 && (room->tiles[1][x] == PUZZLE_TILE_TREE))
                    continue;
                presses = Gates_Solve(room, x, y, dist);
                canLeave = Gates_CanAlwaysLeave(room, x, y, dist);
            }
        }
        if (presses < 0 || !canLeave)
            return FALSE;
        *fewestPresses = min(*fewestPresses, (u32)presses);
    }
    return TRUE;
}
