#include "global.h"
#include "data.h"
#include "constants/moves.h"
#include "constants/battle_ai.h"
#include "constants/abilities.h"
#include "trainer_pools.h"
#include "battle.h"
#include "event_data.h"
#include "event_scripts.h"
#include "event_object_movement.h"
#include "field_camera.h"
#include "field_move.h"
#include "item.h"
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
#include "palette.h"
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
    // Optional: the metatile to draw for an object (a crate, a barrier post, a
    // ladder…) at (x, y), drawn over that tile's floor so its shading stays.
    u16 (*objectOnFloor)(s32 x, s32 y, u16 metatileId);
    // The way down is a tile on open ground that's stepped onto (a ladder), not
    // a doorway at the foot of a wall that's walked into (a hollow in a tree).
    bool8 stairsOnFloor;
    // How many tiles wide a way down that's walked into is (0 means 2).
    u8 stairsWidth;
    // The way in: a block of tiles placed on open ground, entered by walking
    // into its mouth (on its bottom row) from below.
    const u16 *entranceTiles;
    u8 entranceWidth;
    u8 entranceHeight;
    u8 entranceMouthX;
    // Puzzle rooms are generated rather than drawn, on this open ground.
    u16 floorTile;
    u8 puzzleType;
    u8 puzzleType2; // A second kind of puzzle room, picked half the time (PUZZLE_TYPE_NONE: only the first).
    u8 hmGate;      // What blocks the floor's side area or shortcut (HM_GATE_*).
    bool8 noWallSteps; // Its walls can't be drawn in a step (see FindWallStep): such steps are opened up.
    // Patches of scenery the player walks round (ponds, lava pools), set on
    // open ground: patchPiece gives the raw tile for a patch tile from which
    // of its neighbours are patch too (PATCH_* bits) and the patch's kind (a
    // theme can have more than one, each with its own largest size, 0 for the
    // usual). With a flat bottom the
    // ground below the patch's bottom row becomes patchBankBelow (a pond's
    // bottom bank is drawn on the grass).
    u16 (*patchPiece)(u32 sides, s32 x, s32 y, u32 kind);
    u16 patchBankBelow;
    bool8 patchFlatBottom;
    u8 minPatches;
    u8 maxPatches;
    u8 minPatchSize;  // Tiles each way.
    u16 patchGround2; // Another metatile patches may cover, besides floorTile's.
    u8 numPatchKinds; // 0 means 1.
    u8 patchKindMaxSize[2];
};

#define PATCH_N  (1 << 0)
#define PATCH_E  (1 << 1)
#define PATCH_S  (1 << 2)
#define PATCH_W  (1 << 3)
#define PATCH_NE (1 << 4)
#define PATCH_NW (1 << 5)
#define PATCH_SE (1 << 6)
#define PATCH_SW (1 << 7)

// A species also never appears below the level it evolves at (GetSpeciesMinLevel).
struct RandomDungeonWildMon
{
    u16 species;
    u8 weight;
    u8 minFloor; // 0 = from the first floor. In a fishing table: the worst rod that hooks it.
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

#define MAX_DUNGEON_TRAINERS 16 // In one dungeon's pool.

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
    u8 darkFromFloor; // Floors from this one on (1 = the first) are dark like a cave needing Flash; 0 = never.
    // Wild Pokémon in tall grass. Levels follow the party's level (GetPartyLevel;
    // a little below it on the first floor, rising a level per floor), kept
    // within minLevel..maxLevel.
    const struct RandomDungeonWildMon *wildMons;
    u8 numWildMons;
    u8 encounterRate;
    u8 minLevel;
    u8 maxLevel;
    // Pokémon met surfing on the floor's ponds, and fished from them.
    const struct RandomDungeonWildMon *waterMons;
    u8 numWaterMons;
    const struct RandomDungeonWildMon *fishingMons;
    u8 numFishingMons;
    // Item balls lying around each floor.
    const struct RandomDungeonItem *items;
    u8 numItems;
    u8 minItemsPerFloor;
    u8 maxItemsPerFloor;
    // Trainers standing around each floor, no two the same on a floor. Their
    // strongest Pokémon is 2 below the party's level plus one per floor below the first.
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
// Item balls, then side puzzles' prizes, then the balls behind the floor's HM
// obstacle. Slots from 32 up are prizes, from 48 up those balls.
#define MAX_NOOK_ITEMS 2
#define MAX_ITEM_OBJECTS (RANDOM_DUNGEON_MAX_ITEMS_PER_FLOOR + RANDOM_DUNGEON_MAX_PRIZES_PER_FLOOR + MAX_NOOK_ITEMS)
#define PRIZE_SLOT_START 32
#define NOOK_SLOT_START 48
static EWRAM_DATA u16 sObjectItems[MAX_ITEM_OBJECTS]; // By local ID - 1.
static EWRAM_DATA u8 sObjectItemSlots[MAX_ITEM_OBJECTS];
static EWRAM_DATA u8 sObjectItemQuantities[MAX_ITEM_OBJECTS];
// Hidden items on the floor (found by pressing A or with the Itemfinder).
#define MAX_HIDDEN_ITEMS 2
static EWRAM_DATA u8 sNumHiddenItems = 0;
static EWRAM_DATA s16 sHiddenX[MAX_HIDDEN_ITEMS] = {0};
static EWRAM_DATA s16 sHiddenY[MAX_HIDDEN_ITEMS] = {0};
static EWRAM_DATA u16 sHiddenItems[MAX_HIDDEN_ITEMS] = {0};
static EWRAM_DATA u8 sFirstBoulderObject = 0; // Boulders come after trainers.
// Every spot given to an object this floor, including items already taken, so
// the other objects keep their places once one is gone.
#define MAX_OBJECT_SPOTS 16
static EWRAM_DATA s16 sSpotX[MAX_OBJECT_SPOTS] = {0};
static EWRAM_DATA s16 sSpotY[MAX_OBJECT_SPOTS] = {0};
// The floor's HM obstacle: two Cut trees or Rock Smash rocks across a gap
// (a door cell between two chunks), the only way into a side area (a nook) or
// a shortcut. Nothing else is put in the gap.
#define HM_GATE_OBJECTS 2
enum
{
    GATE_NONE,
    GATE_NOOK,
    GATE_SHORTCUT,
};
static EWRAM_DATA u8 sGateKind = GATE_NONE;
static EWRAM_DATA s16 sGateX[HM_GATE_OBJECTS] = {0};
static EWRAM_DATA s16 sGateY[HM_GATE_OBJECTS] = {0};
static EWRAM_DATA s16 sGapX = 0; // The gap's tiles.
static EWRAM_DATA s16 sGapY = 0;
static EWRAM_DATA s16 sGapW = 0;
static EWRAM_DATA s16 sGapH = 0;
static EWRAM_DATA u8 sNookChunk = 0;
static void SetGateCollision(bool32 blocked);
static EWRAM_DATA u8 sNumSpots = 0;
static EWRAM_DATA u8 sGridWidth = 0;
static EWRAM_DATA u8 sGridHeight = 0;

static u32 sRngState;
static u32 HashU32(u32 x);

static bool32 IsPrizeTaken(u32 prize);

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
    memset(gSaveBlock3Ptr->randomDungeonNookItemsTaken, 0, sizeof(gSaveBlock3Ptr->randomDungeonNookItemsTaken));
}

// A new day clears a dungeon's record, keeping only whether the player's
// first run there is done.
void RandomDungeon_StartNewDay(enum RandomDungeonId dungeon, u16 day)
{
    struct RandomDungeonRecord *record = GetDungeonRecord(dungeon);
    bool32 firstRunDone = record->firstRunDone || record->firstRunToday;

    memset(record, 0, sizeof(*record));
    record->day = day;
    record->firstRunDone = firstRunDone;
    if (dungeon < RANDOM_DUNGEON_COUNT)
        gSaveBlock3Ptr->randomDungeonNookItemsTaken[dungeon] = 0;
}

// For tests: as if every dungeon had been cleared on an earlier day, so prizes are rolled.
void RandomDungeon_SetFirstRunsDone(void)
{
    u32 i;

    for (i = 0; i < RANDOM_DUNGEON_COUNT; i++)
        GetDungeonRecord(i)->firstRunDone = TRUE;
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

// Ponds: the water tiles carry the banks on their top and sides, and the
// grass below the pond carries the bottom bank. Blocked so they're walked round.
// Water a level below the ground, so it can be surfed and fished but not walked into.
#define POND_RAW(id) (PACK_ELEVATION(1) | (id))

static u16 Forest_PatchPiece(u32 sides, s32 x, s32 y, u32 kind)
{
    if (!(sides & PATCH_N) && !(sides & PATCH_W))
        return POND_RAW(0x0B0);
    if (!(sides & PATCH_N) && !(sides & PATCH_E))
        return POND_RAW(0x0B2);
    if (!(sides & PATCH_N))
        return POND_RAW(0x0B1);
    if (!(sides & PATCH_W))
        return POND_RAW(0x0B8);
    if (!(sides & PATCH_E))
        return POND_RAW(0x0BA);
    if (!(sides & PATCH_NE))
        return POND_RAW(0x0C0);
    if (!(sides & PATCH_NW))
        return POND_RAW(0x0C2);
    return POND_RAW(0x0A1);
}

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
    .hmGate = HM_GATE_CUT,
    .patchPiece = Forest_PatchPiece,
    .patchBankBelow = 0x3000 | 0x002, // Grass with the pond's bank along its top.
    .patchFlatBottom = TRUE,
    .minPatches = 1,
    .maxPatches = 3,
    .minPatchSize = 2,
    .patchGround2 = METATILE_General_TallGrass, // Most of the open ground.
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

// Patches: fields of loose rubble, walked round (no dark pits: the user
// didn't want holes that look like they could be fallen through).
static u16 Cave_PatchPiece(u32 sides, s32 x, s32 y, u32 kind)
{
    return 0x3000 | PACK_COLLISION(1) | (((x * 7 + y * 3) & 2) ? 0x203 : 0x202); // Two kinds of rubble.
}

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
    .puzzleType2 = PUZZLE_TYPE_BOULDERS,
    .hmGate = HM_GATE_ROCK_SMASH,
    .patchPiece = Cave_PatchPiece,
    .minPatches = 2,
    .maxPatches = 4,
    .minPatchSize = 2,
};

// ---------------------------------------------------------------------------
// Volcanic theme (Fiery Path): raised rock on the Lavaridge tileset, drawn the
// way Fiery Path's rock is. The way in is a cave in a lump of rock and the way
// down a cave mouth in a rock face, walked into.
// ---------------------------------------------------------------------------

#define VOLCANIC_WALL_RAW(id)  (PACK_COLLISION(1) | (id))
#define VOLCANIC_FLOOR_RAW     (0x3000 | METATILE_Volcanic_Floor) // Elevation 3.

#define METATILE_Volcanic_Rock_TopLeft         0x30A
#define METATILE_Volcanic_Rock_Top             0x30C
#define METATILE_Volcanic_Rock_TopRight        0x30B
#define METATILE_Volcanic_Rock_Left            0x306 // Open ground to the west.
#define METATILE_Volcanic_Rock                 METATILE_Lavaridge_LavaField
#define METATILE_Volcanic_Rock_Right           0x307 // Open ground to the east.
#define METATILE_Volcanic_Rock_BottomLeft      0x30E
#define METATILE_Volcanic_Rock_Face            METATILE_Lavaridge_RockWall // Open ground to the south.
#define METATILE_Volcanic_Rock_BottomRight     0x30F
#define METATILE_Volcanic_Rock_InnerSouthEast  0x27B
#define METATILE_Volcanic_Rock_InnerSouthWest  0x27C
#define METATILE_Volcanic_Rock_InnerNorthEast  0x27F
#define METATILE_Volcanic_Rock_InnerNorthWest  0x27E
#define METATILE_Volcanic_Floor                0x308
#define METATILE_Volcanic_Floor_Steam          0x310 // Puffs of steam (animated).
#define METATILE_Volcanic_Floor_Steam2         0x311 // The same, out of step.
#define METATILE_Volcanic_Boulder              0x30D
#define METATILE_Volcanic_Crust                0x314 // Dark cooled rock (used nowhere else).

static const u16 sVolcanicChunks[] =
{
    LAYOUT_RANDOM_DUNGEON_VOLCANIC_CHUNK01,
    LAYOUT_RANDOM_DUNGEON_VOLCANIC_CHUNK02,
    LAYOUT_RANDOM_DUNGEON_VOLCANIC_CHUNK03,
    LAYOUT_RANDOM_DUNGEON_VOLCANIC_CHUNK04,
    LAYOUT_RANDOM_DUNGEON_VOLCANIC_CHUNK05,
    LAYOUT_RANDOM_DUNGEON_VOLCANIC_CHUNK06,
    LAYOUT_RANDOM_DUNGEON_VOLCANIC_CHUNK07,
    LAYOUT_RANDOM_DUNGEON_VOLCANIC_CHUNK08,
    LAYOUT_RANDOM_DUNGEON_VOLCANIC_CHUNK09,
    LAYOUT_RANDOM_DUNGEON_VOLCANIC_CHUNK10,
    LAYOUT_RANDOM_DUNGEON_VOLCANIC_CHUNK11,
    LAYOUT_RANDOM_DUNGEON_VOLCANIC_CHUNK12,
};

static bool32 Volcanic_IsWallTile(u16 metatileId)
{
    switch (metatileId)
    {
    case METATILE_Volcanic_Rock_TopLeft:
    case METATILE_Volcanic_Rock_Top:
    case METATILE_Volcanic_Rock_TopRight:
    case METATILE_Volcanic_Rock_Left:
    case METATILE_Volcanic_Rock:
    case METATILE_Volcanic_Rock_Right:
    case METATILE_Volcanic_Rock_BottomLeft:
    case METATILE_Volcanic_Rock_Face:
    case METATILE_Volcanic_Rock_BottomRight:
    case METATILE_Volcanic_Rock_InnerSouthEast:
    case METATILE_Volcanic_Rock_InnerSouthWest:
    case METATILE_Volcanic_Rock_InnerNorthEast:
    case METATILE_Volcanic_Rock_InnerNorthWest:
        return TRUE;
    default:
        return FALSE;
    }
}

static bool32 Volcanic_IsFlippableTile(u16 metatileId)
{
    return metatileId == METATILE_Volcanic_Floor || Volcanic_IsWallTile(metatileId);
}

// The rock piece for a wall tile, from which of its neighbours are rock (the
// cliff face is on the south side, like Fiery Path's).
static u16 Volcanic_RockFor(bool32 n, bool32 ne, bool32 e, bool32 se, bool32 s, bool32 sw, bool32 w, bool32 nw)
{
    if (!n && !w) return METATILE_Volcanic_Rock_TopLeft;
    if (!n && !e) return METATILE_Volcanic_Rock_TopRight;
    if (!s && !w) return METATILE_Volcanic_Rock_BottomLeft;
    if (!s && !e) return METATILE_Volcanic_Rock_BottomRight;
    if (!n)       return METATILE_Volcanic_Rock_Top;
    if (!s)       return METATILE_Volcanic_Rock_Face;
    if (!w)       return METATILE_Volcanic_Rock_Left;
    if (!e)       return METATILE_Volcanic_Rock_Right;
    if (!se)      return METATILE_Volcanic_Rock_InnerSouthEast;
    if (!sw)      return METATILE_Volcanic_Rock_InnerSouthWest;
    if (!ne)      return METATILE_Volcanic_Rock_InnerNorthEast;
    if (!nw)      return METATILE_Volcanic_Rock_InnerNorthWest;
    return METATILE_Volcanic_Rock;
}

static void Volcanic_Autotile(const struct RandomDungeonTheme *theme)
{
    s32 x, y;
    s32 cellsW = GetFloorWidth() / RANDOM_DUNGEON_CELL_SIZE;
    s32 cellsH = GetFloorHeight() / RANDOM_DUNGEON_CELL_SIZE;
    u8 walls[RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_CHUNK_CELLS][RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_CHUNK_CELLS];

    for (y = 0; y < cellsH; y++)
        for (x = 0; x < cellsW; x++)
            walls[y][x] = IsWallCell(theme, x, y);

#define ROCK(tx, ty) (((tx) < 0 || (ty) < 0 || (tx) >= GetFloorWidth() || (ty) >= GetFloorHeight()) \
                      ? TRUE : walls[(ty) / RANDOM_DUNGEON_CELL_SIZE][(tx) / RANDOM_DUNGEON_CELL_SIZE])

    for (y = 0; y < GetFloorHeight(); y++)
    {
        for (x = 0; x < GetFloorWidth(); x++)
        {
            if (ROCK(x, y))
            {
                *GetTile(x, y) = VOLCANIC_WALL_RAW(Volcanic_RockFor(ROCK(x, y - 1), ROCK(x + 1, y - 1), ROCK(x + 1, y), ROCK(x + 1, y + 1),
                                                                    ROCK(x, y + 1), ROCK(x - 1, y + 1), ROCK(x - 1, y), ROCK(x - 1, y - 1)));
            }
            else
            {
                // Plain ground: the tileset's puffs of steam are kept for the
                // puzzle rooms' vents, so steam always means a vent.
                *GetTile(x, y) = VOLCANIC_FLOOR_RAW;
            }
        }
    }
#undef ROCK
}

// The way down is a cave mouth in a rock face; (x, y) is the top-left of a
// wall cell with open ground below it. The face is drawn two tiles high around
// the mouth so the cave has room.
static void Volcanic_PlaceStairs(s32 x, s32 y)
{
    s32 side;

    *GetTile(x, y) = VOLCANIC_WALL_RAW(METATILE_Lavaridge_CaveEntrance_Top);
    *GetTile(x, y + 1) = VOLCANIC_WALL_RAW(METATILE_Lavaridge_CaveEntrance_Bottom);
    for (side = -1; side <= 1; side += 2)
    {
        if ((*GetTile(x + side, y + 1) & MAPGRID_METATILE_ID_MASK) == METATILE_Volcanic_Rock_Face
         && (*GetTile(x + side, y) & MAPGRID_METATILE_ID_MASK) == METATILE_Volcanic_Rock)
            *GetTile(x + side, y) = VOLCANIC_WALL_RAW(METATILE_Volcanic_Rock_Face);
    }
    // At the end of a narrow passage the rock beside the face is a corner;
    // the passage's side walls run on up to the face instead, so the cave
    // sits in the passage's back wall.
    for (side = -1; side <= 2; side++)
    {
        u16 here = *GetTile(x + side, y + 1) & MAPGRID_METATILE_ID_MASK;
        u16 below = *GetTile(x + side, y + 2) & MAPGRID_METATILE_ID_MASK;

        if ((here == METATILE_Volcanic_Rock_InnerSouthEast || here == METATILE_Volcanic_Rock_InnerSouthWest)
         && (below == METATILE_Volcanic_Rock_Left || below == METATILE_Volcanic_Rock_Right))
            *GetTile(x + side, y + 1) = VOLCANIC_WALL_RAW(below);
    }
    sStairsX = x;
    sStairsY = y + 1;
}

// The way in is a cave in a lump of rock, like the tunnel off Fiery Path.
static const u16 sVolcanicEntranceTiles[] =
{
    VOLCANIC_WALL_RAW(METATILE_Volcanic_Rock_TopLeft), VOLCANIC_WALL_RAW(METATILE_Volcanic_Rock_Top), VOLCANIC_WALL_RAW(METATILE_Volcanic_Rock_TopRight),
    VOLCANIC_WALL_RAW(METATILE_Volcanic_Rock_Left), VOLCANIC_WALL_RAW(METATILE_Lavaridge_CaveEntrance_Top), VOLCANIC_WALL_RAW(METATILE_Volcanic_Rock_Right),
    VOLCANIC_WALL_RAW(METATILE_Volcanic_Rock_BottomLeft), 0x3000 | METATILE_Lavaridge_CaveEntrance_Bottom, VOLCANIC_WALL_RAW(METATILE_Volcanic_Rock_BottomRight),
};

// Lava pools (Magma Hideout's): every piece is lava with a rim of rock where
// the ground meets it, so they need no help from the ground round them.
#define LAVA_RAW(id) (0x3000 | PACK_COLLISION(1) | (id))

static u16 Volcanic_PatchPiece(u32 sides, s32 x, s32 y, u32 kind)
{
    bool32 n = sides & PATCH_N, e = sides & PATCH_E, s = sides & PATCH_S, w = sides & PATCH_W;

    if (!n)
        return LAVA_RAW(!w ? 0x32A : (!e ? 0x32C : 0x32B));
    if (!s)
        return LAVA_RAW(!w ? 0x33A : (!e ? 0x33C : 0x33B));
    if (!w)
        return LAVA_RAW(0x332);
    if (!e)
        return LAVA_RAW(0x334);
    if (!(sides & PATCH_NE))
        return LAVA_RAW(0x31E);
    if (!(sides & PATCH_NW))
        return LAVA_RAW(0x31F);
    if (!(sides & PATCH_SE))
        return LAVA_RAW(0x324);
    if (!(sides & PATCH_SW))
        return LAVA_RAW(0x325);
    // Bubbles here and there.
    return LAVA_RAW(((x * 5 + y * 3) % 4 == 0) ? 0x333 : 0x2BD);
}

static const struct RandomDungeonTheme sVolcanicTheme =
{
    .chunkLayouts = sVolcanicChunks,
    .numChunks = ARRAY_COUNT(sVolcanicChunks),
    .isWallTile = Volcanic_IsWallTile,
    .isFlippableTile = Volcanic_IsFlippableTile,
    .autotile = Volcanic_Autotile,
    .placeStairs = Volcanic_PlaceStairs,
    .stairsWidth = 1,
    .entranceTiles = sVolcanicEntranceTiles,
    .entranceWidth = 3,
    .entranceHeight = 3,
    .entranceMouthX = 1,
    .floorTile = VOLCANIC_FLOOR_RAW,
    .puzzleType = PUZZLE_TYPE_VENTS,
    // Cooling lava (PUZZLE_TYPE_CRUST) is switched off: the user found its
    // blinking crust looked glitchy. Its code stays for a possible overhaul.
    .puzzleType2 = PUZZLE_TYPE_NONE,
    .hmGate = HM_GATE_ROCK_SMASH,
    .patchPiece = Volcanic_PatchPiece,
    .minPatches = 2,
    .maxPatches = 4,
    .minPatchSize = 3,
};

// ---------------------------------------------------------------------------
// Desert theme (Route 111): sand-filled ruins on the Mirage Tower tileset. That
// tileset is the Cave tileset recoloured in sand (the same metatiles, with the
// same behaviours), so the rock is drawn by the cave's rules; the floor plans
// are the desert's own, more open than the cave's. The way in is a ladder up
// and the way down a ladder into a hole, both stepped onto.
// ---------------------------------------------------------------------------

static const u16 sDesertChunks[] =
{
    LAYOUT_RANDOM_DUNGEON_DESERT_CHUNK01,
    LAYOUT_RANDOM_DUNGEON_DESERT_CHUNK02,
    LAYOUT_RANDOM_DUNGEON_DESERT_CHUNK03,
    LAYOUT_RANDOM_DUNGEON_DESERT_CHUNK04,
    LAYOUT_RANDOM_DUNGEON_DESERT_CHUNK05,
    LAYOUT_RANDOM_DUNGEON_DESERT_CHUNK06,
    LAYOUT_RANDOM_DUNGEON_DESERT_CHUNK07,
    LAYOUT_RANDOM_DUNGEON_DESERT_CHUNK08,
    LAYOUT_RANDOM_DUNGEON_DESERT_CHUNK09,
    LAYOUT_RANDOM_DUNGEON_DESERT_CHUNK10,
    LAYOUT_RANDOM_DUNGEON_DESERT_CHUNK11,
    LAYOUT_RANDOM_DUNGEON_DESERT_CHUNK12,
};

static const struct RandomDungeonTheme sDesertTheme =
{
    .chunkLayouts = sDesertChunks,
    .numChunks = ARRAY_COUNT(sDesertChunks),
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
    .puzzleType = PUZZLE_TYPE_QUICKSAND,
    .puzzleType2 = PUZZLE_TYPE_DUNES,
    .hmGate = HM_GATE_ROCK_SMASH,
    // Piles of sandstone rubble.
    .patchPiece = Cave_PatchPiece,
    .minPatches = 2,
    .maxPatches = 4,
    .minPatchSize = 2,
};

// ---------------------------------------------------------------------------
// Facility theme (New Mauville Depths): halls and rooms on New Mauville's own
// tileset (BikeShop), its walls drawn the way New Mauville draws them: every
// wall that borders a floor is a low partition, its face showing on the floor
// side and its top edge one tile above; the rest is darkness. Floors are shaded
// along the walls to their north and west. The way in is a ladder up and the
// way down a hatch with a ladder, both stepped onto (new tiles, 0x2F8-0x2F9;
// the ladder is the cave's, recoloured).
// ---------------------------------------------------------------------------

#define FACILITY_WALL_RAW(id)  (PACK_COLLISION(1) | (id))
#define FACILITY_FLOOR_RAW     (0x3000 | METATILE_Facility_Floor) // Elevation 3.

#define METATILE_Facility_Dark                 0x208
#define METATILE_Facility_Edge                 0x21F // Darkness above a face: the wall's top edge.
#define METATILE_Facility_Face                 0x227 // Floor to the north or south.
#define METATILE_Facility_EdgeTopLeft          0x268
#define METATILE_Facility_EdgeTopRight         0x26A
#define METATILE_Facility_Side                 0x270 // Floor to the east.
#define METATILE_Facility_SideRight            0x272 // Floor to the west.
#define METATILE_Facility_SideEnd              0x278 // Floor to the east, a face below it.
#define METATILE_Facility_SideRightEnd         0x27A // Floor to the west, a face below it.
#define METATILE_Facility_FaceLeftEnd          0x280 // Floor only to the north-east.
#define METATILE_Facility_FaceRightEnd         0x282 // Floor only to the north-west.
#define METATILE_Facility_FaceEast             0x293 // Floor to the south and east.
#define METATILE_Facility_FaceWest             0x294 // Floor to the south and west.
#define METATILE_Facility_FaceNorthEast        0x295 // Floor to the north and east.
#define METATILE_Facility_FaceNorthWest        0x296 // Floor to the north and west.
// A wall one cell tall between floors: its top tile carries the face on down
// to the face below, without a foot of its own (new tiles).
#define METATILE_Facility_FaceTall             0x35B
#define METATILE_Facility_FaceNorthEastTall    0x35C
#define METATILE_Facility_FaceNorthWestTall    0x35D
#define METATILE_Facility_FaceLeftEndTall      0x35E
#define METATILE_Facility_FaceRightEndTall     0x35F
// A wall's side edge reaching the rim of a face below it (new tiles): onto the
// rim of a wall one cell tall that runs on past it, or on down beside the rim
// where the wall ends.
#define METATILE_Facility_SideRightOntoRim     0x364 // Floor to the west.
#define METATILE_Facility_SideOntoRim          0x365 // Floor to the east.
#define METATILE_Facility_SideRightBesideRim   0x366
#define METATILE_Facility_SideBesideRim        0x367
#define METATILE_Facility_Floor                0x210
#define METATILE_Facility_Floor_EdgeBelow      0x237 // A wall's top edge along its bottom.
#define METATILE_Facility_Floor_EdgeBelowWest  0x279
#define METATILE_Facility_Floor_EdgeBelowEnd   0x28D // The edge ends to the east.
#define METATILE_Facility_Floor_EdgeBelowStart 0x28E // The edge starts to the west.
#define METATILE_Facility_Floor_ShadeNorthWest 0x275
#define METATILE_Facility_Floor_ShadeNorthEnd  0x27F
#define METATILE_Facility_Floor_ShadeNorth     0x22F
#define METATILE_Facility_Floor_ShadeWest      0x27D
#define METATILE_Facility_Floor_ShadeCorner    0x27E
#define METATILE_Facility_Floor_ShadeSouthWest 0x285
#define METATILE_Facility_HatchDown            0x2F8
#define METATILE_Facility_LadderUp             0x2F9
#define METATILE_Facility_Crates               0x2C0
#define METATILE_Facility_Crates2              0x2C1
#define METATILE_Facility_Crates3              0x2C2
#define METATILE_Facility_Crates4              0x2C3
#define METATILE_Facility_Crate                0x247
#define METATILE_Facility_Barrier_Green        0x301 // A puzzle's barrier post, raised (new tiles).
#define METATILE_Facility_Barrier_Green_Down   0x302 // Sunk into the floor.
#define METATILE_Facility_Barrier_Blue         0x303
#define METATILE_Facility_Barrier_Blue_Down    0x304
#define METATILE_Facility_BeltUp               0x360 // Conveyor belts: up, down, left, right (new tiles).

static const u16 sFacilityChunks[] =
{
    LAYOUT_RANDOM_DUNGEON_FACILITY_CHUNK01,
    LAYOUT_RANDOM_DUNGEON_FACILITY_CHUNK02,
    LAYOUT_RANDOM_DUNGEON_FACILITY_CHUNK03,
    LAYOUT_RANDOM_DUNGEON_FACILITY_CHUNK04,
    LAYOUT_RANDOM_DUNGEON_FACILITY_CHUNK05,
    LAYOUT_RANDOM_DUNGEON_FACILITY_CHUNK06,
    LAYOUT_RANDOM_DUNGEON_FACILITY_CHUNK07,
    LAYOUT_RANDOM_DUNGEON_FACILITY_CHUNK08,
    LAYOUT_RANDOM_DUNGEON_FACILITY_CHUNK09,
    LAYOUT_RANDOM_DUNGEON_FACILITY_CHUNK10,
    LAYOUT_RANDOM_DUNGEON_FACILITY_CHUNK11,
    LAYOUT_RANDOM_DUNGEON_FACILITY_CHUNK12,
};

static bool32 Facility_IsWallTile(u16 metatileId)
{
    switch (metatileId)
    {
    case METATILE_Facility_Dark:
    case METATILE_Facility_Edge:
    case METATILE_Facility_Face:
    case METATILE_Facility_EdgeTopLeft:
    case METATILE_Facility_EdgeTopRight:
    case METATILE_Facility_Side:
    case METATILE_Facility_SideRight:
    case METATILE_Facility_SideEnd:
    case METATILE_Facility_SideRightEnd:
    case METATILE_Facility_FaceLeftEnd:
    case METATILE_Facility_FaceRightEnd:
    case METATILE_Facility_FaceEast:
    case METATILE_Facility_FaceWest:
    case METATILE_Facility_FaceNorthEast:
    case METATILE_Facility_FaceNorthWest:
    case METATILE_Facility_FaceTall:
    case METATILE_Facility_SideRightOntoRim:
    case METATILE_Facility_SideOntoRim:
    case METATILE_Facility_SideRightBesideRim:
    case METATILE_Facility_SideBesideRim:
    case METATILE_Facility_FaceNorthEastTall:
    case METATILE_Facility_FaceNorthWestTall:
    case METATILE_Facility_FaceLeftEndTall:
    case METATILE_Facility_FaceRightEndTall:
        return TRUE;
    default:
        return FALSE;
    }
}

static bool32 Facility_IsFlippableTile(u16 metatileId)
{
    switch (metatileId)
    {
    case METATILE_Facility_Floor:
    case METATILE_Facility_Floor_EdgeBelow:
    case METATILE_Facility_Floor_EdgeBelowWest:
    case METATILE_Facility_Floor_EdgeBelowEnd:
    case METATILE_Facility_Floor_EdgeBelowStart:
    case METATILE_Facility_Floor_ShadeNorthWest:
    case METATILE_Facility_Floor_ShadeNorthEnd:
    case METATILE_Facility_Floor_ShadeNorth:
    case METATILE_Facility_Floor_ShadeWest:
    case METATILE_Facility_Floor_ShadeCorner:
    case METATILE_Facility_Floor_ShadeSouthWest:
        return TRUE; // The autotiler redraws the shading after flipping.
    default:
        return Facility_IsWallTile(metatileId);
    }
}

// The piece for a tile, from which tiles round it are wall (the rules
// New Mauville's own map follows, worked out from it).
// Whether tile (x, y) is in a wall cell: from walls, or with walls NULL from
// the map as it is now (a wall cell's top-left tile is always a wall piece).
static bool32 Facility_IsWallAt(const u8 walls[][RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_CHUNK_CELLS], s32 x, s32 y)
{
    if (x < 0 || y < 0 || x >= GetFloorWidth() || y >= GetFloorHeight())
        return TRUE;
    x /= RANDOM_DUNGEON_CELL_SIZE;
    y /= RANDOM_DUNGEON_CELL_SIZE;
    if (walls != NULL)
        return walls[y][x];
    return Facility_IsWallTile(*GetTile(x * RANDOM_DUNGEON_CELL_SIZE, y * RANDOM_DUNGEON_CELL_SIZE) & MAPGRID_METATILE_ID_MASK);
}

// Whether the face whose top row is y (a cell's top row, with floor below the
// cell) runs along, without a break, to a stretch of wall one cell tall. Such a
// face is drawn a tile taller (its rim is drawn on the floor above), so the
// whole face is, wherever wall stands above it too; otherwise a wall joining
// it from above leaves a notch.
static bool32 Facility_IsTallFace(const u8 walls[][RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_CHUNK_CELLS], s32 x, s32 y)
{
    s32 step, dx;

    if (y % RANDOM_DUNGEON_CELL_SIZE != 0)
        return FALSE;
    for (step = 1; step >= -1; step -= 2)
    {
        for (dx = (step == 1) ? 0 : -1;
             Facility_IsWallAt(walls, x + dx, y) && Facility_IsWallAt(walls, x + dx, y + 1) && !Facility_IsWallAt(walls, x + dx, y + 2);
             dx += step)
        {
            if (!Facility_IsWallAt(walls, x + dx, y - 1))
                return TRUE;
        }
    }
    return FALSE;
}

static u16 Facility_TileFor(const u8 walls[][RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_CHUNK_CELLS], s32 x, s32 y)
{
#define WALL(dx, dy) Facility_IsWallAt(walls, x + (dx), y + (dy))
    if (WALL(0, 0))
    {
        // A wall coming down onto a tall face: its rim starts a tile higher, level with the rest.
        if (WALL(0, -1) && WALL(0, 1) && WALL(0, 2) && !WALL(0, 3) && Facility_IsTallFace(walls, x, y + 1))
        {
            if (!WALL(1, 0))
                return !WALL(1, 1) ? METATILE_Facility_SideBesideRim : METATILE_Facility_SideOntoRim;
            if (!WALL(-1, 0))
                return !WALL(-1, 1) ? METATILE_Facility_SideRightBesideRim : METATILE_Facility_SideRightOntoRim;
            // The end of a shorter wall's face beside it: its side edge comes down onto this rim.
            if (!WALL(1, 1))
                return METATILE_Facility_SideOntoRim;
            if (!WALL(-1, 1))
                return METATILE_Facility_SideRightOntoRim;
            return METATILE_Facility_Edge;
        }
        if (WALL(0, -1) && WALL(0, 1) && !WALL(0, 2) && Facility_IsTallFace(walls, x, y))
            return !WALL(1, 0) ? METATILE_Facility_FaceNorthEastTall
                 : (!WALL(-1, 0) ? METATILE_Facility_FaceNorthWestTall : METATILE_Facility_FaceTall);
        // Faces show wherever floor is right above or below.
        if (!WALL(0, 1))
            return !WALL(1, 0) ? METATILE_Facility_FaceEast : (!WALL(-1, 0) ? METATILE_Facility_FaceWest : METATILE_Facility_Face);
        if (!WALL(0, -1))
        {
            if (!WALL(0, 2))
                return !WALL(1, 0) ? METATILE_Facility_FaceNorthEastTall
                     : (!WALL(-1, 0) ? METATILE_Facility_FaceNorthWestTall : METATILE_Facility_FaceTall);
            return !WALL(1, 0) ? METATILE_Facility_FaceNorthEast : (!WALL(-1, 0) ? METATILE_Facility_FaceNorthWest : METATILE_Facility_Face);
        }
        // Thin sides along floor to the east or west.
        // (Where the wall ends, the side edge runs on down beside its face's rim.)
        if (!WALL(1, 0))
            return !WALL(1, 1) ? (!WALL(0, 2) ? METATILE_Facility_SideBesideRim : METATILE_Facility_Side) : METATILE_Facility_SideEnd;
        if (!WALL(-1, 0))
            return !WALL(-1, 1) ? (!WALL(0, 2) ? METATILE_Facility_SideRightBesideRim : METATILE_Facility_SideRight) : METATILE_Facility_SideRightEnd;
        if (!WALL(1, -1))
            return !WALL(1, 2) ? METATILE_Facility_FaceLeftEndTall : METATILE_Facility_FaceLeftEnd;
        if (!WALL(-1, -1))
            return !WALL(-1, 2) ? METATILE_Facility_FaceRightEndTall : METATILE_Facility_FaceRightEnd;
        if (!WALL(1, 1))
            return METATILE_Facility_Side;
        if (!WALL(-1, 1))
            return METATILE_Facility_SideRight;
        // The top edge of a face below.
        if (!WALL(0, 2))
            return METATILE_Facility_Edge;
        if (!WALL(1, 2))
            return METATILE_Facility_EdgeTopLeft;
        if (!WALL(-1, 2))
            return METATILE_Facility_EdgeTopRight;
        return METATILE_Facility_Dark;
    }
    // Floor: the top edge of a wall below it, else shade from walls north and west.
    if (WALL(0, 1))
    {
        if (WALL(-1, 0))
            return METATILE_Facility_Floor_EdgeBelowWest;
        if (!WALL(1, 1))
            return METATILE_Facility_Floor_EdgeBelowEnd;
        if (!WALL(-1, 1))
            return METATILE_Facility_Floor_EdgeBelowStart;
        return METATILE_Facility_Floor_EdgeBelow;
    }
    if (WALL(0, -1))
    {
        if (WALL(-1, 0))
            return METATILE_Facility_Floor_ShadeNorthWest;
        if (!WALL(-1, -1))
            return METATILE_Facility_Floor_ShadeNorthEnd;
        return METATILE_Facility_Floor_ShadeNorth;
    }
    if (WALL(-1, 0))
        return METATILE_Facility_Floor_ShadeWest;
    if (WALL(-1, -1))
        return METATILE_Facility_Floor_ShadeCorner;
    if (WALL(-1, 1))
        return METATILE_Facility_Floor_ShadeSouthWest;
    return METATILE_Facility_Floor;
#undef WALL
}

static void Facility_Autotile(const struct RandomDungeonTheme *theme)
{
    s32 x, y;
    s32 cellsW = GetFloorWidth() / RANDOM_DUNGEON_CELL_SIZE;
    s32 cellsH = GetFloorHeight() / RANDOM_DUNGEON_CELL_SIZE;
    u8 walls[RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_CHUNK_CELLS][RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_CHUNK_CELLS];

    for (y = 0; y < cellsH; y++)
        for (x = 0; x < cellsW; x++)
            walls[y][x] = IsWallCell(theme, x, y);

    for (y = 0; y < GetFloorHeight(); y++)
    {
        for (x = 0; x < GetFloorWidth(); x++)
        {
            u16 id = Facility_TileFor(walls, x, y);

            if (walls[y / RANDOM_DUNGEON_CELL_SIZE][x / RANDOM_DUNGEON_CELL_SIZE])
                *GetTile(x, y) = FACILITY_WALL_RAW(id);
            else
                *GetTile(x, y) = (FACILITY_FLOOR_RAW & ~MAPGRID_METATILE_ID_MASK) | id;
        }
    }
}

// Objects drawn over shaded floor (new metatiles: each object over each shade
// in turn), and raised barrier posts in front of a wall's rim.
static const u16 sFacilityObjects[] =
{
    METATILE_Facility_Barrier_Green, METATILE_Facility_Barrier_Green_Down,
    METATILE_Facility_Barrier_Blue, METATILE_Facility_Barrier_Blue_Down,
    METATILE_BikeShop_Button_Green, METATILE_BikeShop_Button_Blue,
    METATILE_Facility_Crates, METATILE_Facility_Crates2, METATILE_Facility_Crates3, METATILE_Facility_Crates4,
    METATILE_Facility_Crate, METATILE_Facility_HatchDown, METATILE_Facility_LadderUp,
};

static const u16 sFacilityShades[] =
{
    METATILE_Facility_Floor_ShadeNorthWest, METATILE_Facility_Floor_ShadeNorthEnd, METATILE_Facility_Floor_ShadeNorth,
    METATILE_Facility_Floor_ShadeWest, METATILE_Facility_Floor_ShadeCorner, METATILE_Facility_Floor_ShadeSouthWest,
};

static const u16 sFacilityRims[] =
{
    METATILE_Facility_Floor_EdgeBelow, METATILE_Facility_Floor_EdgeBelowWest,
    METATILE_Facility_Floor_EdgeBelowEnd, METATILE_Facility_Floor_EdgeBelowStart,
};

#define METATILE_Facility_ObjectOnShade(object, shade) (0x305 + (object) * ARRAY_COUNT(sFacilityShades) + (shade))
#define METATILE_Facility_GreenPostOnRim(rim) (0x353 + (rim))
#define METATILE_Facility_BluePostOnRim(rim) (0x357 + (rim))

static u16 Facility_ObjectOnFloor(s32 x, s32 y, u16 metatileId)
{
    u16 floor = Facility_TileFor(NULL, x, y);
    u32 object, i;

    for (object = 0; object < ARRAY_COUNT(sFacilityObjects) && sFacilityObjects[object] != metatileId; object++)
        ;
    if (object == ARRAY_COUNT(sFacilityObjects))
        return metatileId;
    for (i = 0; i < ARRAY_COUNT(sFacilityShades); i++)
        if (floor == sFacilityShades[i])
            return METATILE_Facility_ObjectOnShade(object, i);
    for (i = 0; i < ARRAY_COUNT(sFacilityRims); i++)
    {
        if (floor != sFacilityRims[i])
            continue;
        // Only barriers stand on a rim (see IsOnRim); sunk, they're out of sight.
        if (metatileId == METATILE_Facility_Barrier_Green)
            return METATILE_Facility_GreenPostOnRim(i);
        if (metatileId == METATILE_Facility_Barrier_Blue)
            return METATILE_Facility_BluePostOnRim(i);
        if (metatileId == METATILE_Facility_Barrier_Green_Down || metatileId == METATILE_Facility_Barrier_Blue_Down)
            return floor;
    }
    return metatileId;
}

// For tests: the object a New Mauville metatile shows, whatever floor it's on.
u16 RandomDungeon_GetFacilityObject(u16 metatileId)
{
    u32 i;

    if (metatileId >= METATILE_Facility_ObjectOnShade(0, 0)
     && metatileId < METATILE_Facility_ObjectOnShade(ARRAY_COUNT(sFacilityObjects), 0))
        return sFacilityObjects[(metatileId - METATILE_Facility_ObjectOnShade(0, 0)) / ARRAY_COUNT(sFacilityShades)];
    for (i = 0; i < ARRAY_COUNT(sFacilityRims); i++)
    {
        if (metatileId == METATILE_Facility_GreenPostOnRim(i))
            return METATILE_Facility_Barrier_Green;
        if (metatileId == METATILE_Facility_BluePostOnRim(i))
            return METATILE_Facility_Barrier_Blue;
    }
    return metatileId;
}

static void Facility_PlaceStairs(s32 x, s32 y)
{
    *GetTile(x, y) = (FACILITY_FLOOR_RAW & ~MAPGRID_METATILE_ID_MASK) | Facility_ObjectOnFloor(x, y, METATILE_Facility_HatchDown);
    sStairsX = x;
    sStairsY = y;
}

static const u16 sFacilityEntranceTiles[] =
{
    (FACILITY_FLOOR_RAW & ~MAPGRID_METATILE_ID_MASK) | METATILE_Facility_LadderUp,
};

// Patches: piles of crates left behind when the work stopped.
static u16 Facility_PatchPiece(u32 sides, s32 x, s32 y, u32 kind)
{
    static const u16 crates[] = {METATILE_Facility_Crates, METATILE_Facility_Crates2, METATILE_Facility_Crates3,
                                 METATILE_Facility_Crates4, METATILE_Facility_Crate};

    return 0x3000 | PACK_COLLISION(1) | crates[HashU32(x * 13 + y * 7) % ARRAY_COUNT(crates)];
}

static const struct RandomDungeonTheme sFacilityTheme =
{
    .chunkLayouts = sFacilityChunks,
    .numChunks = ARRAY_COUNT(sFacilityChunks),
    .isWallTile = Facility_IsWallTile,
    .isFlippableTile = Facility_IsFlippableTile,
    .autotile = Facility_Autotile,
    .placeStairs = Facility_PlaceStairs,
    .objectOnFloor = Facility_ObjectOnFloor,
    .stairsOnFloor = TRUE,
    .entranceTiles = sFacilityEntranceTiles,
    .entranceWidth = 1,
    .entranceHeight = 1,
    .entranceMouthX = 0,
    .floorTile = FACILITY_FLOOR_RAW,
    .puzzleType = PUZZLE_TYPE_BARRIERS,
    .puzzleType2 = PUZZLE_TYPE_CONVEYORS,
    .hmGate = HM_GATE_CRATES,
    .noWallSteps = TRUE, // Left behind when the work stopped.
    .patchPiece = Facility_PatchPiece,
    .minPatches = 1,
    .maxPatches = 3,
    .minPatchSize = 2,
};

// ---------------------------------------------------------------------------
// Dungeons
// ---------------------------------------------------------------------------

// Evolved forms only appear deeper in; Raichu and Shiftry are extremely rare.
// The Woods' ponds (user's pools; "maybe" ones are rare). Surfing:
static const struct RandomDungeonWildMon sPetalburgWoodsWaterMons[] =
{
    {SPECIES_SURSKIT,   24, 0},
    {SPECIES_MARILL,    24, 0},
    {SPECIES_LOTAD,     24, 0},
    {SPECIES_LOMBRE,    10, 0}, // Lv. 13+
    {SPECIES_POLIWHIRL,  8, 0}, // Lv. 17+
    {SPECIES_MASQUERAIN, 4, 0}, // Lv. 20
    {SPECIES_AZUMARILL,  4, 0}, // Lv. 20
    {SPECIES_POLITOED,   1, 0}, // Lv. 20 (maybe)
    {SPECIES_LUDICOLO,   1, 0}, // Lv. 20 (maybe)
};

// Fishing: the third number is the worst rod that hooks it.
static const struct RandomDungeonWildMon sPetalburgWoodsFishingMons[] =
{
    {SPECIES_POLIWAG, 40, OLD_ROD},
    {SPECIES_GOLDEEN, 35, OLD_ROD},
    {SPECIES_KRABBY,  30, GOOD_ROD},
    {SPECIES_FEEBAS,   5, SUPER_ROD}, // (maybe)
};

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
    {ITEM_REPEL,         { 6,  6,  4}}, // Repels everywhere (user's call); stronger ones get likelier deeper. Every one can turn up on the first floor, so none is a side-puzzle prize.
    {ITEM_SUPER_REPEL,   { 1,  3,  4}},
    {ITEM_MAX_REPEL,     { 1,  1,  2}},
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
    {ITEM_LUM_BERRY,     { 0,  2,  4}},
    {ITEM_LIECHI_BERRY,  { 0,  1,  2}},
    {ITEM_GANLON_BERRY,  { 0,  1,  2}},
    {ITEM_SALAC_BERRY,   { 0,  1,  2}},
    {ITEM_PETAYA_BERRY,  { 0,  1,  2}},
    {ITEM_APICOT_BERRY,  { 0,  1,  2}},
};

// The reward room's item (MP Up, PP Down and Rare Candy are only found here).
static const struct RandomDungeonRewardItem sPetalburgWoodsRewardItems[] =
{
    // Common: side-puzzle prizes only (the reward room never gives these).
    {ITEM_RARE_CANDY,    1, REWARD_TIER_COMMON,    6},
    {ITEM_ELIXIR,        1, REWARD_TIER_COMMON,    6}, // MP Up
    {ITEM_PP_UP,         1, REWARD_TIER_COMMON,    6}, // PP Down
    {ITEM_ULTRA_BALL,    3, REWARD_TIER_COMMON,    6},
    {ITEM_REVIVE,        2, REWARD_TIER_COMMON,    6},
    {ITEM_SUPER_ETHER,   2, REWARD_TIER_COMMON,    6}, // (Sell-only items aren't prizes.)
    {ITEM_HP_UP,         1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_PROTEIN,       1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_IRON,          1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_CALCIUM,       1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_ZINC,          1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_CARBOS,        1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_MIRACLE_SEED,  1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_SILVER_POWDER, 1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_MAX_REVIVE,    1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_SCOPE_LENS,    1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_RARE_CANDY,    1, REWARD_TIER_UNCOMMON,  6}, // More in longer dungeons (user: 1 for 3-5 floors, 2 for 4-7, 3+ beyond).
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
    {SPECIES_GLOOM,     REWARD_TIER_COMMON},   // Lv. 21+
    {SPECIES_SWELLOW,   REWARD_TIER_COMMON},   // Lv. 22+
    {SPECIES_NOCTOWL,   REWARD_TIER_COMMON},   // Lv. 22+
    {SPECIES_ARIADOS,   REWARD_TIER_COMMON},   // Lv. 22+
    {SPECIES_HERACROSS, REWARD_TIER_UNCOMMON},
    {SPECIES_PINSIR,    REWARD_TIER_UNCOMMON},
    {SPECIES_MIGHTYENA, REWARD_TIER_UNCOMMON}, // Lv. 25
    {SPECIES_BRELOOM,   REWARD_TIER_UNCOMMON}, // Lv. 25
    {SPECIES_BELLOSSOM, REWARD_TIER_RARE},
    {SPECIES_VILEPLUME, REWARD_TIER_RARE},     // Lv. 21+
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
    {ITEM_REPEL,         { 7,  6,  3}}, // Repels everywhere (user's call); stronger ones get likelier deeper. Every one can turn up on the first floor, so none is a side-puzzle prize.
    {ITEM_SUPER_REPEL,   { 2,  5,  5}},
    {ITEM_MAX_REPEL,     { 1,  2,  4}},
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
    // Common: side-puzzle prizes only (the reward room never gives these).
    {ITEM_RARE_CANDY,    1, REWARD_TIER_COMMON,    6},
    {ITEM_ELIXIR,        1, REWARD_TIER_COMMON,    6}, // MP Up
    {ITEM_PP_UP,         1, REWARD_TIER_COMMON,    6}, // PP Down
    {ITEM_SUPER_ETHER,   2, REWARD_TIER_COMMON,    6},
    {ITEM_ULTRA_BALL,    3, REWARD_TIER_COMMON,    6},
    {ITEM_HP_UP,         1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_PROTEIN,       1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_IRON,          1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_CALCIUM,       1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_ZINC,          1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_CARBOS,        1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_HARD_STONE,    1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_MAX_REVIVE,    1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_SCOPE_LENS,    1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_RARE_CANDY,    2, REWARD_TIER_UNCOMMON,  6}, // More in longer dungeons (user: 1 for 3-5 floors, 2 for 4-7, 3+ beyond).
    {ITEM_KINGS_ROCK,    1, REWARD_TIER_UNCOMMON,  6}, // Rocky dungeons only.
    {ITEM_HYPER_ETHER,   1, REWARD_TIER_UNCOMMON,  6},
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
    {SPECIES_HARIYAMA,   REWARD_TIER_UNCOMMON}, // Lv. 35
    {SPECIES_LAIRON,     REWARD_TIER_RARE},
    {SPECIES_METANG,     REWARD_TIER_RARE},     // Lv. 30+
    {SPECIES_ALAKAZAM,   REWARD_TIER_RARE},
    {SPECIES_EXPLOUD,    REWARD_TIER_RARE},     // Lv. 34+
    {SPECIES_CROBAT,     REWARD_TIER_RARE},     // Lv. 35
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

// Fiery Path. Evolved forms appear from the level they evolve at.
static const struct RandomDungeonWildMon sFieryPathWildMons[] =
{
    {SPECIES_NUMEL,    12, 0},
    {SPECIES_SLUGMA,   12, 0},
    {SPECIES_KOFFING,  10, 0},
    {SPECIES_GEODUDE,  10, 0},
    {SPECIES_TORKOAL,   8, 0},
    {SPECIES_GRIMER,    8, 0},
    {SPECIES_MACHOP,    8, 0},
    {SPECIES_GASTLY,    7, 0},
    {SPECIES_MAGBY,     6, 0},
    {SPECIES_ONIX,      5, 0},
    {SPECIES_GRAVELER,  3, 0}, // Lv. 24+
    {SPECIES_HAUNTER,   3, 0}, // Lv. 23+
    {SPECIES_MAGMAR,    2, 0}, // Lv. 30+
};

//                                   First  Middle  Last floor
static const struct RandomDungeonItem sFieryPathItems[] =
{
    {ITEM_POTION,        {14,  8,  3}},
    {ITEM_POKE_BALL,     {12,  6,  2}},
    {ITEM_ETHER,         {10, 10,  6}},
    {ITEM_BURN_HEAL,     {10,  6,  3}},
    {ITEM_RAWST_BERRY,   { 8,  5,  2}},
    {ITEM_REPEL,         { 4,  3,  2}}, // Repels everywhere (user's call); stronger ones get likelier deeper. Every one can turn up on the first floor, so none is a side-puzzle prize.
    {ITEM_SUPER_REPEL,   { 6,  6,  5}},
    {ITEM_MAX_REPEL,     { 2,  4,  5}},
    {ITEM_ESCAPE_ROPE,   { 3,  3,  2}},
    {ITEM_SUPER_POTION,  { 6, 10,  8}},
    {ITEM_GREAT_BALL,    { 4,  8,  8}},
    {ITEM_SUPER_ETHER,   { 0,  4,  6}},
    {ITEM_HYPER_POTION,  { 0,  1,  4}},
    {ITEM_REVIVE,        { 0,  2,  5}},
    {ITEM_ULTRA_BALL,    { 0,  2,  5}},
    {ITEM_CHARCOAL,      { 0,  2,  3}},
    {ITEM_HEAT_ROCK,     { 0,  1,  2}},
    {ITEM_FIRE_STONE,    { 0,  1,  2}}, // Fiery Path's evolution stone.
};

static const struct RandomDungeonRewardItem sFieryPathRewardItems[] =
{
    // Common: side-puzzle prizes only (the reward room never gives these).
    {ITEM_RARE_CANDY,    1, REWARD_TIER_COMMON,    6},
    {ITEM_ELIXIR,        1, REWARD_TIER_COMMON,    6}, // MP Up
    {ITEM_PP_UP,         1, REWARD_TIER_COMMON,    6}, // PP Down
    {ITEM_ULTRA_BALL,    3, REWARD_TIER_COMMON,    6},
    {ITEM_REVIVE,        2, REWARD_TIER_COMMON,    6},
    {ITEM_HP_UP,         1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_PROTEIN,       1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_IRON,          1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_CALCIUM,       1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_ZINC,          1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_CARBOS,        1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_CHARCOAL,      1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_HEAT_ROCK,     1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_MAX_REVIVE,    1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_SCOPE_LENS,    1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_RARE_CANDY,    2, REWARD_TIER_UNCOMMON,  6}, // More in longer dungeons (user: 1 for 3-5 floors, 2 for 4-7, 3+ beyond).
    {ITEM_KINGS_ROCK,    1, REWARD_TIER_UNCOMMON,  6}, // Rocky dungeons only.
    {ITEM_HYPER_ETHER,   1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_PP_MAX,        1, REWARD_TIER_RARE,      1}, // PP Min
    {ITEM_FIRE_STONE,    1, REWARD_TIER_RARE,      1},
    {ITEM_MAX_ELIXIR,    1, REWARD_TIER_VERY_RARE, 1}, // MP Max
    {ITEM_LEFTOVERS,     1, REWARD_TIER_VERY_RARE, 1},
};

// Each only appears from the level it evolves at, so the late ones (Magcargo,
// Muk, Weezing) only turn up for strong parties.
static const struct RandomDungeonRewardMon sFieryPathRewardMons[] =
{
    {SPECIES_TORKOAL,  REWARD_TIER_COMMON},
    {SPECIES_GRAVELER, REWARD_TIER_COMMON},
    {SPECIES_HAUNTER,  REWARD_TIER_COMMON},
    {SPECIES_MAGMAR,   REWARD_TIER_COMMON},
    {SPECIES_ONIX,     REWARD_TIER_COMMON},
    {SPECIES_MACHOKE,  REWARD_TIER_COMMON},   // Lv. 22+
    {SPECIES_CAMERUPT, REWARD_TIER_UNCOMMON}, // Lv. 30+
    {SPECIES_STEELIX,  REWARD_TIER_UNCOMMON},
    {SPECIES_MACHAMP,  REWARD_TIER_UNCOMMON}, // Lv. 22+
    {SPECIES_MAGCARGO, REWARD_TIER_RARE},     // Lv. 38+
    {SPECIES_MUK,      REWARD_TIER_RARE},     // Lv. 38+
    {SPECIES_WEEZING,  REWARD_TIER_RARE},     // Lv. 40
};

static const struct RandomDungeonTrainer sFieryPathTrainers[] =
{
    {RANDOM_DUNGEON_FIERY_1,  OBJ_EVENT_GFX_MAN_5}, // Kindlers.
    {RANDOM_DUNGEON_FIERY_2,  OBJ_EVENT_GFX_MAN_5},
    {RANDOM_DUNGEON_FIERY_3,  OBJ_EVENT_GFX_MAN_5},
    {RANDOM_DUNGEON_FIERY_4,  OBJ_EVENT_GFX_HIKER},
    {RANDOM_DUNGEON_FIERY_5,  OBJ_EVENT_GFX_HIKER},
    {RANDOM_DUNGEON_FIERY_6,  OBJ_EVENT_GFX_BLACK_BELT},
    {RANDOM_DUNGEON_FIERY_7,  OBJ_EVENT_GFX_EXPERT_F},
    {RANDOM_DUNGEON_FIERY_8,  OBJ_EVENT_GFX_HEX_MANIAC},
    {RANDOM_DUNGEON_FIERY_9,  OBJ_EVENT_GFX_PICNICKER},
    {RANDOM_DUNGEON_FIERY_10, OBJ_EVENT_GFX_CAMPER},
};

// Route 111's desert ruins (the user's pool). Evolved forms appear from the
// level they evolve at.
static const struct RandomDungeonWildMon sDesertWildMons[] =
{
    {SPECIES_TRAPINCH,  14, 0},
    {SPECIES_SANDSHREW, 14, 0},
    {SPECIES_CACNEA,    12, 0},
    {SPECIES_BALTOY,    12, 0},
    {SPECIES_DUNSPARCE,  6, 0},
    {SPECIES_SANDSLASH,  5, 0}, // Lv. 24+
    {SPECIES_VIBRAVA,    4, 0}, // Lv. 21+
    {SPECIES_CACTURNE,   4, 0}, // Lv. 20+
};

//                                   First  Middle  Last floor
static const struct RandomDungeonItem sDesertItems[] =
{
    {ITEM_SUPER_POTION,  {14, 10,  6}},
    {ITEM_GREAT_BALL,    {10,  8,  5}},
    {ITEM_ETHER,         {10,  6,  3}},
    {ITEM_STARDUST,      {12,  8,  4}},
    {ITEM_PARALYZE_HEAL, { 6,  4,  2}},
    {ITEM_REPEL,         { 4,  3,  2}}, // Repels everywhere (user's call); stronger ones get likelier deeper. Every one can turn up on the first floor, so none is a side-puzzle prize.
    {ITEM_SUPER_REPEL,   { 6,  6,  5}},
    {ITEM_MAX_REPEL,     { 2,  4,  5}},
    {ITEM_ESCAPE_ROPE,   { 3,  3,  2}},
    {ITEM_SUPER_ETHER,   { 4,  8,  8}},
    {ITEM_HYPER_POTION,  { 0,  4,  6}},
    {ITEM_ULTRA_BALL,    { 0,  4,  6}},
    {ITEM_REVIVE,        { 0,  3,  5}},
    {ITEM_STAR_PIECE,    { 0,  3,  5}},
    {ITEM_SOFT_SAND,     { 0,  2,  3}},
    {ITEM_SMOOTH_ROCK,   { 0,  1,  2}},
    {ITEM_ROOT_FOSSIL,   { 0,  0,  1}},
    {ITEM_CLAW_FOSSIL,   { 0,  0,  1}},
};

static const struct RandomDungeonRewardItem sDesertRewardItems[] =
{
    // Common: side-puzzle prizes only (the reward room never gives these).
    {ITEM_RARE_CANDY,    1, REWARD_TIER_COMMON,    6},
    {ITEM_ELIXIR,        1, REWARD_TIER_COMMON,    6}, // MP Up
    {ITEM_PP_UP,         1, REWARD_TIER_COMMON,    6}, // PP Down
    {ITEM_ULTRA_BALL,    3, REWARD_TIER_COMMON,    6},
    {ITEM_SUPER_ETHER,   2, REWARD_TIER_COMMON,    6},
    {ITEM_HP_UP,         1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_PROTEIN,       1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_IRON,          1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_CALCIUM,       1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_ZINC,          1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_CARBOS,        1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_SOFT_SAND,     1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_SMOOTH_ROCK,   1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_MAX_REVIVE,    1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_SCOPE_LENS,    1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_RARE_CANDY,    2, REWARD_TIER_UNCOMMON,  6}, // More in longer dungeons (user: 1 for 3-5 floors, 2 for 4-7, 3+ beyond).
    {ITEM_HYPER_ETHER,   1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_PP_MAX,        1, REWARD_TIER_RARE,      2}, // PP Min
    {ITEM_ROOT_FOSSIL,   1, REWARD_TIER_RARE,      1},
    {ITEM_CLAW_FOSSIL,   1, REWARD_TIER_RARE,      1},
    {ITEM_MAX_ELIXIR,    1, REWARD_TIER_VERY_RARE, 1}, // MP Max
    {ITEM_LEFTOVERS,     1, REWARD_TIER_VERY_RARE, 1},
};

// The user's picks (Claydol, Flygon) are the rarer prizes; evolved forms of the
// dungeon's wild Pokémon fill the common tier.
static const struct RandomDungeonRewardMon sDesertRewardMons[] =
{
    {SPECIES_SANDSLASH, REWARD_TIER_COMMON},   // Lv. 24+
    {SPECIES_CACTURNE,  REWARD_TIER_COMMON},   // Lv. 20+
    {SPECIES_VIBRAVA,   REWARD_TIER_COMMON},   // Lv. 21+
    {SPECIES_DUNSPARCE, REWARD_TIER_COMMON},
    {SPECIES_CLAYDOL,   REWARD_TIER_UNCOMMON},
    {SPECIES_FLYGON,    REWARD_TIER_RARE},     // Lv. 42+
};

static const struct RandomDungeonTrainer sDesertTrainers[] =
{
    {RANDOM_DUNGEON_DESERT_1,  OBJ_EVENT_GFX_MANIAC}, // Ruin Maniacs.
    {RANDOM_DUNGEON_DESERT_2,  OBJ_EVENT_GFX_MANIAC},
    {RANDOM_DUNGEON_DESERT_3,  OBJ_EVENT_GFX_HIKER},
    {RANDOM_DUNGEON_DESERT_4,  OBJ_EVENT_GFX_HIKER},
    {RANDOM_DUNGEON_DESERT_5,  OBJ_EVENT_GFX_PICNICKER},
    {RANDOM_DUNGEON_DESERT_6,  OBJ_EVENT_GFX_CAMPER},
    {RANDOM_DUNGEON_DESERT_7,  OBJ_EVENT_GFX_EXPERT_M},
    {RANDOM_DUNGEON_DESERT_8,  OBJ_EVENT_GFX_WOMAN_5}, // Parasol Lady.
    {RANDOM_DUNGEON_DESERT_9,  OBJ_EVENT_GFX_PSYCHIC_M},
    {RANDOM_DUNGEON_DESERT_10, OBJ_EVENT_GFX_PICNICKER},
};

// New Mauville Depths (the user's pool). Evolved forms appear from the level
// they evolve at; Raichu (a Thunder Stone away) is the rarest.
static const struct RandomDungeonWildMon sNewMauvilleWildMons[] =
{
    {SPECIES_MAGNEMITE,  14, 0},
    {SPECIES_VOLTORB,    14, 0},
    {SPECIES_ELECTRIKE,  12, 0},
    {SPECIES_GRIMER,     10, 0},
    {SPECIES_PIKACHU,     8, 0},
    {SPECIES_PLUSLE,      5, 0},
    {SPECIES_MINUN,       5, 0},
    {SPECIES_ELEKID,      5, 0},
    {SPECIES_MAGNETON,    4, 0}, // Lv. 20+
    {SPECIES_ELECTRODE,   4, 0}, // Lv. 30+
    {SPECIES_MANECTRIC,   4, 0}, // Lv. 26+
    {SPECIES_ELECTABUZZ,  3, 0}, // Lv. 30+
    {SPECIES_MUK,         2, 0}, // Lv. 38+
    {SPECIES_RAICHU,      1, 0},
};

//                                   First  Middle  Last floor
static const struct RandomDungeonItem sNewMauvilleItems[] =
{
    {ITEM_SUPER_POTION,  {14, 10,  6}},
    {ITEM_GREAT_BALL,    {10,  8,  5}},
    {ITEM_PARALYZE_HEAL, {10,  6,  3}}, // Everything down here paralyzes.
    {ITEM_ETHER,         { 8,  5,  2}},
    {ITEM_STARDUST,      { 8,  6,  3}},
    {ITEM_REPEL,         { 4,  3,  2}}, // Repels everywhere (user's call); stronger ones get likelier deeper. Every one can turn up on the first floor, so none is a side-puzzle prize.
    {ITEM_SUPER_REPEL,   { 6,  6,  5}},
    {ITEM_MAX_REPEL,     { 2,  4,  5}},
    {ITEM_ESCAPE_ROPE,   { 3,  3,  2}},
    {ITEM_SUPER_ETHER,   { 4,  8,  8}},
    {ITEM_HYPER_POTION,  { 0,  4,  6}},
    {ITEM_ULTRA_BALL,    { 0,  4,  6}},
    {ITEM_REVIVE,        { 0,  3,  5}},
    {ITEM_WACAN_BERRY,   { 0,  3,  3}}, // User's pick, though it's a later-gen item.
    {ITEM_MAGNET,        { 0,  2,  3}},
    {ITEM_NUGGET,        { 0,  1,  3}},
    {ITEM_THUNDER_STONE, { 0,  1,  2}},
};

static const struct RandomDungeonRewardItem sNewMauvilleRewardItems[] =
{
    // Common: side-puzzle prizes only (the reward room never gives these).
    {ITEM_RARE_CANDY,    1, REWARD_TIER_COMMON,    6},
    {ITEM_ELIXIR,        1, REWARD_TIER_COMMON,    6}, // MP Up
    {ITEM_PP_UP,         1, REWARD_TIER_COMMON,    6}, // PP Down
    {ITEM_ULTRA_BALL,    3, REWARD_TIER_COMMON,    6},
    {ITEM_SUPER_ETHER,   2, REWARD_TIER_COMMON,    6},
    {ITEM_HP_UP,         1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_PROTEIN,       1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_IRON,          1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_CALCIUM,       1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_ZINC,          1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_CARBOS,        1, REWARD_TIER_UNCOMMON,  1},
    {ITEM_MAGNET,        1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_MAX_REVIVE,    1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_SCOPE_LENS,    1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_RARE_CANDY,    2, REWARD_TIER_UNCOMMON,  6}, // More in longer dungeons (user: 1 for 3-5 floors, 2 for 4-7, 3+ beyond).
    {ITEM_HYPER_ETHER,   1, REWARD_TIER_UNCOMMON,  6},
    {ITEM_PP_MAX,        1, REWARD_TIER_RARE,      1}, // PP Min
    {ITEM_THUNDER_STONE, 1, REWARD_TIER_RARE,      1},
    {ITEM_MAX_ELIXIR,    1, REWARD_TIER_VERY_RARE, 1}, // MP Max
    {ITEM_LEFTOVERS,     1, REWARD_TIER_VERY_RARE, 1},
};

// The user's picks. Muk only turns up for strong parties (Lv. 38+).
static const struct RandomDungeonRewardMon sNewMauvilleRewardMons[] =
{
    {SPECIES_MAGNETON,  REWARD_TIER_COMMON},
    {SPECIES_ELECTRODE, REWARD_TIER_COMMON},   // Lv. 30+
    {SPECIES_MANECTRIC, REWARD_TIER_COMMON},   // Lv. 26+
    {SPECIES_RAICHU,    REWARD_TIER_UNCOMMON},
    {SPECIES_ELECTABUZZ, REWARD_TIER_UNCOMMON}, // Lv. 30+
    {SPECIES_MUK,       REWARD_TIER_RARE},     // Lv. 38+
};

static const struct RandomDungeonTrainer sNewMauvilleTrainers[] =
{
    {RANDOM_DUNGEON_NEW_MAUVILLE_1,  OBJ_EVENT_GFX_MAN_5}, // Guitarists.
    {RANDOM_DUNGEON_NEW_MAUVILLE_2,  OBJ_EVENT_GFX_MAN_5},
    {RANDOM_DUNGEON_NEW_MAUVILLE_3,  OBJ_EVENT_GFX_HIKER}, // Ruin Maniacs.
    {RANDOM_DUNGEON_NEW_MAUVILLE_4,  OBJ_EVENT_GFX_HIKER},
    {RANDOM_DUNGEON_NEW_MAUVILLE_5,  OBJ_EVENT_GFX_HIKER},
    {RANDOM_DUNGEON_NEW_MAUVILLE_6,  OBJ_EVENT_GFX_MANIAC},
    {RANDOM_DUNGEON_NEW_MAUVILLE_7,  OBJ_EVENT_GFX_SCHOOL_KID_M},
    {RANDOM_DUNGEON_NEW_MAUVILLE_8,  OBJ_EVENT_GFX_GIRL_3},
    {RANDOM_DUNGEON_NEW_MAUVILLE_9,  OBJ_EVENT_GFX_EXPERT_F},
    {RANDOM_DUNGEON_NEW_MAUVILLE_10, OBJ_EVENT_GFX_MAN_3}, // Cooltrainer.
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
        .waterMons = sPetalburgWoodsWaterMons,
        .numWaterMons = ARRAY_COUNT(sPetalburgWoodsWaterMons),
        .fishingMons = sPetalburgWoodsFishingMons,
        .numFishingMons = ARRAY_COUNT(sPetalburgWoodsFishingMons),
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
        .rewardY = 21,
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
        .darkFromFloor = 2, // User's call: the first floor is lit, the rest need Flash (or the Flashlight).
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
    [RANDOM_DUNGEON_FIERY_PATH] =
    {
        .floorLayout = LAYOUT_RANDOM_DUNGEON_FIERY_PATH,
        .mapGroup = MAP_GROUP(MAP_RANDOM_DUNGEON_FIERY_PATH),
        .mapNum = MAP_NUM(MAP_RANDOM_DUNGEON_FIERY_PATH),
        .minFloors = 4,
        .maxFloors = 7,
        .minGridWidth = 3,
        .maxGridWidth = 4,
        .minGridHeight = 2,
        .maxGridHeight = 3,
        .theme = &sVolcanicTheme,
        .stairsScript = RandomDungeon_FieryPath_EventScript_CaveDown,
        .entranceScript = RandomDungeon_FieryPath_EventScript_CaveBack,
        .trainerScript = RandomDungeon_FieryPath_EventScript_Trainer,
        .allowDig = TRUE,
        .wildMons = sFieryPathWildMons,
        .numWildMons = ARRAY_COUNT(sFieryPathWildMons),
        .encounterRate = 10, // Pokémon can be met anywhere in the tunnels, like in a cave.
        .minLevel = 15,
        .maxLevel = 35,
        .items = sFieryPathItems,
        .numItems = ARRAY_COUNT(sFieryPathItems),
        .minItemsPerFloor = 2,
        .maxItemsPerFloor = 4,
        .trainers = sFieryPathTrainers,
        .numTrainers = ARRAY_COUNT(sFieryPathTrainers),
        .minTrainersPerFloor = 1,
        .maxTrainersPerFloor = 3,
        .rewardMapGroup = MAP_GROUP(MAP_RANDOM_DUNGEON_FIERY_PATH_REWARD),
        .rewardMapNum = MAP_NUM(MAP_RANDOM_DUNGEON_FIERY_PATH_REWARD),
        .rewardX = 12,
        .rewardY = 16,
        .rewardItems = sFieryPathRewardItems,
        .numRewardItems = ARRAY_COUNT(sFieryPathRewardItems),
        .rewardMons = sFieryPathRewardMons,
        .numRewardMons = ARRAY_COUNT(sFieryPathRewardMons),
        // The side tunnel in the rock face north of Fiery Path's south entrance.
        .entranceMapGroup = MAP_GROUP(MAP_FIERY_PATH),
        .entranceMapNum = MAP_NUM(MAP_FIERY_PATH),
        .exitX = 25,
        .exitY = 20,
    },
    [RANDOM_DUNGEON_DESERT] =
    {
        .floorLayout = LAYOUT_RANDOM_DUNGEON_DESERT,
        .mapGroup = MAP_GROUP(MAP_RANDOM_DUNGEON_DESERT),
        .mapNum = MAP_NUM(MAP_RANDOM_DUNGEON_DESERT),
        .minFloors = 4,
        .maxFloors = 7,
        .minGridWidth = 3,
        .maxGridWidth = 4,
        .minGridHeight = 2,
        .maxGridHeight = 3,
        .theme = &sDesertTheme,
        .stairsScript = RandomDungeon_Desert_EventScript_LadderDown,
        .entranceScript = RandomDungeon_Desert_EventScript_LadderUp,
        .trainerScript = RandomDungeon_Desert_EventScript_Trainer,
        .allowDig = TRUE,
        .wildMons = sDesertWildMons,
        .numWildMons = ARRAY_COUNT(sDesertWildMons),
        .encounterRate = 10, // Pokémon can be met anywhere on the sand, like in a cave.
        .minLevel = 20,
        .maxLevel = 40,
        .items = sDesertItems,
        .numItems = ARRAY_COUNT(sDesertItems),
        .minItemsPerFloor = 2,
        .maxItemsPerFloor = 4,
        .trainers = sDesertTrainers,
        .numTrainers = ARRAY_COUNT(sDesertTrainers),
        .minTrainersPerFloor = 1,
        .maxTrainersPerFloor = 3,
        .rewardMapGroup = MAP_GROUP(MAP_RANDOM_DUNGEON_DESERT_REWARD),
        .rewardMapNum = MAP_NUM(MAP_RANDOM_DUNGEON_DESERT_REWARD),
        .rewardX = 12,
        .rewardY = 16,
        .rewardItems = sDesertRewardItems,
        .numRewardItems = ARRAY_COUNT(sDesertRewardItems),
        .rewardMons = sDesertRewardMons,
        .numRewardMons = ARRAY_COUNT(sDesertRewardMons),
        // The half-buried ruin in Route 111's desert (the sandstorm keeps
        // everyone without Go-Goggles out).
        .entranceMapGroup = MAP_GROUP(MAP_ROUTE111),
        .entranceMapNum = MAP_NUM(MAP_ROUTE111),
        .exitX = 34,
        .exitY = 74,
    },
    [RANDOM_DUNGEON_NEW_MAUVILLE] =
    {
        .floorLayout = LAYOUT_RANDOM_DUNGEON_NEW_MAUVILLE,
        .mapGroup = MAP_GROUP(MAP_RANDOM_DUNGEON_NEW_MAUVILLE),
        .mapNum = MAP_NUM(MAP_RANDOM_DUNGEON_NEW_MAUVILLE),
        .minFloors = 4,
        .maxFloors = 7,
        .minGridWidth = 3,
        .maxGridWidth = 4,
        .minGridHeight = 2,
        .maxGridHeight = 3,
        .theme = &sFacilityTheme,
        .stairsScript = RandomDungeon_NewMauville_EventScript_HatchDown,
        .entranceScript = RandomDungeon_NewMauville_EventScript_LadderUp,
        .trainerScript = RandomDungeon_NewMauville_EventScript_Trainer,
        .allowDig = TRUE,
        .wildMons = sNewMauvilleWildMons,
        .numWildMons = ARRAY_COUNT(sNewMauvilleWildMons),
        .encounterRate = 10, // Pokémon can be met anywhere in the halls, like in New Mauville.
        .minLevel = 25,
        .maxLevel = 45,
        .items = sNewMauvilleItems,
        .numItems = ARRAY_COUNT(sNewMauvilleItems),
        .minItemsPerFloor = 2,
        .maxItemsPerFloor = 4,
        .trainers = sNewMauvilleTrainers,
        .numTrainers = ARRAY_COUNT(sNewMauvilleTrainers),
        .minTrainersPerFloor = 1,
        .maxTrainersPerFloor = 3,
        .rewardMapGroup = MAP_GROUP(MAP_RANDOM_DUNGEON_NEW_MAUVILLE_REWARD),
        .rewardMapNum = MAP_NUM(MAP_RANDOM_DUNGEON_NEW_MAUVILLE_REWARD),
        .rewardX = 12,
        .rewardY = 16,
        .rewardItems = sNewMauvilleRewardItems,
        .numRewardItems = ARRAY_COUNT(sNewMauvilleRewardItems),
        .rewardMons = sNewMauvilleRewardMons,
        .numRewardMons = ARRAY_COUNT(sNewMauvilleRewardMons),
        // The pit in New Mauville's unfinished wing, behind the generator room.
        .entranceMapGroup = MAP_GROUP(MAP_NEW_MAUVILLE_INSIDE),
        .entranceMapNum = MAP_NUM(MAP_NEW_MAUVILLE_INSIDE),
        .exitX = 48,
        .exitY = 7,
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

static u32 FindStairsSpots(const struct RandomDungeonTheme *theme, u32 chunk, u32 pass, u8 *candidates);

// The way on is in the chunk farthest from the start. A cave mouth cut in a
// rock face goes in the farthest chunk that has rock round a spot for it
// (else it would hang off the end of a face).
static void FindExitChunk(const struct RandomDungeonTheme *theme, struct FloorPlan *plan)
{
    u8 spots[RANDOM_DUNGEON_CHUNK_CELLS * RANDOM_DUNGEON_CHUNK_CELLS];
    s32 bestWithFace = -1;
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
        if (theme->stairsWidth == 1 && !theme->stairsOnFloor && chunk != plan->start
         && (bestWithFace < 0 || dist[chunk] > dist[bestWithFace]) && FindStairsSpots(theme, chunk, 1, spots) > 0)
            bestWithFace = chunk;
        for (side = 0; side < SIDE_COUNT; side++)
        {
            if ((plan->links[chunk] & (1 << side)) && GetNeighborChunk(chunk, side, &neighbor) && dist[neighbor] == 0xFF)
            {
                dist[neighbor] = dist[chunk] + 1;
                queue[tail++] = neighbor;
            }
        }
    }
    if (bestWithFace >= 0)
        plan->exit = bestWithFace;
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

// Whether a block of tiles overlaps the way in or the ground in front of it.
static bool32 OverlapsEntrance(const struct RandomDungeonTheme *theme, s32 x, s32 y, s32 w, s32 h)
{
    s32 left = sEntranceX - theme->entranceMouthX;
    s32 top = sEntranceY - (theme->entranceHeight - 1);

    if (sEntranceX < 0)
        return FALSE;
    return x < left + theme->entranceWidth && left < x + w
        && y < sEntranceY + 2 && top < y + h;
}

// A wall cell with open ground below it, inside the exit chunk.
// Whether a wall cell is in the middle of a straight rock face: rock beside
// it and above, open ground in front of all three. A one-tile cave mouth is
// cut in its left tile, so it would hang off the end of a face or a thin ledge
// otherwise.
// strict also asks for open ground in front of the rock beside it, so the
// face runs straight on both sides.
static bool32 IsMidFace(const struct RandomDungeonTheme *theme, s32 cellX, s32 cellY, bool32 strict)
{
    s32 dx;

    for (dx = -1; dx <= 1; dx++)
    {
        if (!IsWallCell(theme, cellX + dx, cellY) || !IsWallCell(theme, cellX + dx, cellY - 1)
         || (strict && IsWallCell(theme, cellX + dx, cellY + 1)))
            return FALSE;
    }
    return TRUE;
}

// Collects the spots in a chunk the way down could go on the given pass
// (see PlaceStairs); returns how many.
static u32 FindStairsSpots(const struct RandomDungeonTheme *theme, u32 chunk, u32 pass, u8 *candidates)
{
    s32 baseX = (chunk % sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;
    s32 baseY = (chunk / sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;
    u32 numCandidates = 0;
    s32 cx, cy;

    for (cy = 0; cy < RANDOM_DUNGEON_CHUNK_CELLS - 1; cy++)
    {
        for (cx = 1; cx < RANDOM_DUNGEON_CHUNK_CELLS - 1; cx++)
        {
            // (The way in is drawn already; its rock isn't somewhere to dig into.)
            if (OverlapsEntrance(theme, (baseX + cx) * RANDOM_DUNGEON_CELL_SIZE, (baseY + cy) * RANDOM_DUNGEON_CELL_SIZE,
                                 RANDOM_DUNGEON_CELL_SIZE, RANDOM_DUNGEON_CELL_SIZE * 2))
                continue;
            if (theme->stairsOnFloor)
            {
                // Inside the chunk's ring, on open ground the player can stand below.
                if (cy > 0 && !IsWallCell(theme, baseX + cx, baseY + cy))
                    candidates[numCandidates++] = cy * RANDOM_DUNGEON_CHUNK_CELLS + cx;
            }
            else if (IsWallCell(theme, baseX + cx, baseY + cy) && !IsWallCell(theme, baseX + cx, baseY + cy + 1)
                  && (pass == 2 || theme->stairsWidth != 1 || IsMidFace(theme, baseX + cx, baseY + cy, pass == 0)))
            {
                candidates[numCandidates++] = cy * RANDOM_DUNGEON_CHUNK_CELLS + cx;
            }
        }
    }
    return numCandidates;
}

static void PlaceStairs(const struct RandomDungeonTheme *theme, u32 chunk)
{
    s32 baseX = (chunk % sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;
    s32 baseY = (chunk / sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;
    u8 candidates[RANDOM_DUNGEON_CHUNK_CELLS * RANDOM_DUNGEON_CHUNK_CELLS];
    u32 numCandidates = 0;
    s32 cx, cy;
    u32 pass;

    // A straight face if the chunk has one, else rock round the spot, else any
    // wall above open ground.
    for (pass = 0; pass < 3 && numCandidates == 0; pass++)
        numCandidates = FindStairsSpots(theme, chunk, pass, candidates);
    if (numCandidates == 0) // Every chunk has wall above open ground, but just in case.
        candidates[numCandidates++] = RANDOM_DUNGEON_DOOR_CELL_START;

    cx = candidates[DungeonRandom() % numCandidates];
    cy = cx / RANDOM_DUNGEON_CHUNK_CELLS;
    cx %= RANDOM_DUNGEON_CHUNK_CELLS;
    theme->placeStairs((baseX + cx) * RANDOM_DUNGEON_CELL_SIZE, (baseY + cy) * RANDOM_DUNGEON_CELL_SIZE);
}

// Ground that can be walked on (not a wall, and not a pond, which is a level below).
static bool32 IsOpenTile(s32 x, s32 y)
{
    u16 tile;

    if (x < 0 || y < 0 || x >= GetFloorWidth() || y >= GetFloorHeight())
        return FALSE;
    tile = *GetTile(x, y);
    return UNPACK_COLLISION(tile) == 0 && UNPACK_ELEVATION(tile) != 1;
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
static bool32 TryPlaceEntrance(const struct RandomDungeonTheme *theme, u32 chunk, s32 margin)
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
        // (like the leafy edge above a tree) is drawn under the rock; with a
        // margin, a tile of open ground all round too, so it doesn't run into
        // a wall or a tree.
        for (dy = -margin; dy <= h && clear; dy++)
            for (dx = -margin; dx < w + margin && clear; dx++)
                clear = IsOpenTile(x + dx, y + dy);
        if (!clear)
            continue;

        for (dy = 0; dy < h; dy++)
        {
            for (dx = 0; dx < w; dx++)
            {
                u16 entranceTile = theme->entranceTiles[dy * w + dx];

                if (theme->objectOnFloor != NULL)
                    entranceTile = (entranceTile & ~MAPGRID_METATILE_ID_MASK)
                                 | theme->objectOnFloor(x + dx, y + dy, entranceTile & MAPGRID_METATILE_ID_MASK);
                saved[dy * w + dx] = *GetTile(x + dx, y + dy);
                *GetTile(x + dx, y + dy) = entranceTile;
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
    s32 margin;

    // With room to spare round it if any chunk has that, else without.
    for (margin = 1; margin >= 0; margin--)
    {
        for (i = 0; i < numChunks; i++)
        {
            plan->start = (first + i) % numChunks;
            if (TryPlaceEntrance(theme, plan->start, margin))
                return;
        }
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
// A puzzle room is generated rather than drawn, so it can be shaped round its
// puzzle. It's laid out in cells (2x2 tiles, like the chunks): a winding path
// joins its doorways, the puzzle is an irregular patch of ground off the path,
// and every other cell is wall (trees or rock), drawn by the theme like any
// other. The puzzle's tiles are laid over the ground once the walls are drawn,
// and redrawn as it changes.
//
// Gates (forest): the patch is a clearing shut in by trees, entered at one
// spot. Every switch (a flower patch) flips every gate: raised ones (bushes)
// sink into tufts of grass and sunken ones rise. The prize, or the hollow in a
// tree that leads down, is at the far end.
// Cracked floor (cave): the patch is a field of rubble with a winding crack
// through it, which only touches the path at its two ends. Each cracked tile
// breaks into a hole once the player steps off it; stepping on every one
// crumbles the boulder sealing a nook in the rock, which holds the prize or
// the ladder down. Walking into a hole drops the player back where they came
// in, to try again.
//
// A solved puzzle stays solved all day (gates stay down, the boulder stays
// gone); leaving a room unsolved puts it back as it was.
// ---------------------------------------------------------------------------

#define ROOM_CELLS  RANDOM_DUNGEON_CHUNK_CELLS
#define ROOM_TILES  RANDOM_DUNGEON_CHUNK_SIZE
#define PUZZLE_NONE 0xFF
#define MAX_CRACKED 64 // Bits of progress saved (RandomDungeonPuzzleProgress.visited).

#define METATILE_Forest_Bush       0x00F
// A bush right above a tree, with the top of the tree in front of it.
#define METATILE_Forest_Bush_TreeLeft   0x35E
#define METATILE_Forest_Bush_TreeRight  0x35F
#define METATILE_Forest_MossyRock  0x2C1
#define METATILE_Forest_Flowers    0x004
#define METATILE_Cave_Rubble       0x202
#define METATILE_Cave_Rubble2      0x203
#define METATILE_Cave_Boulder      0x250
// The desert's quicksand (Mirage Tower tileset, drawn for its puzzles): the
// ripples point the way it pulls.
#define METATILE_Desert_Quicksand_Down  0x39E
#define METATILE_Desert_Quicksand_Up    0x39F
#define METATILE_Desert_Quicksand_Left  0x3A0
#define METATILE_Desert_Quicksand_Right 0x3A1
#define METATILE_Desert_Sinkhole        0x3A2

enum
{
    CELL_WALL,
    CELL_PATH,   // Open ground outside the puzzle.
    CELL_POCKET, // The puzzle's patch.
    CELL_VAULT,  // The cave's nook holding the prize or the ladder.
};

enum
{
    PUZZLE_TILE_FLOOR,    // Left as drawn (walls too).
    PUZZLE_TILE_OBSTACLE,
    PUZZLE_TILE_CRACKED,
    PUZZLE_TILE_GATE_A,   // Raised at first.
    PUZZLE_TILE_GATE_B,   // Sunken at first.
    PUZZLE_TILE_SWITCH,
    PUZZLE_TILE_BARRIER,  // Gone once the puzzle is solved.
    PUZZLE_TILE_GOAL,     // Stepping here solves a gate puzzle.
    PUZZLE_TILE_FLOWERS,  // Decoration on the path.
    PUZZLE_TILE_GRASS,    // Decoration on the path (tall grass).
    PUZZLE_TILE_LEAVES,   // Rock under a tree's low leaves: drawn as a bush.
    PUZZLE_TILE_VENT,     // A steam vent: stepping onto one blasts the player along.
    PUZZLE_TILE_LAVA,     // Can't be walked on, but a vent's blast carries the player over it.
    PUZZLE_TILE_CRUST_A,  // Cooling lava: hard while the other set is molten (hard at first).
    PUZZLE_TILE_CRUST_B,  // Cooling lava: molten at first.
    PUZZLE_TILE_ISLAND,   // A slab of ground in a crust puzzle's lava, always safe.
    PUZZLE_TILE_PIT,      // A dark pit: blocked until a boulder is pushed into it (desert: a sinkhole a dune fills).
    PUZZLE_TILE_SAND_UP,  // Quicksand pulling the player up a tile (then down, left, right: SIDE_* order).
    PUZZLE_TILE_SAND_DOWN,
    PUZZLE_TILE_SAND_LEFT,
    PUZZLE_TILE_SAND_RIGHT,
    PUZZLE_TILE_SINKHOLE, // The middle of the quicksand: dragged in, the player sinks.
    PUZZLE_TILE_GATE_C,   // Two-colour switch puzzles: a second set of gates, raised at first,
    PUZZLE_TILE_GATE_D,   // and sunken at first, flipped by the second colour's switches.
    PUZZLE_TILE_SWITCH_2, // Flips the second set (PUZZLE_TILE_SWITCH flips the first).
    PUZZLE_TILE_BELT_UP,  // Conveyor belts, in sPuzzleDirs' order.
    PUZZLE_TILE_BELT_DOWN,
    PUZZLE_TILE_BELT_LEFT,
    PUZZLE_TILE_BELT_RIGHT,
};

struct PuzzleRoom
{
    u8 chunk;
    u8 index;          // 0: the full puzzle, then side puzzles (the bit in the day record).
    u8 type;           // PUZZLE_TYPE_*.
    u8 numCracked;
    s8 prizeX, prizeY; // In the room: the prize ball, or the way down (a ladder, or a tree's top-left).
    s8 openX, openY;   // In the room: where the puzzle is entered (gates), or the crack's first tile.
    u8 cells[ROOM_CELLS][ROOM_CELLS];   // [y][x]
    u8 tiles[ROOM_TILES][ROOM_TILES];   // [y][x]
    u8 numBoulders;                     // Boulder puzzles: where each boulder starts (y * ROOM_TILES + x),
    u8 boulders[3];
    u8 boulderLocalIds[3];              // and its object.
};

static EWRAM_DATA struct PuzzleRoom sPuzzleRooms[RANDOM_DUNGEON_MAX_PUZZLES_PER_FLOOR] = {0};
static EWRAM_DATA u8 sNumPuzzleRooms = 0;
// Where a fall through cracked floor puts the player.
static EWRAM_DATA bool8 sPuzzleArrive = FALSE;
static EWRAM_DATA s16 sPuzzleArriveX = 0;
static EWRAM_DATA s16 sPuzzleArriveY = 0;
// Cooling lava: frames into the cycle, and what was last drawn.
static EWRAM_DATA u16 sCrustTimer = 0;
static EWRAM_DATA u8 sCrustDrawn = 0;
static EWRAM_DATA bool8 sHasCrust = FALSE;

// Up, down, left, right (the order of the SIDE_* values).
static const s8 sPuzzleDirs[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};

static bool32 IsBeltTile(u8 tile)
{
    return tile >= PUZZLE_TILE_BELT_UP && tile <= PUZZLE_TILE_BELT_RIGHT;
}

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

// The floor coordinates of the room's top-left tile.
static void GetRoomOrigin(const struct PuzzleRoom *room, s32 *x, s32 *y)
{
    *x = (room->chunk % sGridWidth) * RANDOM_DUNGEON_CHUNK_SIZE;
    *y = (room->chunk / sGridWidth) * RANDOM_DUNGEON_CHUNK_SIZE;
}

static bool32 InRoom(s32 x, s32 y)
{
    return x >= 0 && y >= 0 && x < ROOM_TILES && y < ROOM_TILES;
}

static bool32 InRoomInterior(s32 cellX, s32 cellY)
{
    return cellX >= 1 && cellY >= 1 && cellX < ROOM_CELLS - 1 && cellY < ROOM_CELLS - 1;
}

// The cell a room tile is in.
static u32 CellOfTile(const struct PuzzleRoom *room, s32 x, s32 y)
{
    if (!InRoom(x, y))
        return CELL_WALL;
    return room->cells[y / RANDOM_DUNGEON_CELL_SIZE][x / RANDOM_DUNGEON_CELL_SIZE];
}

static u32 CountCellNeighbors(const struct PuzzleRoom *room, s32 cellX, s32 cellY, u32 type)
{
    u32 d, count = 0;

    for (d = 0; d < 4; d++)
    {
        s32 nx = cellX + sPuzzleDirs[d][0], ny = cellY + sPuzzleDirs[d][1];
        if (nx >= 0 && ny >= 0 && nx < ROOM_CELLS && ny < ROOM_CELLS && room->cells[ny][nx] == type)
            count++;
    }
    return count;
}

// Open ground outside the puzzle that the player can stand on.
static bool32 IsPathTile(const struct PuzzleRoom *room, s32 x, s32 y)
{
    if (CellOfTile(room, x, y) != CELL_PATH)
        return FALSE;
    return room->tiles[y][x] == PUZZLE_TILE_FLOOR || room->tiles[y][x] == PUZZLE_TILE_FLOWERS
        || room->tiles[y][x] == PUZZLE_TILE_GRASS;
}

static bool32 IsNextToPath(const struct PuzzleRoom *room, s32 x, s32 y)
{
    u32 d;

    for (d = 0; d < 4; d++)
        if (IsPathTile(room, x + sPuzzleDirs[d][0], y + sPuzzleDirs[d][1]))
            return TRUE;
    return FALSE;
}

// In New Mauville the top of a wall shows over the floor tile above it (its
// rim), so only a barrier post can stand there: in front of the rim.
static bool32 IsOnRim(const struct RandomDungeonTheme *theme, const struct PuzzleRoom *room, s32 x, s32 y)
{
    return theme->puzzleType == PUZZLE_TYPE_BARRIERS && (y % RANDOM_DUNGEON_CELL_SIZE) == RANDOM_DUNGEON_CELL_SIZE - 1
        && y + 1 < ROOM_TILES && CellOfTile(room, x, y + 1) == CELL_WALL && CellOfTile(room, x, y) != CELL_WALL;
}

// In the forest the leaves of a tree hang over the ground above it, so only
// tiles drawn with those leaves may go there.
static bool32 IsUnderLeaves(const struct RandomDungeonTheme *theme, const struct PuzzleRoom *room, s32 x, s32 y)
{
    return theme->puzzleType == PUZZLE_TYPE_GATES && (y % RANDOM_DUNGEON_CELL_SIZE) == RANDOM_DUNGEON_CELL_SIZE - 1
        && y + 1 < ROOM_TILES && CellOfTile(room, x, y + 1) == CELL_WALL && CellOfTile(room, x, y) != CELL_WALL;
}

static u16 Forest_BushFor(const struct RandomDungeonTheme *theme, const struct PuzzleRoom *room, s32 x, s32 y)
{
    if (!IsUnderLeaves(theme, room, x, y))
        return METATILE_Forest_Bush;
    return (x % 2 == 0) ? METATILE_Forest_Bush_TreeLeft : METATILE_Forest_Bush_TreeRight;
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

// A cracked tile's number (its bit in the saved progress): they're counted
// along the rows.
static u32 GetCrackedIndex(const struct PuzzleRoom *room, s32 x, s32 y)
{
    s32 i, end = y * ROOM_TILES + x;
    u32 count = 0;

    for (i = 0; i < end; i++)
        count += (room->tiles[i / ROOM_TILES][i % ROOM_TILES] == PUZZLE_TILE_CRACKED);
    return count;
}

static bool32 IsCrackVisited(u32 i)
{
    return (gSaveBlock3Ptr->randomDungeonPuzzle.visited[i / 32] >> (i % 32)) & 1;
}

// --- The room's shape -------------------------------------------------------

// Opens the doorways the floor plan uses and the cells just inside them; the
// inner cell of each doorway goes in anchors.
static u32 Room_OpenDoors(struct PuzzleRoom *room, u8 links, u8 *anchors)
{
    u32 side, k, numAnchors = 0;

    for (side = 0; side < 4; side++)
    {
        if (!(links & (1 << side)))
            continue;
        for (k = 0; k < RANDOM_DUNGEON_DOOR_CELLS; k++)
        {
            s32 c = RANDOM_DUNGEON_DOOR_CELL_START + k, ringX, ringY;

            switch (side)
            {
            case SIDE_UP:   ringX = c; ringY = 0; break;
            case SIDE_DOWN: ringX = c; ringY = ROOM_CELLS - 1; break;
            case SIDE_LEFT: ringX = 0; ringY = c; break;
            default:        ringX = ROOM_CELLS - 1; ringY = c; break;
            }
            room->cells[ringY][ringX] = CELL_PATH;
            room->cells[ringY - sPuzzleDirs[side][1]][ringX - sPuzzleDirs[side][0]] = CELL_PATH;
            if (k == 0)
                anchors[numAnchors++] = (ringY - sPuzzleDirs[side][1]) * ROOM_CELLS + ringX - sPuzzleDirs[side][0];
        }
    }
    return numAnchors;
}

// Grows the puzzle's patch from a random cell: mostly where it already has two
// sides, so it comes out as a blob with ragged edges.
static u32 Room_GrowPocket(struct PuzzleRoom *room, u32 target, u32 blobChance)
{
    u8 frontier[ROOM_CELLS * ROOM_CELLS];
    u32 size = 0, attempt, numFrontier, i;
    s32 x, y;

    for (attempt = 0; attempt < 20; attempt++)
    {
        x = DungeonRandomRange(1, ROOM_CELLS - 2);
        y = DungeonRandomRange(1, ROOM_CELLS - 2);
        if (room->cells[y][x] == CELL_WALL)
        {
            room->cells[y][x] = CELL_POCKET;
            size = 1;
            break;
        }
    }
    while (size > 0 && size < target)
    {
        bool32 blobby = (DungeonRandom() % 100) < blobChance;

        numFrontier = 0;
        for (y = 1; y < ROOM_CELLS - 1; y++)
        {
            for (x = 1; x < ROOM_CELLS - 1; x++)
            {
                u32 n;
                if (room->cells[y][x] != CELL_WALL)
                    continue;
                n = CountCellNeighbors(room, x, y, CELL_POCKET);
                if (n >= (blobby ? 2u : 1u))
                    frontier[numFrontier++] = y * ROOM_CELLS + x;
            }
        }
        if (numFrontier == 0 && blobby)
            continue;
        if (numFrontier == 0)
            break;
        i = frontier[DungeonRandom() % numFrontier];
        room->cells[i / ROOM_CELLS][i % ROOM_CELLS] = CELL_POCKET;
        size++;
    }
    return size;
}

// Joins the cell `from` to the cells already joined to the first doorway, by a
// shortest way through the room's wall cells (picked at random among them).
static bool32 Room_CarvePath(struct PuzzleRoom *room, u32 from, const bool8 *joined)
{
    u8 parent[ROOM_CELLS * ROOM_CELLS], queue[ROOM_CELLS * ROOM_CELLS];
    bool8 seen[ROOM_CELLS * ROOM_CELLS] = {0};
    u32 head = 0, tail = 0, d, k;
    s32 found = -1;

    seen[from] = TRUE;
    queue[tail++] = from;
    while (head < tail && found < 0)
    {
        u32 pos = queue[head++], first = DungeonRandom() % 4;
        for (k = 0; k < 4; k++)
        {
            s32 nx, ny;
            u32 n;

            d = (first + k) % 4;
            nx = pos % ROOM_CELLS + sPuzzleDirs[d][0];
            ny = pos / ROOM_CELLS + sPuzzleDirs[d][1];
            n = ny * ROOM_CELLS + nx;
            if (!InRoomInterior(nx, ny) || seen[n] || room->cells[ny][nx] == CELL_POCKET)
                continue;
            seen[n] = TRUE;
            parent[n] = pos;
            if (joined[n])
            {
                found = n;
                break;
            }
            queue[tail++] = n;
        }
    }
    if (found < 0)
        return FALSE;
    for (k = parent[found]; k != from; k = parent[k])
        room->cells[k / ROOM_CELLS][k % ROOM_CELLS] = CELL_PATH;
    return TRUE;
}

static void Room_FindJoined(const struct PuzzleRoom *room, u32 start, bool8 *joined)
{
    u8 queue[ROOM_CELLS * ROOM_CELLS];
    u32 head = 0, tail = 0, d;

    memset(joined, FALSE, ROOM_CELLS * ROOM_CELLS);
    joined[start] = TRUE;
    queue[tail++] = start;
    while (head < tail)
    {
        u32 pos = queue[head++];
        for (d = 0; d < 4; d++)
        {
            s32 nx = pos % ROOM_CELLS + sPuzzleDirs[d][0], ny = pos / ROOM_CELLS + sPuzzleDirs[d][1];
            u32 n = ny * ROOM_CELLS + nx;
            if (nx < 0 || ny < 0 || nx >= ROOM_CELLS || ny >= ROOM_CELLS || joined[n] || room->cells[ny][nx] != CELL_PATH)
                continue;
            joined[n] = TRUE;
            queue[tail++] = n;
        }
    }
}

// Little dead ends off the path, so its edges aren't straight.
static void Room_AddNooks(struct PuzzleRoom *room)
{
    u32 count = DungeonRandomRange(1, 3), attempt;

    for (attempt = 0; attempt < 30 && count > 0; attempt++)
    {
        s32 x = DungeonRandomRange(1, ROOM_CELLS - 2), y = DungeonRandomRange(1, ROOM_CELLS - 2);
        if (room->cells[y][x] != CELL_WALL || CountCellNeighbors(room, x, y, CELL_PATH) == 0
         || CountCellNeighbors(room, x, y, CELL_POCKET) != 0)
            continue;
        room->cells[y][x] = CELL_PATH;
        count--;
    }
}

// Lays out the room's cells: its doorways joined by a path, and the puzzle's
// patch of the given size beside it.
static bool32 Room_Shape(struct PuzzleRoom *room, u8 links, u32 pocketSize, u32 blobChance)
{
    u8 anchors[4];
    bool8 joined[ROOM_CELLS * ROOM_CELLS];
    u32 numAnchors, i;

    memset(room->cells, CELL_WALL, sizeof(room->cells));
    numAnchors = Room_OpenDoors(room, links, anchors);
    if (numAnchors == 0 || Room_GrowPocket(room, pocketSize, blobChance) < pocketSize / 2)
        return FALSE;
    for (i = 1; i < numAnchors; i++)
    {
        Room_FindJoined(room, anchors[0], joined);
        if (!joined[anchors[i]] && !Room_CarvePath(room, anchors[i], joined))
            return FALSE;
    }
    Room_AddNooks(room);
    return TRUE;
}

// Fewest cell steps from `from` to every pocket cell (0xFF if none).
static void Room_PocketDistances(const struct PuzzleRoom *room, u32 from, u8 *dist)
{
    u8 queue[ROOM_CELLS * ROOM_CELLS];
    u32 head = 0, tail = 0, d;

    memset(dist, 0xFF, ROOM_CELLS * ROOM_CELLS);
    dist[from] = 0;
    queue[tail++] = from;
    while (head < tail)
    {
        u32 pos = queue[head++];
        for (d = 0; d < 4; d++)
        {
            s32 nx = pos % ROOM_CELLS + sPuzzleDirs[d][0], ny = pos / ROOM_CELLS + sPuzzleDirs[d][1];
            u32 n = ny * ROOM_CELLS + nx;
            if (nx < 0 || ny < 0 || nx >= ROOM_CELLS || ny >= ROOM_CELLS || dist[n] != 0xFF || room->cells[ny][nx] != CELL_POCKET)
                continue;
            dist[n] = dist[pos] + 1;
            queue[tail++] = n;
        }
    }
}

// Natural odds and ends on the path: flowers and grass in the forest, and in
// both a few stones against the walls, never where they'd block the way.
static bool32 Room_PathHoldsTogether(const struct PuzzleRoom *room)
{
    bool8 seen[ROOM_TILES * ROOM_TILES] = {0};
    u8 queue[ROOM_TILES * ROOM_TILES];
    u32 head = 0, tail = 0, d, total = 0;
    s32 x, y;

    for (y = 0; y < ROOM_TILES; y++)
    {
        for (x = 0; x < ROOM_TILES; x++)
        {
            if (!IsPathTile(room, x, y))
                continue;
            if (tail == 0)
            {
                seen[y * ROOM_TILES + x] = TRUE;
                queue[tail++] = y * ROOM_TILES + x;
            }
            total++;
        }
    }
    while (head < tail)
    {
        u32 pos = queue[head++];
        for (d = 0; d < 4; d++)
        {
            s32 nx = pos % ROOM_TILES + sPuzzleDirs[d][0], ny = pos / ROOM_TILES + sPuzzleDirs[d][1];
            if (!IsPathTile(room, nx, ny) || seen[ny * ROOM_TILES + nx])
                continue;
            seen[ny * ROOM_TILES + nx] = TRUE;
            queue[tail++] = ny * ROOM_TILES + nx;
        }
    }
    return tail == total;
}

static void Room_Decorate(const struct RandomDungeonTheme *theme, struct PuzzleRoom *room)
{
    bool32 forest = (theme->puzzleType == PUZZLE_TYPE_GATES);
    s32 x, y;

    for (y = RANDOM_DUNGEON_CELL_SIZE; y < ROOM_TILES - RANDOM_DUNGEON_CELL_SIZE; y++)
    {
        for (x = RANDOM_DUNGEON_CELL_SIZE; x < ROOM_TILES - RANDOM_DUNGEON_CELL_SIZE; x++)
        {
            u32 d, roll = DungeonRandom() % 100;
            bool32 byWall = FALSE, byPuzzle = FALSE;

            if (CellOfTile(room, x, y) != CELL_PATH || room->tiles[y][x] != PUZZLE_TILE_FLOOR || IsUnderLeaves(theme, room, x, y)
             || IsOnRim(theme, room, x, y))
                continue;
            for (d = 0; d < 4; d++)
            {
                u32 cell = CellOfTile(room, x + sPuzzleDirs[d][0], y + sPuzzleDirs[d][1]);
                byWall |= (cell == CELL_WALL);
                byPuzzle |= (cell == CELL_POCKET || cell == CELL_VAULT);
            }
            if (forest && roll < 5)
            {
                room->tiles[y][x] = PUZZLE_TILE_FLOWERS;
            }
            else if (forest && roll < 12)
            {
                room->tiles[y][x] = PUZZLE_TILE_GRASS;
            }
            else if (roll < (theme->puzzleType == PUZZLE_TYPE_BARRIERS ? 8 : 22) && byWall && !byPuzzle)
            {
                room->tiles[y][x] = PUZZLE_TILE_OBSTACLE;
                if (!Room_PathHoldsTogether(room))
                    room->tiles[y][x] = PUZZLE_TILE_FLOOR;
            }
        }
    }
}

// --- Gates ------------------------------------------------------------------

// A gate puzzle's state is a bit per set of gates: bit 0 flips with the
// switches of the first set (the forest's only set; New Mauville's blue
// barriers), bit 1 with the second (New Mauville's green ones).
#define GATE_STATES 4
#define GATE_NODE(x, y, state) ((((y) * ROOM_TILES) + (x)) * GATE_STATES + (state))
#define GATE_NODE_POS(node) ((node) / GATE_STATES)
#define GATE_NODE_STATE(node) ((node) % GATE_STATES)
#define GATE_NODES (ROOM_TILES * ROOM_TILES * GATE_STATES)

static EWRAM_DATA u8 sGateDist[GATE_NODES] = {0};
static EWRAM_DATA u16 sGateQueue[GATE_NODES] = {0};
static EWRAM_DATA u16 sGateNext[GATE_NODES] = {0};

// Whether a room's puzzle is made of gates and switches.
static bool32 IsGatePuzzle(u32 type)
{
    return type == PUZZLE_TYPE_GATES || type == PUZZLE_TYPE_BARRIERS;
}

// Whether a gate tile is down in the given state.
static bool32 Gates_IsGateOpen(u8 tile, u32 state)
{
    switch (tile)
    {
    case PUZZLE_TILE_GATE_A:
        return (state & 1);
    case PUZZLE_TILE_GATE_B:
        return !(state & 1);
    case PUZZLE_TILE_GATE_C:
        return (state & 2) != 0;
    default:
        return !(state & 2);
    }
}

static bool32 Gates_IsPassable(const struct PuzzleRoom *room, s32 x, s32 y, u32 state)
{
    if (CellOfTile(room, x, y) != CELL_POCKET)
        return FALSE;
    switch (room->tiles[y][x])
    {
    case PUZZLE_TILE_FLOOR:
    case PUZZLE_TILE_SWITCH:
    case PUZZLE_TILE_SWITCH_2:
    case PUZZLE_TILE_GOAL:
        return TRUE;
    case PUZZLE_TILE_GATE_A:
    case PUZZLE_TILE_GATE_B:
    case PUZZLE_TILE_GATE_C:
    case PUZZLE_TILE_GATE_D:
        return Gates_IsGateOpen(room->tiles[y][x], state);
    default:
        return FALSE;
    }
}

// Passable in any state: somewhere the player might get to.
static bool32 Gates_IsEverPassable(const struct PuzzleRoom *room, s32 x, s32 y)
{
    u32 state;

    for (state = 0; state < GATE_STATES; state++)
        if (Gates_IsPassable(room, x, y, state))
            return TRUE;
    return FALSE;
}

// The gates a switch tile flips (as state bits).
static u32 Gates_SwitchMask(u8 tile)
{
    if (tile == PUZZLE_TILE_SWITCH)
        return 1;
    if (tile == PUZZLE_TILE_SWITCH_2)
        return 2;
    return 0;
}

// Searches the puzzle from its entrance (gates as they start). Returns the
// fewest switch presses needed to reach the goal, or -1 if it can't be reached;
// sGateDist gets the fewest presses to reach each (tile, gates flipped), 0xFF if never.
static s32 Gates_Solve(const struct PuzzleRoom *room)
{
    u32 head, tail, numNext, level, i, d;
    s32 best = -1;

    // Breadth-first over free moves, one layer per press.
    memset(sGateDist, 0xFF, sizeof(sGateDist));
    sGateDist[GATE_NODE(room->openX, room->openY, 0)] = 0;
    sGateQueue[0] = GATE_NODE(room->openX, room->openY, 0);
    tail = 1;
    for (level = 0; tail > 0 && level < 0xFE; level++)
    {
        numNext = 0;
        for (head = 0; head < tail; head++)
        {
            u32 node = sGateQueue[head];
            s32 x = GATE_NODE_POS(node) % ROOM_TILES, y = GATE_NODE_POS(node) / ROOM_TILES;
            u32 state = GATE_NODE_STATE(node);

            if (sGateDist[node] != level)
                continue;
            for (d = 0; d < 4; d++)
            {
                s32 nx = x + sPuzzleDirs[d][0], ny = y + sPuzzleDirs[d][1];
                u32 press;
                u32 to;

                if (!Gates_IsPassable(room, nx, ny, state))
                    continue;
                press = Gates_SwitchMask(room->tiles[ny][nx]);
                to = GATE_NODE(nx, ny, state ^ press);
                if (!press && sGateDist[to] > level)
                {
                    sGateDist[to] = level;
                    sGateQueue[tail++] = to;
                }
                else if (press && sGateDist[to] > level + 1)
                {
                    sGateDist[to] = level + 1;
                    sGateNext[numNext++] = to;
                }
            }
        }
        memcpy(sGateQueue, sGateNext, numNext * sizeof(sGateQueue[0]));
        tail = numNext;
    }

    for (i = 0; i < GATE_NODES; i++)
    {
        if (sGateDist[i] != 0xFF && room->tiles[GATE_NODE_POS(i) / ROOM_TILES][GATE_NODE_POS(i) % ROOM_TILES] == PUZZLE_TILE_GOAL
         && (best < 0 || sGateDist[i] < best))
            best = sGateDist[i];
    }
    return best;
}

// Whether the entrance can be reached again from everywhere the player can get
// to (sGateDist from Gates_Solve), so they can never be shut in.
static bool32 Gates_CanAlwaysLeave(const struct PuzzleRoom *room)
{
    bool8 *canReturn = (bool8 *)sGateNext; // Free once the search is done.
    u16 *queue = sGateQueue;
    u32 head, tail = 0, i, d, state;
    s32 openX = room->openX, openY = room->openY;

    // Backwards from the entrance.
    memset(canReturn, FALSE, GATE_NODES);
    for (state = 0; state < GATE_STATES; state++)
    {
        canReturn[GATE_NODE(openX, openY, state)] = TRUE;
        queue[tail++] = GATE_NODE(openX, openY, state);
    }
    for (head = 0; head < tail; head++)
    {
        u32 node = queue[head];
        s32 x = GATE_NODE_POS(node) % ROOM_TILES, y = GATE_NODE_POS(node) / ROOM_TILES;
        // The state before stepping here.
        state = GATE_NODE_STATE(node) ^ Gates_SwitchMask(room->tiles[y][x]);

        if (!Gates_IsPassable(room, x, y, state))
            continue;
        for (d = 0; d < 4; d++)
        {
            s32 px = x + sPuzzleDirs[d][0], py = y + sPuzzleDirs[d][1];
            u32 from;

            if (!Gates_IsPassable(room, px, py, state))
                continue;
            from = GATE_NODE(px, py, state);
            if (!canReturn[from])
            {
                canReturn[from] = TRUE;
                queue[tail++] = from;
            }
        }
    }
    for (i = 0; i < GATE_NODES; i++)
    {
        if (sGateDist[i] != 0xFF && !canReturn[i])
            return FALSE;
    }
    return TRUE;
}

// Fills the clearing so its way through needs switches. Counting cells out
// from the entrance, every cell at a few chosen distances is a gate (bushes
// that start raised, then grass that starts sunken, and so on): each such ring
// cuts the clearing in two, so it can only be crossed after flipping the gates,
// and each stretch between rings has a switch of its own. The rest is mostly
// open ground, with a few rocks and stray gates. entrance and goal are cells;
// dist is each cell's distance from the entrance.
static void Gates_Fill(const struct RandomDungeonTheme *theme, struct PuzzleRoom *room, u32 entrance, u32 goal, const u8 *dist)
{
    u8 rings[4], ringTypes[4], ringColours[4], candidates[ROOM_TILES * ROOM_TILES];
    u32 numRings, goalDist = dist[goal], slack, i, k, numCandidates, state = 0;
    bool32 twoColours = (room->type == PUZZLE_TYPE_BARRIERS);
    s32 cx, cy, x, y;

    numRings = (goalDist >= 6) ? DungeonRandomRange(2, 3) : ((goalDist >= 4) ? 2 : 1);
    if (twoColours && goalDist >= 8)
        numRings = DungeonRandomRange(3, 4);
    else if (twoColours && goalDist >= 6)
        numRings = 3;
    // Ring k at 1 + 2k plus some slack, so each stretch is at least a cell deep.
    slack = goalDist - 2 * numRings;
    for (k = 0; k < numRings; k++)
        rings[k] = DungeonRandomRange(0, slack);
    for (k = 1; k < numRings; k++)
        for (i = k; i > 0 && rings[i] < rings[i - 1]; i--)
            SWAP(rings[i], rings[i - 1], x);
    for (k = 0; k < numRings; k++)
        rings[k] += 1 + 2 * k;
    // Each ring is a set of gates that the switch before it opens (closing any
    // of that set already open). The forest has one set, so its rings take
    // turns: raised first, then sunken. With two colours each ring's colour is
    // random, and its gates are whichever of that colour the press opens.
    for (k = 0; k < numRings; k++)
    {
        ringColours[k] = twoColours ? (DungeonRandom() & 1) : 0;
        state ^= 1 << ringColours[k];
        if (ringColours[k] == 0)
            ringTypes[k] = (state & 1) ? PUZZLE_TILE_GATE_A : PUZZLE_TILE_GATE_B;
        else
            ringTypes[k] = (state & 2) ? PUZZLE_TILE_GATE_C : PUZZLE_TILE_GATE_D;
    }

    for (cy = 0; cy < ROOM_CELLS; cy++)
    {
        for (cx = 0; cx < ROOM_CELLS; cx++)
        {
            u32 cell = cy * ROOM_CELLS + cx, typeA = PUZZLE_TILE_FLOOR, typeB, roll;
            bool32 splitX = DungeonRandom() & 1, ring = FALSE;

            if (room->cells[cy][cx] != CELL_POCKET)
                continue;
            for (k = 0; k < numRings; k++)
            {
                if (dist[cell] == rings[k])
                {
                    typeA = ringTypes[k];
                    ring = TRUE;
                }
            }
            typeB = typeA;
            roll = DungeonRandom() % 100;
            if (!ring && cell != entrance && cell != goal)
            {
                // Half a cell of rock or of a stray gate now and then (fewer
                // crates in switch rooms, so they don't feel cramped).
                if (roll < (twoColours ? 6 : 15))
                    typeB = PUZZLE_TILE_OBSTACLE;
                else if (roll < 30 && twoColours)
                    typeB = (roll % 4 == 0) ? PUZZLE_TILE_GATE_A : (roll % 4 == 1) ? PUZZLE_TILE_GATE_B
                          : (roll % 4 == 2) ? PUZZLE_TILE_GATE_C : PUZZLE_TILE_GATE_D;
                else if (roll < 30)
                    typeB = (roll & 1) ? PUZZLE_TILE_GATE_A : PUZZLE_TILE_GATE_B;
            }
            for (y = 0; y < RANDOM_DUNGEON_CELL_SIZE; y++)
            {
                for (x = 0; x < RANDOM_DUNGEON_CELL_SIZE; x++)
                {
                    s32 tx = cx * RANDOM_DUNGEON_CELL_SIZE + x, ty = cy * RANDOM_DUNGEON_CELL_SIZE + y;
                    u32 type = ((splitX ? x : y) == 0) ? typeA : typeB;

                    if (IsUnderLeaves(theme, room, tx, ty))
                    {
                        // Under a tree's low leaves a gate is drawn with them
                        // (a bush in front of the tree, or tall grass under the
                        // leaves), and rock is a bush that stays put.
                        if (cell == entrance || cell == goal)
                            type = PUZZLE_TILE_FLOOR;
                        else if (type == PUZZLE_TILE_OBSTACLE)
                            type = PUZZLE_TILE_LEAVES;
                    }
                    else if (cell == entrance)
                        type = PUZZLE_TILE_FLOOR;
                    else if (cell == goal)
                        type = PUZZLE_TILE_GOAL;
                    else if (IsOnRim(theme, room, tx, ty))
                    {
                        // Nothing stands on a wall's rim: anything there would be
                        // drawn over the face below. A barrier there becomes part
                        // of the rim (solid, so its ring stays shut), a crate floor.
                        if (type == PUZZLE_TILE_OBSTACLE)
                            type = PUZZLE_TILE_FLOOR;
                        else if (type != PUZZLE_TILE_FLOOR)
                            type = PUZZLE_TILE_OBSTACLE;
                    }
                    room->tiles[ty][tx] = type;
                }
            }
        }
    }
    // The prize (not the way down: that's in the tree) lies in the goal cell.
    if (room->index != 0)
        room->tiles[room->prizeY][room->prizeX] = PUZZLE_TILE_FLOOR;

    // A switch in each stretch before a ring, and sometimes one more anywhere.
    for (k = 0; k <= numRings; k++)
    {
        u32 low = (k == 0) ? 0 : rings[k - 1] + 1, high = (k < numRings) ? rings[k] : goalDist;

        if (k == numRings && (DungeonRandom() & 1))
            break;
        numCandidates = 0;
        for (y = 0; y < ROOM_TILES; y++)
        {
            for (x = 0; x < ROOM_TILES; x++)
            {
                u32 cell = (y / RANDOM_DUNGEON_CELL_SIZE) * ROOM_CELLS + x / RANDOM_DUNGEON_CELL_SIZE;
                if (CellOfTile(room, x, y) != CELL_POCKET || room->tiles[y][x] != PUZZLE_TILE_FLOOR
                 || cell == goal || (x == room->openX && y == room->openY) || IsUnderLeaves(theme, room, x, y)
                 || IsOnRim(theme, room, x, y))
                    continue;
                if (k < numRings ? (dist[cell] < low || dist[cell] >= high) : FALSE)
                    continue;
                candidates[numCandidates++] = y * ROOM_TILES + x;
            }
        }
        if (numCandidates > 0)
        {
            u32 colour = (k < numRings) ? ringColours[k] : (twoColours ? (DungeonRandom() & 1) : 0);

            i = candidates[DungeonRandom() % numCandidates];
            room->tiles[i / ROOM_TILES][i % ROOM_TILES] = (colour == 0) ? PUZZLE_TILE_SWITCH : PUZZLE_TILE_SWITCH_2;
        }
    }

    // Two colours: a decoy button or two anywhere, which may shut a way already
    // opened. (The search still decides whether the room is hard enough.)
    if (twoColours)
    {
        u32 decoys = DungeonRandomRange(1, 2);

        numCandidates = 0;
        for (y = 0; y < ROOM_TILES; y++)
            for (x = 0; x < ROOM_TILES; x++)
                if (CellOfTile(room, x, y) == CELL_POCKET && room->tiles[y][x] == PUZZLE_TILE_FLOOR
                 && (y / RANDOM_DUNGEON_CELL_SIZE) * ROOM_CELLS + x / RANDOM_DUNGEON_CELL_SIZE != goal
                 && !(x == room->openX && y == room->openY) && !IsOnRim(theme, room, x, y))
                    candidates[numCandidates++] = y * ROOM_TILES + x;
        while (decoys-- > 0 && numCandidates > 0)
        {
            i = candidates[DungeonRandom() % numCandidates];
            if (room->tiles[i / ROOM_TILES][i % ROOM_TILES] == PUZZLE_TILE_FLOOR)
                room->tiles[i / ROOM_TILES][i % ROOM_TILES] = (DungeonRandom() & 1) ? PUZZLE_TILE_SWITCH : PUZZLE_TILE_SWITCH_2;
        }
    }
}

// Tiles that can't be reached even with every gate down become obstacles.
static void Gates_FillPockets(const struct RandomDungeonTheme *theme, struct PuzzleRoom *room)
{
    bool8 seen[ROOM_TILES * ROOM_TILES] = {0};
    u8 queue[ROOM_TILES * ROOM_TILES];
    u32 head = 0, tail = 0, d;
    s32 x, y;

    seen[room->openY * ROOM_TILES + room->openX] = TRUE;
    queue[tail++] = room->openY * ROOM_TILES + room->openX;
    while (head < tail)
    {
        u32 pos = queue[head++];
        for (d = 0; d < 4; d++)
        {
            x = pos % ROOM_TILES + sPuzzleDirs[d][0];
            y = pos / ROOM_TILES + sPuzzleDirs[d][1];
            if (!InRoom(x, y) || seen[y * ROOM_TILES + x])
                continue;
            if (Gates_IsEverPassable(room, x, y))
            {
                seen[y * ROOM_TILES + x] = TRUE;
                queue[tail++] = y * ROOM_TILES + x;
            }
        }
    }
    for (y = 0; y < ROOM_TILES; y++)
    {
        for (x = 0; x < ROOM_TILES; x++)
        {
            u8 tile = room->tiles[y][x];
            if (CellOfTile(room, x, y) == CELL_POCKET && !seen[y * ROOM_TILES + x]
             && (tile == PUZZLE_TILE_FLOOR || tile == PUZZLE_TILE_GATE_A || tile == PUZZLE_TILE_GATE_B || tile == PUZZLE_TILE_SWITCH
              || tile == PUZZLE_TILE_GATE_C || tile == PUZZLE_TILE_GATE_D || tile == PUZZLE_TILE_SWITCH_2)
             && !(x == room->prizeX && y == room->prizeY && room->index != 0))
                room->tiles[y][x] = IsUnderLeaves(theme, room, x, y) ? PUZZLE_TILE_LEAVES : PUZZLE_TILE_OBSTACLE;
        }
    }
}

static bool32 Room_IsWallCell(const struct PuzzleRoom *room, s32 cellX, s32 cellY)
{
    if (cellX < 0 || cellY < 0 || cellX >= ROOM_CELLS || cellY >= ROOM_CELLS)
        return TRUE;
    return room->cells[cellY][cellX] == CELL_WALL;
}

// Inside a puzzle room, a wall cell with rock beside it and above: the
// volcanic cave mouth is cut in its left tile, so it would hang off the end of
// a face or a thin ledge otherwise. (Laxer than IsMidFace, or few fields fit.)
static bool32 Room_IsMidFace(const struct PuzzleRoom *room, s32 cellX, s32 cellY)
{
    s32 dx;

    for (dx = -1; dx <= 1; dx++)
        if (!Room_IsWallCell(room, cellX + dx, cellY) || !Room_IsWallCell(room, cellX + dx, cellY - 1))
            return FALSE;
    return TRUE;
}

// Shuts the clearing in: the cells of it that touch the path (but the
// entrance) become trees, as does anything cut off from the entrance. Then
// picks the goal, as far in as possible (for the way down, a cell with a tree
// above it to hold the hollow). Returns FALSE if the clearing is too small.
// The desert's puzzles: the way down is a ladder on the floor, so it goes in
// the goal itself rather than in the rock above it.
static bool32 IsLadderInGoal(const struct PuzzleRoom *room)
{
    return room->type == PUZZLE_TYPE_QUICKSAND || room->type == PUZZLE_TYPE_DUNES || room->type == PUZZLE_TYPE_BARRIERS
        || room->type == PUZZLE_TYPE_CONVEYORS;
}

static bool32 Gates_ShapeClearing(struct PuzzleRoom *room, u32 *entrance, u32 *goal, u8 *dist)
{
    u8 candidates[ROOM_CELLS * ROOM_CELLS];
    u32 numCandidates = 0, i, best = 0, size = 0;
    s32 x, y;

    for (y = 0; y < ROOM_CELLS; y++)
        for (x = 0; x < ROOM_CELLS; x++)
            if (room->cells[y][x] == CELL_POCKET && CountCellNeighbors(room, x, y, CELL_PATH) > 0)
                candidates[numCandidates++] = y * ROOM_CELLS + x;
    if (numCandidates == 0)
        return FALSE;
    *entrance = candidates[DungeonRandom() % numCandidates];
    for (i = 0; i < numCandidates; i++)
        if (candidates[i] != *entrance)
            room->cells[candidates[i] / ROOM_CELLS][candidates[i] % ROOM_CELLS] = CELL_WALL;
    Room_PocketDistances(room, *entrance, dist);
    for (i = 0; i < ROOM_CELLS * ROOM_CELLS; i++)
    {
        if (room->cells[i / ROOM_CELLS][i % ROOM_CELLS] != CELL_POCKET)
            continue;
        if (dist[i] == 0xFF)
            room->cells[i / ROOM_CELLS][i % ROOM_CELLS] = CELL_WALL;
        else
            size++;
    }
    if (size < 5)
        return FALSE;

    numCandidates = 0;
    for (i = 0; i < ROOM_CELLS * ROOM_CELLS; i++)
    {
        y = i / ROOM_CELLS;
        if (room->cells[y][i % ROOM_CELLS] != CELL_POCKET || dist[i] < 3)
            continue;
        if (room->index == 0 && !IsLadderInGoal(room) && (y == 0 || room->cells[y - 1][i % ROOM_CELLS] != CELL_WALL))
            continue;
        if (room->index == 0 && (room->type == PUZZLE_TYPE_VENTS || room->type == PUZZLE_TYPE_CRUST)
         && !Room_IsMidFace(room, i % ROOM_CELLS, y - 1))
            continue;
        if (dist[i] > best)
        {
            best = dist[i];
            numCandidates = 0;
        }
        if (dist[i] == best)
            candidates[numCandidates++] = i;
    }
    if (numCandidates == 0)
        return FALSE;
    *goal = candidates[DungeonRandom() % numCandidates];
    x = (*goal % ROOM_CELLS) * RANDOM_DUNGEON_CELL_SIZE;
    y = (*goal / ROOM_CELLS) * RANDOM_DUNGEON_CELL_SIZE;
    if (room->index == 0 && IsLadderInGoal(room))
    {
        // The ladder: on the goal's top row, the player arriving below it.
        room->prizeX = x + (DungeonRandom() & 1);
        room->prizeY = y;
    }
    else if (room->index == 0)
    {
        // The hollow is at the foot of the tree above the goal.
        room->prizeX = x;
        room->prizeY = y - RANDOM_DUNGEON_CELL_SIZE;
    }
    else
    {
        // The prize lies on the goal's top row (not under leaves).
        room->prizeX = x + (DungeonRandom() & 1);
        room->prizeY = y;
    }
    // The entrance tile: one next to the path.
    x = (*entrance % ROOM_CELLS) * RANDOM_DUNGEON_CELL_SIZE;
    y = (*entrance / ROOM_CELLS) * RANDOM_DUNGEON_CELL_SIZE;
    for (i = 0; i < 4; i++)
    {
        s32 tx = x + (i & 1), ty = y + (i >> 1);
        if (IsNextToPath(room, tx, ty))
        {
            room->openX = tx;
            room->openY = ty;
            break;
        }
    }
    return TRUE;
}

// Tries random clearings until one needs at least two switch presses, keeping
// the best one found; the player can always walk back out.
// Puts the prize on the goal tile farthest in (with every gate down), so it
// never cuts off any of the clearing.
static void Gates_PlacePrize(const struct RandomDungeonTheme *theme, struct PuzzleRoom *room, u32 goal)
{
    u8 dist[ROOM_TILES * ROOM_TILES], queue[ROOM_TILES * ROOM_TILES];
    u32 head = 0, tail = 0, d, best = 0;
    s32 x, y;

    memset(dist, 0xFF, sizeof(dist));
    dist[room->openY * ROOM_TILES + room->openX] = 0;
    queue[tail++] = room->openY * ROOM_TILES + room->openX;
    while (head < tail)
    {
        u32 pos = queue[head++];
        for (d = 0; d < 4; d++)
        {
            x = pos % ROOM_TILES + sPuzzleDirs[d][0];
            y = pos / ROOM_TILES + sPuzzleDirs[d][1];
            if (!InRoom(x, y) || dist[y * ROOM_TILES + x] != 0xFF
             || !(Gates_IsEverPassable(room, x, y) || (x == room->prizeX && y == room->prizeY)))
                continue;
            dist[y * ROOM_TILES + x] = dist[pos] + 1;
            queue[tail++] = y * ROOM_TILES + x;
        }
    }
    room->tiles[room->prizeY][room->prizeX] = PUZZLE_TILE_GOAL;
    for (y = 0; y < RANDOM_DUNGEON_CELL_SIZE; y++)
    {
        for (x = 0; x < RANDOM_DUNGEON_CELL_SIZE; x++)
        {
            s32 tx = (goal % ROOM_CELLS) * RANDOM_DUNGEON_CELL_SIZE + x, ty = (goal / ROOM_CELLS) * RANDOM_DUNGEON_CELL_SIZE + y;
            u8 tileDist = dist[ty * ROOM_TILES + tx];
            if (room->tiles[ty][tx] == PUZZLE_TILE_GOAL && tileDist != 0xFF && tileDist >= best && !IsUnderLeaves(theme, room, tx, ty)
             && !IsOnRim(theme, room, tx, ty))
            {
                best = tileDist;
                room->prizeX = tx;
                room->prizeY = ty;
            }
        }
    }
    room->tiles[room->prizeY][room->prizeX] = PUZZLE_TILE_FLOOR;
}

static bool32 Gates_Generate(const struct RandomDungeonTheme *theme, struct PuzzleRoom *room, u32 minGoalDist)
{
    u8 best[ROOM_TILES][ROOM_TILES], dist[ROOM_CELLS * ROOM_CELLS];
    s32 bestPresses = 0, wanted;
    u32 attempt, entrance, goal;

    if (!Gates_ShapeClearing(room, &entrance, &goal, dist) || dist[goal] < minGoalDist)
        return FALSE;
    wanted = (dist[goal] >= 4) ? 2 : 1;
    // Switch rooms: more presses the deeper the floor.
    if (room->type == PUZZLE_TYPE_BARRIERS && dist[goal] >= 6)
        wanted = 3 + (VarGet(VAR_RANDOM_DUNGEON_FLOOR) >= 3);
    else if (room->type == PUZZLE_TYPE_BARRIERS && dist[goal] >= 4)
        wanted = 3;
    for (attempt = 0; attempt < (room->type == PUZZLE_TYPE_BARRIERS ? 28 : 24) && bestPresses < wanted; attempt++)
    {
        s32 presses;

        Gates_Fill(theme, room, entrance, goal, dist);
        presses = Gates_Solve(room);
        if (presses > bestPresses && Gates_CanAlwaysLeave(room))
        {
            memcpy(best, room->tiles, sizeof(best));
            bestPresses = presses;
        }
    }
    if (bestPresses == 0)
        return FALSE;
    memcpy(room->tiles, best, sizeof(best));
    Gates_FillPockets(theme, room);
    if (room->index != 0)
        Gates_PlacePrize(theme, room, goal);
    return TRUE;
}

// --- Cracked floor ----------------------------------------------------------

// Where the crack may run: the field, away from the path (it only meets the
// path at its ends).
static bool32 Cracked_IsInner(const struct PuzzleRoom *room, s32 x, s32 y)
{
    return CellOfTile(room, x, y) == CELL_POCKET && !IsNextToPath(room, x, y);
}

static u32 Cracked_CountFreeNeighbors(const struct PuzzleRoom *room, const bool8 *used, s32 x, s32 y)
{
    u32 d, count = 0;

    for (d = 0; d < 4; d++)
    {
        s32 nx = x + sPuzzleDirs[d][0], ny = y + sPuzzleDirs[d][1];
        if (Cracked_IsInner(room, nx, ny) && !used[ny * ROOM_TILES + nx])
            count++;
    }
    return count;
}

// A random crack that keeps to itself (it mostly goes where it has the fewest
// ways on, so it winds through the field), from the edge of the field by the
// path to another such edge. Its tiles are cracked floor; the rest of the field
// is rubble. Tiles of the crack that touch without being next to each other on
// it are what make it a puzzle.
static u32 Cracked_Walk(struct PuzzleRoom *room, u8 *path, u32 minLength, u32 maxLength)
{
    bool8 used[ROOM_TILES * ROOM_TILES];
    u8 edges[ROOM_TILES * ROOM_TILES];
    u32 numEdges = 0, len = 0, i, d;
    s32 x, y;

    for (y = 0; y < ROOM_TILES; y++)
        for (x = 0; x < ROOM_TILES; x++)
            if (CellOfTile(room, x, y) == CELL_POCKET && IsNextToPath(room, x, y))
                edges[numEdges++] = y * ROOM_TILES + x;
    if (numEdges < 2)
        return 0;
    memset(used, FALSE, sizeof(used));
    i = edges[DungeonRandom() % numEdges];
    x = i % ROOM_TILES;
    y = i / ROOM_TILES;
    path[len++] = i;
    used[i] = TRUE;
    while (len < maxLength - 1)
    {
        u8 options[4];
        u32 count = 0, fewest = 5;

        for (d = 0; d < 4; d++)
        {
            s32 nx = x + sPuzzleDirs[d][0], ny = y + sPuzzleDirs[d][1];
            if (Cracked_IsInner(room, nx, ny) && !used[ny * ROOM_TILES + nx])
                options[count++] = d;
        }
        if (count == 0)
            break;
        if (DungeonRandom() % 4 != 0)
        {
            // Keep only the steps with the fewest ways on.
            u32 kept = 0;
            for (i = 0; i < count; i++)
                fewest = min(fewest, Cracked_CountFreeNeighbors(room, used, x + sPuzzleDirs[options[i]][0], y + sPuzzleDirs[options[i]][1]));
            for (i = 0; i < count; i++)
                if (Cracked_CountFreeNeighbors(room, used, x + sPuzzleDirs[options[i]][0], y + sPuzzleDirs[options[i]][1]) == fewest)
                    options[kept++] = options[i];
            count = kept;
        }
        d = options[DungeonRandom() % count];
        x += sPuzzleDirs[d][0];
        y += sPuzzleDirs[d][1];
        path[len] = y * ROOM_TILES + x;
        used[path[len++]] = TRUE;
    }
    // End on another edge tile, so the player can walk out.
    while (len + 1 >= minLength && len > 1)
    {
        s32 lx = path[len - 1] % ROOM_TILES, ly = path[len - 1] / ROOM_TILES;
        for (d = 0; d < 4; d++)
        {
            s32 nx = lx + sPuzzleDirs[d][0], ny = ly + sPuzzleDirs[d][1];
            if (CellOfTile(room, nx, ny) == CELL_POCKET && IsNextToPath(room, nx, ny) && !used[ny * ROOM_TILES + nx])
            {
                path[len++] = ny * ROOM_TILES + nx;
                return len;
            }
        }
        used[path[--len]] = FALSE;
    }
    return 0;
}

// Picks the nook for the prize or the ladder: a wall cell off the path, with
// rock on its other sides. Its mouth is shut by a boulder and rubble.
static bool32 Cracked_PlaceVault(struct PuzzleRoom *room)
{
    u8 candidates[ROOM_CELLS * ROOM_CELLS], mouths[ROOM_CELLS * ROOM_CELLS];
    u32 numCandidates = 0, d, cell, mouth;
    s32 x, y, inX, inY, mouthX, mouthY;
    bool32 boulderFirst;

    for (y = 1; y < ROOM_CELLS - 1; y++)
    {
        for (x = 1; x < ROOM_CELLS - 1; x++)
        {
            if (room->cells[y][x] != CELL_WALL || CountCellNeighbors(room, x, y, CELL_PATH) != 1
             || CountCellNeighbors(room, x, y, CELL_POCKET) != 0)
                continue;
            for (d = 0; d < 4; d++)
                if (room->cells[y + sPuzzleDirs[d][1]][x + sPuzzleDirs[d][0]] == CELL_PATH)
                    break;
            // A ladder needs open ground below it, so the way down's nook
            // doesn't open upwards.
            if (room->index == 0 && d == SIDE_UP)
                continue;
            mouths[numCandidates] = d;
            candidates[numCandidates++] = y * ROOM_CELLS + x;
        }
    }
    if (numCandidates == 0)
        return FALSE;
    d = DungeonRandom() % numCandidates;
    cell = candidates[d];
    mouth = mouths[d];
    room->cells[cell / ROOM_CELLS][cell % ROOM_CELLS] = CELL_VAULT;
    x = (cell % ROOM_CELLS) * RANDOM_DUNGEON_CELL_SIZE;
    y = (cell / ROOM_CELLS) * RANDOM_DUNGEON_CELL_SIZE;

    // The mouth is the cell's side facing the path; the rest is inside.
    boulderFirst = DungeonRandom() & 1;
    for (d = 0; d < 2; d++)
    {
        switch (mouth)
        {
        case SIDE_UP:    mouthX = x + d; mouthY = y;     inX = x + d; inY = y + 1; break;
        case SIDE_DOWN:  mouthX = x + d; mouthY = y + 1; inX = x + d; inY = y;     break;
        case SIDE_LEFT:  mouthX = x;     mouthY = y + d; inX = x + 1; inY = y + d; break;
        default:         mouthX = x + 1; mouthY = y + d; inX = x;     inY = y + d; break;
        }
        room->tiles[mouthY][mouthX] = ((d == 0) == boulderFirst) ? PUZZLE_TILE_BARRIER : PUZZLE_TILE_OBSTACLE;
        room->tiles[inY][inX] = PUZZLE_TILE_FLOOR;
        if (d == 0)
        {
            room->prizeX = inX;
            room->prizeY = inY;
        }
    }
    if (room->index == 0)
    {
        // The ladder: open ground below it, once the boulder's gone.
        switch (mouth)
        {
        case SIDE_DOWN:
            for (d = 0; d < 2; d++)
                if (room->tiles[y + 1][x + d] == PUZZLE_TILE_BARRIER)
                    room->prizeX = x + d;
            room->prizeY = y;
            break;
        case SIDE_LEFT:
            room->prizeX = x + 1;
            room->prizeY = y;
            break;
        case SIDE_RIGHT:
            room->prizeX = x;
            room->prizeY = y;
            break;
        }
    }
    return TRUE;
}

static bool32 Cracked_Generate(struct PuzzleRoom *room, u32 minLength)
{
    u8 path[MAX_CRACKED];
    u32 maxLength = min(minLength + 10, (u32)MAX_CRACKED), attempt, length = 0, i;
    s32 x, y;

    if (!Cracked_PlaceVault(room))
        return FALSE;
    for (y = 0; y < ROOM_TILES; y++)
        for (x = 0; x < ROOM_TILES; x++)
            if (CellOfTile(room, x, y) == CELL_POCKET)
                room->tiles[y][x] = PUZZLE_TILE_OBSTACLE;
    for (attempt = 0; attempt < 30 && length == 0; attempt++)
        length = Cracked_Walk(room, path, minLength, maxLength);
    if (length == 0)
        return FALSE;
    room->numCracked = length;
    for (i = 0; i < length; i++)
        room->tiles[path[i] / ROOM_TILES][path[i] % ROOM_TILES] = PUZZLE_TILE_CRACKED;
    room->openX = path[0] % ROOM_TILES;
    room->openY = path[0] / ROOM_TILES;
    return TRUE;
}

// --- Steam vents ------------------------------------------------------------

#define VENTS_OUT  (ROOM_TILES * ROOM_TILES) // Stepped out onto the path.
#define VENTS_LAVA_CHANCE 60 // Percent of vent fields cut by a strip of lava.

// The way the player is blasted, for the vent script (a slide per tile).
EWRAM_DATA u8 gRandomDungeonVentMovement[ROOM_TILES + 1] = {0};

// Whether the prize ball still lies in a side puzzle (it stops a blast).
static bool32 Vents_PrizeThere(const struct PuzzleRoom *room)
{
    return room->index != 0
        && !IsPrizeTaken(VarGet(VAR_RANDOM_DUNGEON_FLOOR) * RANDOM_DUNGEON_MAX_PRIZES_PER_FLOOR + room->index - 1);
}

static bool32 Vents_IsOpen(const struct PuzzleRoom *room, s32 x, s32 y, bool32 prizeThere)
{
    if (!InRoom(x, y))
        return FALSE;
    if (prizeThere && x == room->prizeX && y == room->prizeY)
        return FALSE;
    switch (CellOfTile(room, x, y))
    {
    case CELL_PATH:
        return IsPathTile(room, x, y);
    case CELL_POCKET:
        return room->tiles[y][x] == PUZZLE_TILE_VENT || room->tiles[y][x] == PUZZLE_TILE_FLOOR
            || room->tiles[y][x] == PUZZLE_TILE_GOAL || IsBeltTile(room->tiles[y][x]);
    default:
        return FALSE;
    }
}

static bool32 Vents_IsLava(const struct PuzzleRoom *room, s32 x, s32 y)
{
    return InRoom(x, y) && CellOfTile(room, x, y) == CELL_POCKET && room->tiles[y][x] == PUZZLE_TILE_LAVA;
}

// Conveyor belts (New Mauville) are searched like vents: a step onto a belt
// rides it the way it runs, on along any belts it leads onto, until the next
// tile is blocked (the player stops on the belt) or is plain floor. Belts are
// the game's sliding floor, so the ride needs no script.
#define BELTS_LOOP (-2) // The belts lead round in a circle: never allowed.

static s32 Belts_Ride(const struct PuzzleRoom *room, s32 x, s32 y, bool32 prizeThere)
{
    u32 steps = 0;

    while (IsBeltTile(room->tiles[y][x]))
    {
        u32 d = room->tiles[y][x] - PUZZLE_TILE_BELT_UP;
        s32 nx = x + sPuzzleDirs[d][0], ny = y + sPuzzleDirs[d][1];

        if (!Vents_IsOpen(room, nx, ny, prizeThere))
            break;
        if (CellOfTile(room, nx, ny) != CELL_POCKET)
            return VENTS_OUT;
        x = nx;
        y = ny;
        if (++steps > ROOM_TILES * ROOM_TILES)
            return BELTS_LOOP;
    }
    return y * ROOM_TILES + x;
}

// Where the player ends up blasted from a vent at (x, y) in direction d: on
// along the vents until the next tile is blocked or they reach plain ground.
// A blast carries them over lava to the ground beyond (sliding on if they
// land on a vent), unless there's nowhere to land: then it stops at the edge.
static u32 Vents_Slide(const struct PuzzleRoom *room, s32 x, s32 y, u32 d, bool32 prizeThere)
{
    while (room->tiles[y][x] == PUZZLE_TILE_VENT)
    {
        s32 nx = x + sPuzzleDirs[d][0], ny = y + sPuzzleDirs[d][1];

        while (Vents_IsLava(room, nx, ny))
        {
            nx += sPuzzleDirs[d][0];
            ny += sPuzzleDirs[d][1];
        }
        if (!Vents_IsOpen(room, nx, ny, prizeThere) || CellOfTile(room, nx, ny) != CELL_POCKET)
            break;
        x = nx;
        y = ny;
    }
    return y * ROOM_TILES + x;
}

// Where a step from (x, y) in direction d ends: -1 if the way is blocked,
// VENTS_OUT if it leaves the puzzle for the path.
static s32 Vents_Move(const struct PuzzleRoom *room, s32 x, s32 y, u32 d, bool32 prizeThere)
{
    s32 nx = x + sPuzzleDirs[d][0], ny = y + sPuzzleDirs[d][1];

    if (!Vents_IsOpen(room, nx, ny, prizeThere))
        return -1;
    if (CellOfTile(room, nx, ny) != CELL_POCKET)
        return VENTS_OUT;
    if (room->type == PUZZLE_TYPE_CONVEYORS)
        return Belts_Ride(room, nx, ny, prizeThere);
    return Vents_Slide(room, nx, ny, d, prizeThere);
}

static bool32 Vents_IsGoal(const struct PuzzleRoom *room, u32 pos, bool32 prizeThere)
{
    s32 x = pos % ROOM_TILES, y = pos / ROOM_TILES;

    if (room->tiles[y][x] == PUZZLE_TILE_GOAL)
        return TRUE;
    // Next to the prize ball, to pick it up.
    return prizeThere && abs(x - room->prizeX) + abs(y - room->prizeY) == 1;
}

// Searches the field from its entrance. Returns the fewest steps (a blast
// counts as one) to reach the goal, or -1; dist gets every tile's (0xFF if never).
static s32 Vents_Solve(const struct PuzzleRoom *room, bool32 prizeThere, u8 *dist)
{
    u8 queue[ROOM_TILES * ROOM_TILES];
    u32 head = 0, tail = 0, d;
    s32 best = -1;

    memset(dist, 0xFF, ROOM_TILES * ROOM_TILES);
    dist[room->openY * ROOM_TILES + room->openX] = 0;
    queue[tail++] = room->openY * ROOM_TILES + room->openX;
    while (head < tail)
    {
        u32 pos = queue[head++];

        if (best < 0 && Vents_IsGoal(room, pos, prizeThere))
            best = dist[pos];
        for (d = 0; d < 4; d++)
        {
            s32 to = Vents_Move(room, pos % ROOM_TILES, pos / ROOM_TILES, d, prizeThere);
            if (to < 0 || to == VENTS_OUT || dist[to] != 0xFF)
                continue; // (A belt loop is weeded out by Belts_HasLoop.)
            dist[to] = dist[pos] + 1;
            queue[tail++] = to;
        }
    }
    return best;
}

// Where each move from each tile ends, for Vents_CanAlwaysLeave.
static EWRAM_DATA s16 sVentMoves[ROOM_TILES * ROOM_TILES * 4] = {0};

// Whether the player can get back out from everywhere they can reach.
static bool32 Vents_CanAlwaysLeave(const struct PuzzleRoom *room, bool32 prizeThere)
{
    u8 dist[ROOM_TILES * ROOM_TILES];
    bool8 canLeave[ROOM_TILES * ROOM_TILES] = {0};
    s16 *moves = sVentMoves;
    bool32 changed = TRUE;
    u32 pos, d;

    Vents_Solve(room, prizeThere, dist);
    // Blasts are worked out once; the passes below only look them up.
    for (pos = 0; pos < ROOM_TILES * ROOM_TILES; pos++)
        for (d = 0; d < 4; d++)
            moves[pos * 4 + d] = (dist[pos] == 0xFF) ? -1 : Vents_Move(room, pos % ROOM_TILES, pos / ROOM_TILES, d, prizeThere);
    while (changed)
    {
        changed = FALSE;
        for (pos = 0; pos < ROOM_TILES * ROOM_TILES; pos++)
        {
            if (dist[pos] == 0xFF || canLeave[pos])
                continue;
            for (d = 0; d < 4; d++)
            {
                s32 to = moves[pos * 4 + d];
                if (to == VENTS_OUT || (to >= 0 && canLeave[to]))
                {
                    canLeave[pos] = TRUE;
                    changed = TRUE;
                    break;
                }
            }
        }
    }
    for (pos = 0; pos < ROOM_TILES * ROOM_TILES; pos++)
        if (dist[pos] != 0xFF && !canLeave[pos])
            return FALSE;
    return TRUE;
}

// Covers the clearing in vents, with boulders to stop the player and now and
// then a patch of plain ground; the entrance and the goal are plain ground.
// Whether lava along a row (or column) of cells cuts the goal off from the
// entrance for someone walking.
static bool32 Vents_LavaCuts(const struct PuzzleRoom *room, u32 entrance, u32 goal, bool32 column, s32 line)
{
    bool8 seen[ROOM_CELLS * ROOM_CELLS] = {0};
    u8 queue[ROOM_CELLS * ROOM_CELLS];
    u32 head = 0, tail = 0, d;

    seen[entrance] = TRUE;
    queue[tail++] = entrance;
    while (head < tail)
    {
        u32 cell = queue[head++];
        if (cell == goal)
            return FALSE;
        for (d = 0; d < 4; d++)
        {
            s32 cx = cell % ROOM_CELLS + sPuzzleDirs[d][0], cy = cell / ROOM_CELLS + sPuzzleDirs[d][1];
            if (cx < 0 || cy < 0 || cx >= ROOM_CELLS || cy >= ROOM_CELLS || seen[cy * ROOM_CELLS + cx]
             || room->cells[cy][cx] != CELL_POCKET || (column ? cx : cy) == line)
                continue;
            seen[cy * ROOM_CELLS + cx] = TRUE;
            queue[tail++] = cy * ROOM_CELLS + cx;
        }
    }
    return TRUE;
}

// With lava, a straight strip of it (a row or column of cells between the
// entrance and the goal) cuts the clearing in two, so the far side is only
// reached by a blast over it.
static void Vents_Fill(struct PuzzleRoom *room, u32 entrance, u32 goal, const u8 *dist, bool32 lava)
{
    s32 x, y, lavaLine = -1;
    bool32 lavaColumn = FALSE;

    if (lava)
    {
        u8 lines[2 * ROOM_CELLS];
        u32 numLines = 0, i;
        s32 ex = entrance % ROOM_CELLS, ey = entrance / ROOM_CELLS, gx = goal % ROOM_CELLS, gy = goal / ROOM_CELLS;

        // Rows (and columns, +ROOM_CELLS) strictly between them that cut them apart.
        for (i = min(ey, gy) + 1; (s32)i < max(ey, gy); i++)
            if (Vents_LavaCuts(room, entrance, goal, FALSE, i))
                lines[numLines++] = i;
        for (i = min(ex, gx) + 1; (s32)i < max(ex, gx); i++)
            if (Vents_LavaCuts(room, entrance, goal, TRUE, i))
                lines[numLines++] = ROOM_CELLS + i;
        if (numLines > 0)
        {
            i = lines[DungeonRandom() % numLines];
            lavaColumn = (i >= ROOM_CELLS);
            lavaLine = i % ROOM_CELLS;
        }
    }

    for (y = 0; y < ROOM_TILES; y++)
    {
        for (x = 0; x < ROOM_TILES; x++)
        {
            u32 cell = (y / RANDOM_DUNGEON_CELL_SIZE) * ROOM_CELLS + x / RANDOM_DUNGEON_CELL_SIZE, roll;

            if (CellOfTile(room, x, y) != CELL_POCKET)
                continue;
            roll = DungeonRandom() % 100;
            if (cell == entrance)
                room->tiles[y][x] = PUZZLE_TILE_FLOOR;
            else if (cell == goal)
                room->tiles[y][x] = PUZZLE_TILE_GOAL;
            else if ((lavaColumn ? (s32)(cell % ROOM_CELLS) : (s32)(cell / ROOM_CELLS)) == lavaLine)
                room->tiles[y][x] = PUZZLE_TILE_LAVA;
            else if (roll < 16)
                room->tiles[y][x] = PUZZLE_TILE_OBSTACLE;
            else if (roll < 19)
                room->tiles[y][x] = PUZZLE_TILE_FLOOR;
            else
                room->tiles[y][x] = PUZZLE_TILE_VENT;
        }
    }
}

// Whether the goal can be reached without stepping on a single vent.
static bool32 Vents_WalkReachesGoal(const struct PuzzleRoom *room, bool32 prizeThere)
{
    bool8 seen[ROOM_TILES * ROOM_TILES] = {0};
    u8 queue[ROOM_TILES * ROOM_TILES];
    u32 head = 0, tail = 0, d;

    seen[room->openY * ROOM_TILES + room->openX] = TRUE;
    queue[tail++] = room->openY * ROOM_TILES + room->openX;
    while (head < tail)
    {
        u32 pos = queue[head++];

        if (Vents_IsGoal(room, pos, prizeThere))
            return TRUE;
        for (d = 0; d < 4; d++)
        {
            s32 x = pos % ROOM_TILES + sPuzzleDirs[d][0], y = pos / ROOM_TILES + sPuzzleDirs[d][1];
            if (!InRoom(x, y) || seen[y * ROOM_TILES + x] || CellOfTile(room, x, y) != CELL_POCKET
             || !Vents_IsOpen(room, x, y, prizeThere) || room->tiles[y][x] == PUZZLE_TILE_VENT || IsBeltTile(room->tiles[y][x]))
                continue;
            seen[y * ROOM_TILES + x] = TRUE;
            queue[tail++] = y * ROOM_TILES + x;
        }
    }
    return FALSE;
}

// Field tiles that can't even be walked to become boulders.
static void Vents_FillPockets(struct PuzzleRoom *room)
{
    bool8 seen[ROOM_TILES * ROOM_TILES] = {0};
    u8 queue[ROOM_TILES * ROOM_TILES];
    u32 head = 0, tail = 0, d;
    s32 x, y;

    seen[room->openY * ROOM_TILES + room->openX] = TRUE;
    queue[tail++] = room->openY * ROOM_TILES + room->openX;
    while (head < tail)
    {
        u32 pos = queue[head++];
        for (d = 0; d < 4; d++)
        {
            x = pos % ROOM_TILES + sPuzzleDirs[d][0];
            y = pos / ROOM_TILES + sPuzzleDirs[d][1];
            // (Blasts cross lava, so it doesn't cut anything off here.)
            if (!InRoom(x, y) || seen[y * ROOM_TILES + x] || CellOfTile(room, x, y) != CELL_POCKET
             || !(Vents_IsOpen(room, x, y, room->index != 0) || Vents_IsLava(room, x, y)))
                continue;
            seen[y * ROOM_TILES + x] = TRUE;
            queue[tail++] = y * ROOM_TILES + x;
        }
    }
    for (y = 0; y < ROOM_TILES; y++)
        for (x = 0; x < ROOM_TILES; x++)
            if (CellOfTile(room, x, y) == CELL_POCKET && !seen[y * ROOM_TILES + x]
             && room->tiles[y][x] != PUZZLE_TILE_LAVA
             && !(room->index != 0 && x == room->prizeX && y == room->prizeY))
                room->tiles[y][x] = PUZZLE_TILE_OBSTACLE;
}

// Tries random fields until one takes at least minMoves steps to cross,
// keeping the hardest; the player can always get back out (with the prize
// still there or taken).
// Scratch space for Vents_Generate (too big for the stack).
static EWRAM_DATA u8 sVentBest[ROOM_TILES][ROOM_TILES] = {0};
static EWRAM_DATA u8 sVentTileDist[ROOM_TILES * ROOM_TILES] = {0};

static bool32 Vents_Generate(struct PuzzleRoom *room, u32 minMoves)
{
    u8 *tileDist = sVentTileDist, dist[ROOM_CELLS * ROOM_CELLS];
    s32 bestMoves = 0;
    u32 attempt, entrance, goal;

    bool32 lava;

    if (!Gates_ShapeClearing(room, &entrance, &goal, dist) || dist[goal] < 3)
        return FALSE;
    lava = (DungeonRandom() % 100 < VENTS_LAVA_CHANCE);
    // Lava fields first if this one has lava (they fit less often), then plain ones.
    for (attempt = 0; attempt < 30 && bestMoves < (s32)minMoves + 2; attempt++)
    {
        s32 moves;

        if (lava && attempt == 15 && bestMoves < (s32)minMoves)
            lava = FALSE;
        Vents_Fill(room, entrance, goal, dist, lava);
        Vents_FillPockets(room);
        moves = Vents_Solve(room, room->index != 0, tileDist);
        // (A field that can be walked across without a blast isn't a puzzle.)
        if (moves > bestMoves && !Vents_WalkReachesGoal(room, room->index != 0)
         && Vents_CanAlwaysLeave(room, room->index != 0)
         && (room->index == 0 || Vents_CanAlwaysLeave(room, FALSE)))
        {
            memcpy(sVentBest, room->tiles, sizeof(sVentBest));
            bestMoves = moves;
        }
    }
    if (bestMoves < (s32)minMoves)
        return FALSE;
    memcpy(room->tiles, sVentBest, sizeof(sVentBest));
    return TRUE;
}

// --- Conveyor belts ----------------------------------------------------------

// Whether any belt leads round in a circle (the player would ride forever).
static bool32 Belts_HasLoop(const struct PuzzleRoom *room)
{
    s32 x, y;

    for (y = 0; y < ROOM_TILES; y++)
        for (x = 0; x < ROOM_TILES; x++)
            if (IsBeltTile(room->tiles[y][x]) && Belts_Ride(room, x, y, FALSE) == BELTS_LOOP)
                return TRUE;
    return FALSE;
}

// Whether the goal can still be reached (stopping as soon as it is).
static bool32 Belts_CanReachGoal(const struct PuzzleRoom *room, bool32 prizeThere)
{
    u8 *seen = sVentTileDist, queue[ROOM_TILES * ROOM_TILES];
    u32 head = 0, tail = 0, d;

    memset(seen, 0, ROOM_TILES * ROOM_TILES);
    seen[room->openY * ROOM_TILES + room->openX] = TRUE;
    queue[tail++] = room->openY * ROOM_TILES + room->openX;
    while (head < tail)
    {
        u32 pos = queue[head++];

        if (Vents_IsGoal(room, pos, prizeThere))
            return TRUE;
        for (d = 0; d < 4; d++)
        {
            s32 to = Vents_Move(room, pos % ROOM_TILES, pos / ROOM_TILES, d, prizeThere);
            if (to < 0 || to == VENTS_OUT || seen[to])
                continue;
            seen[to] = TRUE;
            queue[tail++] = to;
        }
    }
    return FALSE;
}

// Lays belts over the clearing in runs of a few tiles, some turning a corner
// partway, with a few crates; the entrance and the goal are plain floor. Runs
// go down one at a time, each kept only if the goal can still be reached and
// no belt leads round in a circle, until the goal can't be walked to.
static void Belts_Fill(const struct RandomDungeonTheme *theme, struct PuzzleRoom *room, u32 entrance, u32 goal)
{
    u8 starts[ROOM_TILES * ROOM_TILES], laid[8];
    u32 numTiles = 0, numStarts = 0, numBelts = 0, attempt;
    bool32 prizeThere = (room->index != 0);
    s32 x, y;

    for (y = 0; y < ROOM_TILES; y++)
    {
        for (x = 0; x < ROOM_TILES; x++)
        {
            u32 cell = (y / RANDOM_DUNGEON_CELL_SIZE) * ROOM_CELLS + x / RANDOM_DUNGEON_CELL_SIZE;

            if (CellOfTile(room, x, y) != CELL_POCKET)
                continue;
            if (cell == goal)
                room->tiles[y][x] = PUZZLE_TILE_GOAL;
            else if (cell != entrance && !IsOnRim(theme, room, x, y) && DungeonRandom() % 100 < 7)
                room->tiles[y][x] = PUZZLE_TILE_OBSTACLE;
            else
                room->tiles[y][x] = PUZZLE_TILE_FLOOR;
            if (room->tiles[y][x] == PUZZLE_TILE_FLOOR && cell != entrance && !IsOnRim(theme, room, x, y))
                starts[numStarts++] = y * ROOM_TILES + x;
            numTiles++;
        }
    }
    if (!Belts_CanReachGoal(room, prizeThere))
    {
        // The crates shut the goal off: clear them.
        for (y = 0; y < ROOM_TILES; y++)
            for (x = 0; x < ROOM_TILES; x++)
                if (CellOfTile(room, x, y) == CELL_POCKET && room->tiles[y][x] == PUZZLE_TILE_OBSTACLE)
                    room->tiles[y][x] = PUZZLE_TILE_FLOOR;
    }
    for (attempt = 0; attempt < 45 && numStarts > 0 && numBelts * 100 < numTiles * 55; attempt++)
    {
        u32 d = DungeonRandom() % 4, length = DungeonRandomRange(3, 6), turn = DungeonRandomRange(0, 3), i, numLaid = 0;
        u32 start = starts[DungeonRandom() % numStarts];

        x = start % ROOM_TILES;
        y = start / ROOM_TILES;
        for (i = 0; i < length + 3 && numLaid < ARRAY_COUNT(laid); i++)
        {
            u32 cell = (y / RANDOM_DUNGEON_CELL_SIZE) * ROOM_CELLS + x / RANDOM_DUNGEON_CELL_SIZE;

            if (!InRoom(x, y) || CellOfTile(room, x, y) != CELL_POCKET || room->tiles[y][x] != PUZZLE_TILE_FLOOR
             || cell == entrance || cell == goal || IsOnRim(theme, room, x, y))
                break;
            // Partway along, now and then it turns a corner.
            if (i == turn && turn != 0 && (DungeonRandom() & 1))
                d = (d < 2) ? 2 + (DungeonRandom() & 1) : (DungeonRandom() & 1);
            room->tiles[y][x] = PUZZLE_TILE_BELT_UP + d;
            laid[numLaid++] = y * ROOM_TILES + x;
            if (i + 1 >= length && (DungeonRandom() & 1))
                break;
            x += sPuzzleDirs[d][0];
            y += sPuzzleDirs[d][1];
        }
        if (numLaid == 0)
            continue;
        // (A new circle would have to run through the new belts.)
        for (i = 0; i < numLaid; i++)
            if (Belts_Ride(room, laid[i] % ROOM_TILES, laid[i] / ROOM_TILES, FALSE) == BELTS_LOOP)
                break;
        if (i < numLaid || !Belts_CanReachGoal(room, prizeThere))
        {
            while (numLaid > 0)
            {
                numLaid--;
                room->tiles[laid[numLaid] / ROOM_TILES][laid[numLaid] % ROOM_TILES] = PUZZLE_TILE_FLOOR;
            }
            continue;
        }
        numBelts += numLaid;
    }
}

static EWRAM_DATA u8 sBeltBest[ROOM_TILES][ROOM_TILES] = {0};

// Tries random belt fields until one takes at least minMoves steps (a ride
// counts as one) and can't be walked across without riding, keeping the
// hardest; the player can always get back out and never rides in a circle.
static bool32 Belts_Generate(const struct RandomDungeonTheme *theme, struct PuzzleRoom *room, u32 minMoves)
{
    u8 dist[ROOM_CELLS * ROOM_CELLS];
    s32 bestMoves = 0;
    u32 attempt, entrance, goal;

    if (!Gates_ShapeClearing(room, &entrance, &goal, dist) || dist[goal] < 3)
        return FALSE;
    for (attempt = 0; attempt < 12 && bestMoves < (s32)minMoves; attempt++)
    {
        s32 moves;

        Belts_Fill(theme, room, entrance, goal);
        Vents_FillPockets(room);
        moves = Vents_Solve(room, room->index != 0, sVentTileDist);
        if (moves > bestMoves && !Vents_WalkReachesGoal(room, room->index != 0)
         && Vents_CanAlwaysLeave(room, room->index != 0)
         && (room->index == 0 || Vents_CanAlwaysLeave(room, FALSE)))
        {
            memcpy(sBeltBest, room->tiles, sizeof(sBeltBest));
            bestMoves = moves;
        }
    }
    if (bestMoves < (s32)minMoves)
        return FALSE;
    memcpy(room->tiles, sBeltBest, sizeof(sBeltBest));
    return TRUE;
}

// The player stepped onto a vent at (x, y) in the room: blast them along.
static const u8 *Vents_OnStep(struct PuzzleRoom *room, s32 x, s32 y)
{
    static const u8 sDirOfFacing[] = {[DIR_SOUTH] = SIDE_DOWN, [DIR_NORTH] = SIDE_UP, [DIR_WEST] = SIDE_LEFT, [DIR_EAST] = SIDE_RIGHT};
    static const u8 sSlides[] = {[SIDE_UP] = MOVEMENT_ACTION_SLIDE_UP, [SIDE_DOWN] = MOVEMENT_ACTION_SLIDE_DOWN,
                                 [SIDE_LEFT] = MOVEMENT_ACTION_SLIDE_LEFT, [SIDE_RIGHT] = MOVEMENT_ACTION_SLIDE_RIGHT};
    static const u8 sJumps2[] = {[SIDE_UP] = MOVEMENT_ACTION_JUMP_2_UP, [SIDE_DOWN] = MOVEMENT_ACTION_JUMP_2_DOWN,
                                 [SIDE_LEFT] = MOVEMENT_ACTION_JUMP_2_LEFT, [SIDE_RIGHT] = MOVEMENT_ACTION_JUMP_2_RIGHT};
    static const u8 sJumps3[] = {[SIDE_UP] = MOVEMENT_ACTION_JUMP_3_UP, [SIDE_DOWN] = MOVEMENT_ACTION_JUMP_3_DOWN,
                                 [SIDE_LEFT] = MOVEMENT_ACTION_JUMP_3_LEFT, [SIDE_RIGHT] = MOVEMENT_ACTION_JUMP_3_RIGHT};
    u32 facing = GetPlayerFacingDirection(), d, end, count = 0, left;
    s32 cx, cy;

    if (facing < DIR_SOUTH || facing > DIR_EAST)
        return NULL;
    d = sDirOfFacing[facing];
    end = Vents_Slide(room, x, y, d, Vents_PrizeThere(room));
    left = abs((s32)(end % ROOM_TILES) - x) + abs((s32)(end / ROOM_TILES) - y);
    if (left == 0)
        return NULL;
    // A slide per tile, and a leap like a ledge jump over each stretch of lava.
    cx = x;
    cy = y;
    while (left > 0 && count < ARRAY_COUNT(gRandomDungeonVentMovement) - 1)
    {
        u32 span = 1;

        while (span < left && Vents_IsLava(room, cx + sPuzzleDirs[d][0] * span, cy + sPuzzleDirs[d][1] * span))
            span++;
        if (span == 1)
        {
            gRandomDungeonVentMovement[count++] = sSlides[d];
        }
        else
        {
            // Over and onto the ground beyond: 2 or 3 tiles a jump.
            u32 jumped = 0;
            while (jumped < span && count < ARRAY_COUNT(gRandomDungeonVentMovement) - 1)
            {
                u32 rest = span - jumped;
                u32 len = (rest == 2 || rest == 4) ? 2 : 3;
                if (rest == 1)
                    len = 1;
                gRandomDungeonVentMovement[count++] = (len == 1) ? sSlides[d] : (len == 2 ? sJumps2[d] : sJumps3[d]);
                jumped += len;
            }
        }
        cx += sPuzzleDirs[d][0] * span;
        cy += sPuzzleDirs[d][1] * span;
        left -= span;
    }
    gRandomDungeonVentMovement[count] = MOVEMENT_ACTION_STEP_END;
    if (room->tiles[end / ROOM_TILES][end % ROOM_TILES] == PUZZLE_TILE_GOAL && !IsPuzzleSolved(room))
        SetPuzzleSolved(room);
    return RandomDungeon_EventScript_VentBlast;
}

// --- Quicksand --------------------------------------------------------------
//
// The desert's field of firm sand cut across by whirlpools of quicksand, each
// round a sinkhole. The ripples point the way it pulls: after each step onto
// it the player is dragged a tile that way, round the sinkhole on the outer
// ring, into it from the middle of the inner ring. Dragged (or stepping) into
// a sinkhole, they sink and come up where the field is entered. (A whirlpool
// that only pulled inwards could never be left once stepped on.) The goal
// (the prize, or the ladder down) is firm ground at the far end.

#define QUICKSAND_SANK 0x7FFF

static EWRAM_DATA u16 sQuicksandQueue[ROOM_TILES * ROOM_TILES * 8] = {0};

static bool32 Quicksand_IsSand(u32 tile)
{
    return tile >= PUZZLE_TILE_SAND_UP && tile <= PUZZLE_TILE_SAND_RIGHT;
}

static bool32 Quicksand_IsOpen(const struct PuzzleRoom *room, s32 x, s32 y, bool32 prizeThere)
{
    u32 tile;

    if (!InRoom(x, y) || (prizeThere && x == room->prizeX && y == room->prizeY))
        return FALSE;
    switch (CellOfTile(room, x, y))
    {
    case CELL_PATH:
        return IsPathTile(room, x, y);
    case CELL_POCKET:
        tile = room->tiles[y][x];
        return tile == PUZZLE_TILE_FLOOR || tile == PUZZLE_TILE_GOAL || tile == PUZZLE_TILE_SINKHOLE || Quicksand_IsSand(tile);
    default:
        return FALSE;
    }
}

// Where a step from (x, y) in direction d ends, after the quicksand's pull:
// -1 if the way is blocked, VENTS_OUT onto the path, QUICKSAND_SANK into a sinkhole.
static s32 Quicksand_Move(const struct PuzzleRoom *room, s32 x, s32 y, u32 d, bool32 prizeThere)
{
    s32 nx = x + sPuzzleDirs[d][0], ny = y + sPuzzleDirs[d][1];
    u32 tile;

    if (!Quicksand_IsOpen(room, nx, ny, prizeThere))
        return -1;
    if (CellOfTile(room, nx, ny) != CELL_POCKET)
        return VENTS_OUT;
    tile = room->tiles[ny][nx];
    if (tile == PUZZLE_TILE_SINKHOLE)
        return QUICKSAND_SANK;
    if (Quicksand_IsSand(tile))
    {
        s32 px = nx + sPuzzleDirs[tile - PUZZLE_TILE_SAND_UP][0], py = ny + sPuzzleDirs[tile - PUZZLE_TILE_SAND_UP][1];
        if (Quicksand_IsOpen(room, px, py, prizeThere) && CellOfTile(room, px, py) == CELL_POCKET)
        {
            if (room->tiles[py][px] == PUZZLE_TILE_SINKHOLE)
                return QUICKSAND_SANK;
            return py * ROOM_TILES + px;
        }
    }
    return ny * ROOM_TILES + nx;
}

// The fewest steps onto quicksand (walking on firm ground is free) that take
// the player from the field's entrance to the goal, or -1.
static s32 Quicksand_Solve(const struct PuzzleRoom *room, bool32 prizeThere)
{
    u8 cost[ROOM_TILES * ROOM_TILES];
    u16 *deque = sQuicksandQueue;
    u32 head = ARRAY_COUNT(sQuicksandQueue) / 2, tail = head, d;
    u32 start = room->openY * ROOM_TILES + room->openX;

    memset(cost, 0xFF, sizeof(cost));
    cost[start] = 0;
    deque[tail++] = start;
    while (head < tail)
    {
        u32 pos = deque[head++];
        s32 x = pos % ROOM_TILES, y = pos / ROOM_TILES;

        if (Vents_IsGoal(room, pos, prizeThere))
            return cost[pos];
        for (d = 0; d < 4; d++)
        {
            s32 to = Quicksand_Move(room, x, y, d, prizeThere);
            u32 step;

            if (to < 0 || to == VENTS_OUT || to == QUICKSAND_SANK)
                continue;
            step = Quicksand_IsSand(room->tiles[y + sPuzzleDirs[d][1]][x + sPuzzleDirs[d][0]]);
            if (cost[to] <= cost[pos] + step)
                continue;
            cost[to] = cost[pos] + step;
            // (A 0-1 search: free steps go to the front.)
            if (step == 0 && head > 0)
                deque[--head] = to;
            else if (tail < ARRAY_COUNT(sQuicksandQueue))
                deque[tail++] = to;
        }
    }
    return -1;
}

// Whether the goal can be reached on firm ground alone.
static bool32 Quicksand_WalkReachesGoal(const struct PuzzleRoom *room, bool32 prizeThere)
{
    bool8 seen[ROOM_TILES * ROOM_TILES] = {0};
    u8 queue[ROOM_TILES * ROOM_TILES];
    u32 head = 0, tail = 0, d;

    seen[room->openY * ROOM_TILES + room->openX] = TRUE;
    queue[tail++] = room->openY * ROOM_TILES + room->openX;
    while (head < tail)
    {
        u32 pos = queue[head++];

        if (Vents_IsGoal(room, pos, prizeThere))
            return TRUE;
        for (d = 0; d < 4; d++)
        {
            s32 x = pos % ROOM_TILES + sPuzzleDirs[d][0], y = pos / ROOM_TILES + sPuzzleDirs[d][1];
            if (!InRoom(x, y) || seen[y * ROOM_TILES + x] || CellOfTile(room, x, y) != CELL_POCKET
             || !Quicksand_IsOpen(room, x, y, prizeThere)
             || (room->tiles[y][x] != PUZZLE_TILE_FLOOR && room->tiles[y][x] != PUZZLE_TILE_GOAL))
                continue;
            seen[y * ROOM_TILES + x] = TRUE;
            queue[tail++] = y * ROOM_TILES + x;
        }
    }
    return FALSE;
}

#define QUICKSAND_RADIUS 2 // How far round its sinkhole a whirlpool of quicksand reaches.

// The way a whirlpool's quicksand pulls at (dx, dy) from its sinkhole: round
// the sinkhole (clockwise or not) on its outer ring and its inner ring's
// corners, straight in on the rest of the inner ring.
static u32 Quicksand_Pull(s32 dx, s32 dy, bool32 clockwise)
{
    s32 k = max(abs(dx), abs(dy));
    u32 d;

    if (k == 1 && (dx == 0 || dy == 0))
        return (dx < 0) ? SIDE_RIGHT : (dx > 0) ? SIDE_LEFT : (dy < 0) ? SIDE_DOWN : SIDE_UP;
    // Clockwise (with y going down): right along the top, down the right side,
    // left along the bottom and up the left side.
    if (dy == -k && dx < k)
        d = SIDE_RIGHT;
    else if (dx == k && dy < k)
        d = SIDE_DOWN;
    else if (dy == k && dx > -k)
        d = SIDE_LEFT;
    else
        d = SIDE_UP;
    if (!clockwise)
    {
        // The other way round: back along the ring.
        if (dy == -k && dx > -k)
            d = SIDE_LEFT;
        else if (dx == -k && dy < k)
            d = SIDE_DOWN;
        else if (dy == k && dx < k)
            d = SIDE_RIGHT;
        else
            d = SIDE_UP;
    }
    return d;
}

// Turns the firm ground round each sinkhole (within QUICKSAND_RADIUS tiles
// across) into a whirlpool of quicksand. The entrance and the goal stay firm.
// Each whirlpool turns its own way, from where its sinkhole is.
static void Quicksand_Flow(struct PuzzleRoom *room, u32 entrance, u32 goal)
{
    s32 x, y, sx, sy;

    for (y = 0; y < ROOM_TILES; y++)
        for (x = 0; x < ROOM_TILES; x++)
            if (CellOfTile(room, x, y) == CELL_POCKET && Quicksand_IsSand(room->tiles[y][x]))
                room->tiles[y][x] = PUZZLE_TILE_FLOOR; // (Worked out afresh each time a sinkhole is added.)
    for (sy = 0; sy < ROOM_TILES; sy++)
    {
        for (sx = 0; sx < ROOM_TILES; sx++)
        {
            bool32 clockwise = HashU32(sx * 31 + sy * 7) & 1;

            if (CellOfTile(room, sx, sy) != CELL_POCKET || room->tiles[sy][sx] != PUZZLE_TILE_SINKHOLE)
                continue;
            for (y = sy - QUICKSAND_RADIUS; y <= sy + QUICKSAND_RADIUS; y++)
            {
                for (x = sx - QUICKSAND_RADIUS; x <= sx + QUICKSAND_RADIUS; x++)
                {
                    u32 cell = (y / RANDOM_DUNGEON_CELL_SIZE) * ROOM_CELLS + x / RANDOM_DUNGEON_CELL_SIZE;

                    if (!InRoom(x, y) || CellOfTile(room, x, y) != CELL_POCKET || room->tiles[y][x] != PUZZLE_TILE_FLOOR
                     || cell == entrance || cell == goal)
                        continue;
                    room->tiles[y][x] = PUZZLE_TILE_SAND_UP + Quicksand_Pull(x - sx, y - sy, clockwise);
                }
            }
        }
    }
}

// Whether (x, y) is in, or right beside, the given cell.
static bool32 Quicksand_IsNearCell(s32 x, s32 y, u32 cell)
{
    s32 cx = (cell % ROOM_CELLS) * RANDOM_DUNGEON_CELL_SIZE, cy = (cell / ROOM_CELLS) * RANDOM_DUNGEON_CELL_SIZE;

    return x >= cx - 1 && x <= cx + RANDOM_DUNGEON_CELL_SIZE && y >= cy - 1 && y <= cy + RANDOM_DUNGEON_CELL_SIZE;
}

static bool32 Quicksand_WalkReachesGoal(const struct PuzzleRoom *room, bool32 prizeThere);

// Firm sand with a little rubble and whirlpools of quicksand, each round a
// sinkhole; the entrance and the goal are firm. Whirlpools are added, mostly
// on the way over (distIn, distOut: each cell's distance from the entrance
// and the goal), until it's cut off: the player has to find a way round their
// edges.
static void Quicksand_Fill(struct PuzzleRoom *room, u32 entrance, u32 goal, u32 maxSinkholes, const u8 *distIn, const u8 *distOut)
{
    u32 attempt, placed, d;
    s32 x, y, bestX = 0, bestY = 0, bestScore;

    for (y = 0; y < ROOM_TILES; y++)
    {
        for (x = 0; x < ROOM_TILES; x++)
        {
            u32 cell = (y / RANDOM_DUNGEON_CELL_SIZE) * ROOM_CELLS + x / RANDOM_DUNGEON_CELL_SIZE;

            if (CellOfTile(room, x, y) != CELL_POCKET)
                continue;
            if (cell == goal)
                room->tiles[y][x] = PUZZLE_TILE_GOAL;
            else if (cell != entrance && DungeonRandom() % 100 < 8)
                room->tiles[y][x] = PUZZLE_TILE_OBSTACLE;
            else
                room->tiles[y][x] = PUZZLE_TILE_FLOOR;
        }
    }
    // Sinkholes away from the entrance and the goal, and from each other.
    for (placed = 0; placed < maxSinkholes && Quicksand_WalkReachesGoal(room, room->index != 0); placed++)
    {
        u8 candidates[ROOM_TILES * ROOM_TILES];
        u32 numCandidates = 0;
        bool32 onRoute = (DungeonRandom() % 4 != 0);

        for (y = 0; y < ROOM_TILES; y++)
        {
            for (x = 0; x < ROOM_TILES; x++)
            {
                bool32 ok = (CellOfTile(room, x, y) == CELL_POCKET && room->tiles[y][x] == PUZZLE_TILE_FLOOR
                          && !Quicksand_IsNearCell(x, y, entrance) && !Quicksand_IsNearCell(x, y, goal));
                s32 nx, ny;
                for (ny = y - 4; ny <= y + 4 && ok; ny++)
                    for (nx = x - 4; nx <= x + 4 && ok; nx++)
                        if (InRoom(nx, ny) && room->tiles[ny][nx] == PUZZLE_TILE_SINKHOLE && CellOfTile(room, nx, ny) == CELL_POCKET)
                            ok = FALSE;
                if (ok)
                    candidates[numCandidates++] = y * ROOM_TILES + x;
            }
        }
        if (numCandidates == 0)
            break;
        // The best of a few spots: on the way over (or now and then anywhere).
        bestScore = 0x7FFF;
        for (attempt = 0; attempt < (onRoute ? 6 : 1); attempt++)
        {
            u32 pos = candidates[DungeonRandom() % numCandidates];
            u32 cell = (pos / ROOM_TILES / RANDOM_DUNGEON_CELL_SIZE) * ROOM_CELLS + (pos % ROOM_TILES) / RANDOM_DUNGEON_CELL_SIZE;
            s32 score = distIn[cell] + distOut[cell];
            if (score < bestScore)
            {
                bestScore = score;
                bestX = pos % ROOM_TILES;
                bestY = pos / ROOM_TILES;
            }
        }
        room->tiles[bestY][bestX] = PUZZLE_TILE_SINKHOLE;
        // (Rubble right beside it would leave a hole in the whirlpool.)
        for (d = 0; d < 4; d++)
        {
            s32 nx = bestX + sPuzzleDirs[d][0], ny = bestY + sPuzzleDirs[d][1];
            if (InRoom(nx, ny) && CellOfTile(room, nx, ny) == CELL_POCKET && room->tiles[ny][nx] == PUZZLE_TILE_OBSTACLE)
                room->tiles[ny][nx] = PUZZLE_TILE_FLOOR;
        }
        Quicksand_Flow(room, entrance, goal);
    }
}

// Field tiles that can't even be reached become rubble.
static void Quicksand_FillPockets(struct PuzzleRoom *room)
{
    bool8 seen[ROOM_TILES * ROOM_TILES] = {0};
    u8 queue[ROOM_TILES * ROOM_TILES];
    u32 head = 0, tail = 0, d;
    s32 x, y;

    seen[room->openY * ROOM_TILES + room->openX] = TRUE;
    queue[tail++] = room->openY * ROOM_TILES + room->openX;
    while (head < tail)
    {
        u32 pos = queue[head++];
        for (d = 0; d < 4; d++)
        {
            x = pos % ROOM_TILES + sPuzzleDirs[d][0];
            y = pos / ROOM_TILES + sPuzzleDirs[d][1];
            if (!InRoom(x, y) || seen[y * ROOM_TILES + x] || CellOfTile(room, x, y) != CELL_POCKET
             || !Quicksand_IsOpen(room, x, y, FALSE))
                continue;
            seen[y * ROOM_TILES + x] = TRUE;
            queue[tail++] = y * ROOM_TILES + x;
        }
    }
    for (y = 0; y < ROOM_TILES; y++)
        for (x = 0; x < ROOM_TILES; x++)
            if (CellOfTile(room, x, y) == CELL_POCKET && !seen[y * ROOM_TILES + x])
                room->tiles[y][x] = PUZZLE_TILE_OBSTACLE;
}

// Tries random fields until one takes at least minSteps steps onto quicksand
// to cross, keeping the hardest.
static bool32 Quicksand_Generate(struct PuzzleRoom *room, u32 minSteps)
{
    u8 dist[ROOM_CELLS * ROOM_CELLS], distOut[ROOM_CELLS * ROOM_CELLS];
    s32 bestSteps = 0;
    u32 attempt, entrance, goal, size = 0, i;

    if (!Gates_ShapeClearing(room, &entrance, &goal, dist) || dist[goal] < 3)
    {
        return FALSE;
    }
    for (i = 0; i < ROOM_CELLS * ROOM_CELLS; i++)
        size += (room->cells[i / ROOM_CELLS][i % ROOM_CELLS] == CELL_POCKET);
    Room_PocketDistances(room, goal, distOut);
    for (attempt = 0; attempt < 16 && bestSteps < (s32)minSteps + 1; attempt++)
    {
        s32 steps;

        Quicksand_Fill(room, entrance, goal, 2 + size / 6, dist, distOut);
        if (Quicksand_WalkReachesGoal(room, room->index != 0))
            continue;
        Quicksand_FillPockets(room);
        steps = Quicksand_Solve(room, room->index != 0);
        if (steps > bestSteps && !Quicksand_WalkReachesGoal(room, room->index != 0)
         && (room->index == 0 || Quicksand_Solve(room, FALSE) >= 0))
        {
            memcpy(sVentBest, room->tiles, sizeof(sVentBest));
            bestSteps = steps;
        }
    }
    if (bestSteps < (s32)minSteps)
        return FALSE;
    memcpy(room->tiles, sVentBest, sizeof(sVentBest));
    return TRUE;
}

// The player stepped onto quicksand (or a sinkhole) at (x, y) in the room.
static const u8 *Quicksand_OnStep(struct PuzzleRoom *room, s32 x, s32 y)
{
    static const u8 sWalks[] = {[SIDE_UP] = MOVEMENT_ACTION_WALK_SLOW_UP, [SIDE_DOWN] = MOVEMENT_ACTION_WALK_SLOW_DOWN,
                                [SIDE_LEFT] = MOVEMENT_ACTION_WALK_SLOW_LEFT, [SIDE_RIGHT] = MOVEMENT_ACTION_WALK_SLOW_RIGHT};
    struct RandomDungeonPuzzleProgress *progress = &gSaveBlock3Ptr->randomDungeonPuzzle;
    u32 tile = room->tiles[y][x], d;
    s32 originX, originY, nx, ny;

    // Sinking puts the player back where the field is entered.
    GetRoomOrigin(room, &originX, &originY);
    progress->returnX = originX + room->openX;
    progress->returnY = originY + room->openY;
    if (tile == PUZZLE_TILE_SINKHOLE)
        return RandomDungeon_EventScript_Sink;
    d = tile - PUZZLE_TILE_SAND_UP;
    nx = x + sPuzzleDirs[d][0];
    ny = y + sPuzzleDirs[d][1];
    if (!Quicksand_IsOpen(room, nx, ny, Vents_PrizeThere(room)) || CellOfTile(room, nx, ny) != CELL_POCKET)
        return NULL;
    // Dragged a tile, still facing the way they were going.
    gRandomDungeonVentMovement[0] = MOVEMENT_ACTION_LOCK_FACING_DIRECTION;
    gRandomDungeonVentMovement[1] = sWalks[d];
    gRandomDungeonVentMovement[2] = MOVEMENT_ACTION_UNLOCK_FACING_DIRECTION;
    gRandomDungeonVentMovement[3] = MOVEMENT_ACTION_STEP_END;
    if (room->tiles[ny][nx] == PUZZLE_TILE_SINKHOLE)
        return RandomDungeon_EventScript_QuicksandSink;
    return RandomDungeon_EventScript_QuicksandPull;
}

// --- Cooling lava -----------------------------------------------------------
//
// Not used by any dungeon for now (see sVolcanicTheme).
//
// The clearing is a pool of lava crossed by a winding line of crust in two
// sets that take turns: while one is hard (walkable) the other is molten. The
// line is cut into short runs of one set, with a slab of ground between runs
// to wait on, and a few dead ends lead off it. Hard crust blinks before it
// melts; standing on it when it does sends the player back to the way in.

// Scratch space (the stack is too small for it while a floor is generated).
static EWRAM_DATA u8 sCrustSeen[ROOM_TILES * ROOM_TILES] = {0};
static EWRAM_DATA u8 sCrustQueue[ROOM_TILES * ROOM_TILES] = {0};
static EWRAM_DATA u8 sCrustRoute[ROOM_TILES * ROOM_TILES] = {0};
static EWRAM_DATA u8 sCrustRouteIndex[ROOM_TILES * ROOM_TILES] = {0};

#define CRUST_PHASE_FRAMES 150 // How long each set stays hard.
#define CRUST_WARN_FRAMES  45  // How long hard crust blinks before it melts.
#define CRUST_MAX_RUN      4   // Crust tiles between slabs (easily walked in a phase).

// Which set is hard now: 0 for A, 1 for B.
static u32 Crust_HardSet(void)
{
    return (sCrustTimer / CRUST_PHASE_FRAMES) & 1;
}

static bool32 Crust_Blinking(void)
{
    u32 t = sCrustTimer % CRUST_PHASE_FRAMES;
    return t >= CRUST_PHASE_FRAMES - CRUST_WARN_FRAMES && ((t / 8) & 1);
}

static bool32 Crust_IsHard(const struct PuzzleRoom *room, u32 tile)
{
    return IsPuzzleSolved(room) || ((tile == PUZZLE_TILE_CRUST_B) == (Crust_HardSet() == 1));
}

static bool32 Crust_IsCrust(u32 tile)
{
    return tile == PUZZLE_TILE_CRUST_A || tile == PUZZLE_TILE_CRUST_B;
}

// Whether a tile is drawn as part of a lava pool (so its neighbours don't
// draw a bank against it): crust and slabs sit flush in the lava.
static bool32 Puzzle_IsLavaPiece(const struct PuzzleRoom *room, s32 x, s32 y)
{
    u32 tile;

    if (!InRoom(x, y) || CellOfTile(room, x, y) != CELL_POCKET)
        return FALSE;
    tile = room->tiles[y][x];
    return tile == PUZZLE_TILE_LAVA || Crust_IsCrust(tile) || tile == PUZZLE_TILE_ISLAND;
}

// Whether the goal can be walked to with the given sets of crust hard (bit 0: A, bit 1: B).
static bool32 Crust_Reaches(const struct PuzzleRoom *room, u32 hardSets)
{
    u8 *seen = sCrustSeen, *queue = sCrustQueue;
    u32 head = 0, tail = 0, d;

    memset(sCrustSeen, 0, sizeof(sCrustSeen));
    seen[room->openY * ROOM_TILES + room->openX] = TRUE;
    queue[tail++] = room->openY * ROOM_TILES + room->openX;
    while (head < tail)
    {
        u32 pos = queue[head++];

        if (room->tiles[pos / ROOM_TILES][pos % ROOM_TILES] == PUZZLE_TILE_GOAL)
            return TRUE;
        for (d = 0; d < 4; d++)
        {
            s32 x = pos % ROOM_TILES + sPuzzleDirs[d][0], y = pos / ROOM_TILES + sPuzzleDirs[d][1];
            u32 tile;

            if (!InRoom(x, y) || seen[y * ROOM_TILES + x] || CellOfTile(room, x, y) != CELL_POCKET)
                continue;
            if (room->index != 0 && x == room->prizeX && y == room->prizeY)
                continue;
            tile = room->tiles[y][x];
            if (!(tile == PUZZLE_TILE_FLOOR || tile == PUZZLE_TILE_GOAL || tile == PUZZLE_TILE_ISLAND
               || (tile == PUZZLE_TILE_CRUST_A && (hardSets & 1)) || (tile == PUZZLE_TILE_CRUST_B && (hardSets & 2))))
                continue;
            seen[y * ROOM_TILES + x] = TRUE;
            queue[tail++] = y * ROOM_TILES + x;
        }
    }
    return FALSE;
}

// Whether (x, y) is lava with nothing but lava (or rock) round it, bar (fromX, fromY).
static bool32 Crust_CanExtendTo(const struct PuzzleRoom *room, s32 x, s32 y, s32 fromX, s32 fromY)
{
    u32 d;

    if (!InRoom(x, y) || CellOfTile(room, x, y) != CELL_POCKET || room->tiles[y][x] != PUZZLE_TILE_LAVA)
        return FALSE;
    for (d = 0; d < 4; d++)
    {
        s32 nx = x + sPuzzleDirs[d][0], ny = y + sPuzzleDirs[d][1];
        if ((nx == fromX && ny == fromY) || !InRoom(nx, ny) || CellOfTile(room, nx, ny) != CELL_POCKET)
            continue;
        if (room->tiles[ny][nx] != PUZZLE_TILE_LAVA)
            return FALSE;
    }
    return TRUE;
}

// Lays the line of crust from the way in to the goal; returns how many runs it
// has (0 if the line touches itself, which would make shortcuts).
static u32 Crust_Fill(struct PuzzleRoom *room, u32 entrance, u32 goal)
{
    u8 *route = sCrustRoute, *routeIndex = sCrustRouteIndex;
    u8 cellPath[ROOM_CELLS * ROOM_CELLS];
    bool8 visited[ROOM_CELLS * ROOM_CELLS] = {0};
    u32 numRoute = 0, numCells = 0, cell, i, runs = 0, set = 0, decoys, step;
    s32 x, y, px = room->openX, py = room->openY;

    for (y = 0; y < ROOM_TILES; y++)
    {
        for (x = 0; x < ROOM_TILES; x++)
        {
            u32 c = (y / RANDOM_DUNGEON_CELL_SIZE) * ROOM_CELLS + x / RANDOM_DUNGEON_CELL_SIZE;
            if (CellOfTile(room, x, y) != CELL_POCKET)
                continue;
            room->tiles[y][x] = (c == entrance) ? PUZZLE_TILE_FLOOR : (c == goal) ? PUZZLE_TILE_GOAL : PUZZLE_TILE_LAVA;
        }
    }
    memset(sCrustRouteIndex, 0xFF, sizeof(sCrustRouteIndex));
    // A winding way through the cells (a random depth-first walk)...
    cellPath[numCells++] = entrance;
    visited[entrance] = TRUE;
    while (numCells > 0 && cellPath[numCells - 1] != goal)
    {
        u8 next[4];
        u32 numNext = 0, d;
        s32 cx = cellPath[numCells - 1] % ROOM_CELLS, cy = cellPath[numCells - 1] / ROOM_CELLS;

        for (d = 0; d < 4; d++)
        {
            s32 ncx = cx + sPuzzleDirs[d][0], ncy = cy + sPuzzleDirs[d][1];
            if (ncx >= 0 && ncy >= 0 && ncx < ROOM_CELLS && ncy < ROOM_CELLS && room->cells[ncy][ncx] == CELL_POCKET
             && !visited[ncy * ROOM_CELLS + ncx])
                next[numNext++] = ncy * ROOM_CELLS + ncx;
        }
        if (numNext == 0)
        {
            numCells--;
            continue;
        }
        cell = next[DungeonRandom() % numNext];
        visited[cell] = TRUE;
        cellPath[numCells++] = cell;
    }
    if (numCells == 0)
        return 0;
    // ...joined tile by tile.
    for (step = 1; step < numCells; step++)
    {
        u32 d;
        s32 cx = cellPath[step - 1] % ROOM_CELLS, nx, ny;

        cell = cellPath[step];
        nx = (cell % ROOM_CELLS) * RANDOM_DUNGEON_CELL_SIZE + (DungeonRandom() & 1);
        ny = (cell / ROOM_CELLS) * RANDOM_DUNGEON_CELL_SIZE + (DungeonRandom() & 1);
        // Along the way between the cells first, then across the new one.
        for (d = 0; d < 2; d++)
        {
            bool32 horizontal = ((cell % ROOM_CELLS) != (u32)cx) == (d == 0);
            while (horizontal ? px != nx : py != ny)
            {
                u32 pos;

                if (horizontal)
                    px += (nx > px) ? 1 : -1;
                else
                    py += (ny > py) ? 1 : -1;
                if (room->tiles[py][px] != PUZZLE_TILE_LAVA)
                    continue;
                pos = py * ROOM_TILES + px;
                // Doubled back on itself: cut out the loop.
                if (routeIndex[pos] != 0xFF)
                {
                    for (i = routeIndex[pos] + 1; i < numRoute; i++)
                        routeIndex[route[i]] = 0xFF;
                    numRoute = routeIndex[pos] + 1;
                    continue;
                }
                routeIndex[pos] = numRoute;
                route[numRoute++] = pos;
            }
        }
    }
    // Each tile of the line may only touch the tiles before and after it (and
    // the ends the ground they lead from and to).
    for (i = 0; i < numRoute; i++)
    {
        u32 d;
        for (d = 0; d < 4; d++)
        {
            s32 nx = route[i] % ROOM_TILES + sPuzzleDirs[d][0], ny = route[i] / ROOM_TILES + sPuzzleDirs[d][1];
            u32 n;

            if (!InRoom(nx, ny) || CellOfTile(room, nx, ny) != CELL_POCKET)
                continue;
            n = ny * ROOM_TILES + nx;
            if (routeIndex[n] != 0xFF && routeIndex[n] + 1 != i && routeIndex[n] != i + 1)
                return 0;
            if (room->tiles[ny][nx] == PUZZLE_TILE_FLOOR && i != 0)
                return 0;
            if (room->tiles[ny][nx] == PUZZLE_TILE_GOAL && i != numRoute - 1)
                return 0;
        }
    }
    // Runs of one set, a slab between them.
    for (i = 0; i < numRoute;)
    {
        u32 len = DungeonRandomRange(2, CRUST_MAX_RUN), k;

        for (k = 0; k < len && i < numRoute; k++, i++)
            room->tiles[route[i] / ROOM_TILES][route[i] % ROOM_TILES] = set ? PUZZLE_TILE_CRUST_B : PUZZLE_TILE_CRUST_A;
        runs++;
        if (i < numRoute)
        {
            room->tiles[route[i] / ROOM_TILES][route[i] % ROOM_TILES] = PUZZLE_TILE_ISLAND;
            i++;
            set ^= 1;
        }
    }
    // Dead ends off the line.
    decoys = DungeonRandomRange(2, 4);
    for (i = 0; i < 12 && decoys > 0 && numRoute > 0; i++)
    {
        u32 pos = route[DungeonRandom() % numRoute], tile = room->tiles[pos / ROOM_TILES][pos % ROOM_TILES];
        u32 d = DungeonRandom() % 4, len = DungeonRandomRange(1, 3), k;
        s32 fx = pos % ROOM_TILES, fy = pos / ROOM_TILES;

        if (!Crust_IsCrust(tile))
            continue;
        for (k = 0; k < len; k++)
        {
            s32 tx = fx + sPuzzleDirs[d][0], ty = fy + sPuzzleDirs[d][1];
            if (!Crust_CanExtendTo(room, tx, ty, fx, fy))
                break;
            room->tiles[ty][tx] = tile;
            fx = tx;
            fy = ty;
        }
        decoys -= (k > 0);
    }
    return runs;
}

static bool32 Crust_Generate(struct PuzzleRoom *room, u32 minRuns)
{
    u8 dist[ROOM_CELLS * ROOM_CELLS];
    u32 entrance, goal, attempt;

    if (!Gates_ShapeClearing(room, &entrance, &goal, dist) || dist[goal] < 3 || room->openX < 0)
        return FALSE;
    for (attempt = 0; attempt < 30; attempt++)
    {
        // Both sets are needed: neither gets the player across on its own.
        if (Crust_Fill(room, entrance, goal) >= minRuns
         && Crust_Reaches(room, 3) && !Crust_Reaches(room, 1) && !Crust_Reaches(room, 2))
            return TRUE;
    }
    return FALSE;
}

// --- Strength boulders --------------------------------------------------------
//
// A side room (Granite Cave, once the player can use Strength) whose prize is
// beyond a band of dark pits, two tiles deep. Boulders on the near side have
// to be pushed into the pits to fill a way across; a boulder in the wrong place
// can jam, and leaving the room puts everything back. A push that would shut
// the player in (away from the way in) doesn't budge.

#define BOULDER_NONE       0xFF // A boulder that's fallen into a pit.
#define BOULDER_MAX_STATES 600
#define BOULDER_HASH_SIZE  2048
#define BOULDER_MAX_PITS   32

struct BoulderState
{
    u8 boulders[3]; // Sorted; BOULDER_NONE when fallen.
    u8 player;      // The lowest tile the player can walk to.
    u32 filled;     // A bit per pit (sBoulderPitIndex).
};

static EWRAM_DATA u8 sBoulderPitIndex[ROOM_TILES * ROOM_TILES] = {0};
static EWRAM_DATA u8 sBoulderSeen2[ROOM_TILES * ROOM_TILES] = {0};

// Rooms with things to push: Strength boulders, or the desert's sliding dunes.
static bool32 HasBoulders(const struct PuzzleRoom *room)
{
    return room->type == PUZZLE_TYPE_BOULDERS || room->type == PUZZLE_TYPE_DUNES;
}

static bool32 CanUseStrength(void)
{
    return IsFieldMoveUnlocked(FIELD_MOVE_STRENGTH) && CheckBagHasItem(ITEM_HM04, 1);
}

static void Boulders_IndexPits(const struct PuzzleRoom *room)
{
    u32 i, n = 0;

    for (i = 0; i < ROOM_TILES * ROOM_TILES; i++)
    {
        sBoulderPitIndex[i] = 0xFF;
        if (room->tiles[i / ROOM_TILES][i % ROOM_TILES] == PUZZLE_TILE_PIT && n < BOULDER_MAX_PITS)
            sBoulderPitIndex[i] = n++;
    }
}

static bool32 Boulders_HasBoulder(const struct BoulderState *state, u32 pos)
{
    return state->boulders[0] == pos || state->boulders[1] == pos || state->boulders[2] == pos;
}

// Whether a boulder could go to (x, y): an open pit or ground, nothing on it.
static bool32 Boulders_CanTake(const struct PuzzleRoom *room, const struct BoulderState *state, s32 x, s32 y)
{
    u32 tile;

    if (!InRoom(x, y) || CellOfTile(room, x, y) != CELL_POCKET || Boulders_HasBoulder(state, y * ROOM_TILES + x))
        return FALSE;
    if (x == room->prizeX && y == room->prizeY)
        return FALSE;
    tile = room->tiles[y][x];
    return tile == PUZZLE_TILE_FLOOR || tile == PUZZLE_TILE_PIT || tile == PUZZLE_TILE_GOAL;
}

static bool32 Boulders_IsWalkable(const struct PuzzleRoom *room, const struct BoulderState *state, s32 x, s32 y)
{
    u32 tile, pit;

    if (!Boulders_CanTake(room, state, x, y))
        return FALSE;
    tile = room->tiles[y][x];
    pit = sBoulderPitIndex[y * ROOM_TILES + x];
    return tile != PUZZLE_TILE_PIT || (pit != 0xFF && (state->filled & (1u << pit)));
}

// Marks where the player can walk from start; returns the lowest such tile.
static u32 Boulders_Flood(const struct PuzzleRoom *room, const struct BoulderState *state, u32 start, u8 *seen)
{
    u8 *queue = sCrustQueue;
    u32 head = 0, tail = 0, lowest = start, d;

    memset(seen, 0, ROOM_TILES * ROOM_TILES);
    seen[start] = TRUE;
    queue[tail++] = start;
    while (head < tail)
    {
        u32 pos = queue[head++];

        lowest = min(lowest, pos);
        for (d = 0; d < 4; d++)
        {
            s32 x = pos % ROOM_TILES + sPuzzleDirs[d][0], y = pos / ROOM_TILES + sPuzzleDirs[d][1];
            if (!InRoom(x, y) || seen[y * ROOM_TILES + x] || !Boulders_IsWalkable(room, state, x, y))
                continue;
            seen[y * ROOM_TILES + x] = TRUE;
            queue[tail++] = y * ROOM_TILES + x;
        }
    }
    return lowest;
}

static void Boulders_Sort(struct BoulderState *state)
{
    u32 i, j;
    u8 temp;

    for (i = 0; i < 3; i++)
        for (j = i + 1; j < 3; j++)
            if (state->boulders[j] < state->boulders[i])
                SWAP(state->boulders[i], state->boulders[j], temp);
}

// Pushes boulder i in direction d, if the player could do it. FALSE if not.
static bool32 Boulders_Push(const struct PuzzleRoom *room, const struct BoulderState *state, const u8 *seen,
                            u32 i, u32 d, struct BoulderState *out)
{
    u32 pos = state->boulders[i], to, pit;
    s32 x = pos % ROOM_TILES, y = pos / ROOM_TILES;
    s32 bx = x - sPuzzleDirs[d][0], by = y - sPuzzleDirs[d][1];
    s32 tx = x + sPuzzleDirs[d][0], ty = y + sPuzzleDirs[d][1];

    if (pos == BOULDER_NONE || !InRoom(bx, by) || !seen[by * ROOM_TILES + bx] || !Boulders_CanTake(room, state, tx, ty))
        return FALSE;
    *out = *state;
    if (room->type == PUZZLE_TYPE_DUNES)
    {
        // A dune slides on until something stops it, or it sinks into a sinkhole.
        for (;;)
        {
            pit = sBoulderPitIndex[ty * ROOM_TILES + tx];
            if (room->tiles[ty][tx] == PUZZLE_TILE_PIT && pit != 0xFF && !(state->filled & (1u << pit)))
                break;
            if (!Boulders_CanTake(room, state, tx + sPuzzleDirs[d][0], ty + sPuzzleDirs[d][1]))
                break;
            tx += sPuzzleDirs[d][0];
            ty += sPuzzleDirs[d][1];
        }
    }
    to = ty * ROOM_TILES + tx;
    pit = sBoulderPitIndex[to];
    if (room->tiles[ty][tx] == PUZZLE_TILE_PIT && pit != 0xFF && !(state->filled & (1u << pit)))
    {
        out->boulders[i] = BOULDER_NONE;
        out->filled |= 1u << pit;
    }
    else
    {
        out->boulders[i] = to;
    }
    // The player steps where the boulder was; they must still be able to get out.
    out->player = Boulders_Flood(room, out, pos, sBoulderSeen2);
    if (!sBoulderSeen2[room->openY * ROOM_TILES + room->openX])
        return FALSE;
    Boulders_Sort(out);
    return TRUE;
}

static bool32 Boulders_ReachesGoal(const struct PuzzleRoom *room, const u8 *seen)
{
    u32 i;

    for (i = 0; i < ROOM_TILES * ROOM_TILES; i++)
        if (seen[i] && room->tiles[i / ROOM_TILES][i % ROOM_TILES] == PUZZLE_TILE_GOAL)
            return TRUE;
    return FALSE;
}

// The fewest pushes that get the player to the prize, or -1.
static s32 Boulders_Solve(const struct PuzzleRoom *room)
{
    struct BoulderState *states;
    u8 *depth;
    u16 *hash;
    u32 numStates = 0, head = 0, i;
    s32 result = -1;

    states = Alloc(BOULDER_MAX_STATES * sizeof(struct BoulderState));
    depth = Alloc(BOULDER_MAX_STATES);
    hash = AllocZeroed(BOULDER_HASH_SIZE * sizeof(u16));
    if (states == NULL || depth == NULL || hash == NULL)
        goto done;
    Boulders_IndexPits(room);
    memset(&states[0], 0, sizeof(states[0]));
    for (i = 0; i < 3; i++)
        states[0].boulders[i] = (i < room->numBoulders) ? room->boulders[i] : BOULDER_NONE;
    Boulders_Sort(&states[0]);
    states[0].player = Boulders_Flood(room, &states[0], room->openY * ROOM_TILES + room->openX, sCrustSeen);
    depth[0] = 0;
    numStates = 1;
    while (head < numStates)
    {
        struct BoulderState *state = &states[head];
        u32 d;

        Boulders_Flood(room, state, state->player, sCrustSeen);
        if (Boulders_ReachesGoal(room, sCrustSeen))
        {
            result = depth[head];
            break;
        }
        for (i = 0; i < 3; i++)
        {
            for (d = 0; d < 4; d++)
            {
                struct BoulderState next;
                u32 h, k;

                if (!Boulders_Push(room, state, sCrustSeen, i, d, &next))
                    continue;
                h = (next.boulders[0] * 7 + next.boulders[1] * 131 + next.boulders[2] * 1031 + next.player * 31 + next.filled * 2654435761u) % BOULDER_HASH_SIZE;
                for (k = 0; k < BOULDER_HASH_SIZE; k++, h = (h + 1) % BOULDER_HASH_SIZE)
                {
                    if (hash[h] == 0 || memcmp(&states[hash[h] - 1], &next, sizeof(next)) == 0)
                        break;
                }
                if (hash[h] != 0 || numStates >= BOULDER_MAX_STATES)
                    continue;
                states[numStates] = next;
                depth[numStates] = depth[head] + 1;
                hash[h] = ++numStates;
            }
        }
        head++;
    }
done:
    Free(states);
    Free(depth);
    Free(hash);
    return result;
}

static void Boulders_Fill(struct PuzzleRoom *room, u32 entrance, u32 goal, s32 line, bool32 column)
{
    u8 near[ROOM_CELLS * ROOM_CELLS] = {0};
    u8 queue[ROOM_CELLS * ROOM_CELLS];
    u32 head = 0, tail = 0, i, attempt;
    s32 x, y;

    // Which cells are on the way in's side of the pits.
    near[entrance] = TRUE;
    queue[tail++] = entrance;
    while (head < tail)
    {
        u32 cell = queue[head++], d;
        for (d = 0; d < 4; d++)
        {
            s32 cx = cell % ROOM_CELLS + sPuzzleDirs[d][0], cy = cell / ROOM_CELLS + sPuzzleDirs[d][1];
            if (cx < 0 || cy < 0 || cx >= ROOM_CELLS || cy >= ROOM_CELLS || near[cy * ROOM_CELLS + cx]
             || room->cells[cy][cx] != CELL_POCKET || (column ? cx : cy) == line)
                continue;
            near[cy * ROOM_CELLS + cx] = TRUE;
            queue[tail++] = cy * ROOM_CELLS + cx;
        }
    }
    for (y = 0; y < ROOM_TILES; y++)
    {
        for (x = 0; x < ROOM_TILES; x++)
        {
            u32 cell = (y / RANDOM_DUNGEON_CELL_SIZE) * ROOM_CELLS + x / RANDOM_DUNGEON_CELL_SIZE;
            u32 roll = DungeonRandom() % 100;

            if (CellOfTile(room, x, y) != CELL_POCKET)
                continue;
            if (cell == entrance)
                room->tiles[y][x] = PUZZLE_TILE_FLOOR;
            else if (cell == goal)
                room->tiles[y][x] = PUZZLE_TILE_GOAL;
            else if ((column ? (s32)(cell % ROOM_CELLS) : (s32)(cell / ROOM_CELLS)) == line)
                room->tiles[y][x] = PUZZLE_TILE_PIT;
            else if (roll < (near[cell] ? 14 : 10))
                room->tiles[y][x] = PUZZLE_TILE_OBSTACLE;
            else
                room->tiles[y][x] = PUZZLE_TILE_FLOOR;
        }
    }
    // Two or three boulders on the near side (not in the way in).
    room->numBoulders = 0;
    for (attempt = 0; attempt < 40 && room->numBoulders < 2 + (DungeonRandom() % 4 == 0); attempt++)
    {
        x = DungeonRandom() % ROOM_TILES;
        y = DungeonRandom() % ROOM_TILES;
        i = (y / RANDOM_DUNGEON_CELL_SIZE) * ROOM_CELLS + x / RANDOM_DUNGEON_CELL_SIZE;
        if (CellOfTile(room, x, y) != CELL_POCKET || !near[i] || i == entrance || room->tiles[y][x] != PUZZLE_TILE_FLOOR)
            continue;
        if ((room->numBoulders > 0 && room->boulders[0] == y * ROOM_TILES + x)
         || (room->numBoulders > 1 && room->boulders[1] == y * ROOM_TILES + x))
            continue;
        room->boulders[room->numBoulders++] = y * ROOM_TILES + x;
    }
}

static bool32 Boulders_Generate(struct PuzzleRoom *room, u32 minPushes)
{
    u8 dist[ROOM_CELLS * ROOM_CELLS], lines[2 * ROOM_CELLS];
    u32 entrance, goal, attempt, numLines = 0, i;
    s32 bestPushes = -1, ex, ey, gx, gy;
    u8 bestBoulders[3], bestCount = 0;

    if (!Gates_ShapeClearing(room, &entrance, &goal, dist) || dist[goal] < 3 || room->openX < 0)
        return FALSE;
    // The pits: a row or column of cells between the way in and the prize.
    ex = entrance % ROOM_CELLS;
    ey = entrance / ROOM_CELLS;
    gx = goal % ROOM_CELLS;
    gy = goal / ROOM_CELLS;
    for (i = min(ey, gy) + 1; (s32)i < max(ey, gy); i++)
        if (Vents_LavaCuts(room, entrance, goal, FALSE, i))
            lines[numLines++] = i;
    for (i = min(ex, gx) + 1; (s32)i < max(ex, gx); i++)
        if (Vents_LavaCuts(room, entrance, goal, TRUE, i))
            lines[numLines++] = ROOM_CELLS + i;
    if (numLines == 0)
        return FALSE;
    // (Dune rooms are common, so they settle sooner.)
    u32 tries = (room->type == PUZZLE_TYPE_DUNES) ? 6 : 12, enough = minPushes + (room->type == PUZZLE_TYPE_DUNES ? 1 : 2);

    for (attempt = 0; attempt < tries && bestPushes < (s32)enough; attempt++)
    {
        u32 line = lines[DungeonRandom() % numLines];
        s32 pushes;

        Boulders_Fill(room, entrance, goal, line % ROOM_CELLS, line >= ROOM_CELLS);
        if (room->numBoulders < 2)
            continue;
        pushes = Boulders_Solve(room);
        if (pushes > bestPushes)
        {
            bestPushes = pushes;
            memcpy(sVentBest, room->tiles, sizeof(sVentBest));
            memcpy(bestBoulders, room->boulders, sizeof(bestBoulders));
            bestCount = room->numBoulders;
        }
    }
    if (bestPushes < (s32)minPushes)
        return FALSE;
    memcpy(room->tiles, sVentBest, sizeof(sVentBest));
    memcpy(room->boulders, bestBoulders, sizeof(bestBoulders));
    room->numBoulders = bestCount;
    return TRUE;
}

// Where boulder i is now: BOULDER_NONE if it's in a pit (*pit set to where).
static u32 Boulders_Position(const struct PuzzleRoom *room, u32 i, u32 *pit)
{
    const struct RandomDungeonPuzzleProgress *progress = &gSaveBlock3Ptr->randomDungeonPuzzle;
    const u8 *positions = (const u8 *)&progress->visited[0];

    *pit = BOULDER_NONE;
    if (progress->chunk != room->chunk || positions[i] == 0)
        return room->boulders[i];
    if ((progress->visited[1] >> i) & 1)
    {
        *pit = positions[i];
        return BOULDER_NONE;
    }
    return positions[i];
}

static bool32 Boulders_IsPitFilled(const struct PuzzleRoom *room, s32 x, s32 y)
{
    u32 i, pit;

    if (IsPuzzleSolved(room))
        return TRUE;
    for (i = 0; i < room->numBoulders; i++)
        if (Boulders_Position(room, i, &pit) == BOULDER_NONE && pit == (u32)(y * ROOM_TILES + x))
            return TRUE;
    return FALSE;
}

// The boulders' state as the solver sees it.
static void Boulders_CurrentState(const struct PuzzleRoom *room, struct BoulderState *state)
{
    u32 i, pit;

    memset(state, 0, sizeof(*state));
    Boulders_IndexPits(room);
    for (i = 0; i < 3; i++)
    {
        state->boulders[i] = BOULDER_NONE;
        if (i >= room->numBoulders)
            continue;
        state->boulders[i] = Boulders_Position(room, i, &pit);
        if (pit != BOULDER_NONE && sBoulderPitIndex[pit] != 0xFF)
            state->filled |= 1u << sBoulderPitIndex[pit];
    }
}

static u32 Boulders_FlagOf(const struct PuzzleRoom *room, u32 i)
{
    // (Dunes can guard the way down too.)
    if (room->index == 0)
        return FLAG_TEMP_4 + i;
    return FLAG_TEMP_17 + (room->index - 1) * 3 + i;
}

// --- Setting up a floor's puzzles ------------------------------------------

static void WritePuzzleRoomFrame(const struct RandomDungeonTheme *theme, const struct PuzzleRoom *room, u16 wallTile)
{
    s32 baseX = (room->chunk % sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;
    s32 baseY = (room->chunk / sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;
    s32 cx, cy, x, y;

    for (cy = 0; cy < ROOM_CELLS; cy++)
    {
        for (cx = 0; cx < ROOM_CELLS; cx++)
        {
            if (room->cells[cy][cx] == CELL_WALL)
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
}

// The puzzle's patch: bigger for the way down and deeper floors.
static u32 GetPocketSize(const struct RandomDungeonTheme *theme, bool32 full, u32 shape)
{
    u32 floor = VarGet(VAR_RANDOM_DUNGEON_FLOOR);
    u32 size = (theme->puzzleType == PUZZLE_TYPE_GATES ? 9 : 11) + min(floor, 3u) + (full ? 2 : 0);

    // Switch rooms are walled off from their path, so they start out bigger.
    if (theme->puzzleType == PUZZLE_TYPE_BARRIERS)
        size += 6;

    // Rooms that won't fit one try smaller.
    return (shape / 4 >= size - 5) ? 5 : size - shape / 4;
}

// New Mauville's walls can't be drawn where two walls meet in a step (one
// wall's corner beside another's, overlapping by a cell, like a Z): the bottom
// face of one and the top face of the other fall in the same rows. Whether
// there's a step with its top-left at cell (x, y): upright ones span 2x3
// cells and sideways ones 3x2. mid gets the step's two middle cells.
static bool32 FindWallStep(bool32 (*isWall)(s32 x, s32 y), s32 x, s32 y, s32 mid[2][2])
{
    // Upright: wall (x,y),(x,y+1),(x+1,y+1),(x+1,y+2); floor (x+1,y),(x,y+2). Or mirrored.
    if (isWall(x, y + 1) && isWall(x + 1, y + 1)
     && ((isWall(x, y) && isWall(x + 1, y + 2) && !isWall(x + 1, y) && !isWall(x, y + 2))
      || (isWall(x + 1, y) && isWall(x, y + 2) && !isWall(x, y) && !isWall(x + 1, y + 2))))
    {
        mid[0][0] = x;     mid[0][1] = y + 1;
        mid[1][0] = x + 1; mid[1][1] = y + 1;
        return TRUE;
    }
    // Sideways: wall (x,y),(x+1,y),(x+1,y+1),(x+2,y+1); floor (x,y+1),(x+2,y). Or mirrored.
    if (isWall(x + 1, y) && isWall(x + 1, y + 1)
     && ((isWall(x, y) && isWall(x + 2, y + 1) && !isWall(x, y + 1) && !isWall(x + 2, y))
      || (isWall(x + 2, y) && isWall(x, y + 1) && !isWall(x, y) && !isWall(x + 2, y + 1))))
    {
        mid[0][0] = x + 1; mid[0][1] = y;
        mid[1][0] = x + 1; mid[1][1] = y + 1;
        return TRUE;
    }
    return FALSE;
}

static const struct RandomDungeonTheme *sStepTheme;

static bool32 IsFloorWallCell(s32 x, s32 y)
{
    return IsWallCell(sStepTheme, x, y);
}

// Whether a room's walls would make a step (see FindWallStep), with each
// other or with the walls round the chunk.
static const struct PuzzleRoom *sStepRoom;

static bool32 IsRoomWallCell(s32 x, s32 y)
{
    s32 baseX = (sStepRoom->chunk % sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;
    s32 baseY = (sStepRoom->chunk / sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;

    u32 i;

    if (x >= baseX && y >= baseY && x < baseX + ROOM_CELLS && y < baseY + ROOM_CELLS)
        return sStepRoom->cells[y - baseY][x - baseX] == CELL_WALL;
    // A room laid out before this one isn't on the map yet.
    for (i = 0; i < sNumPuzzleRooms; i++)
    {
        const struct PuzzleRoom *other = &sPuzzleRooms[i];
        s32 otherX = (other->chunk % sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;
        s32 otherY = (other->chunk / sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;

        if (other != sStepRoom && x >= otherX && y >= otherY && x < otherX + ROOM_CELLS && y < otherY + ROOM_CELLS)
            return other->cells[y - otherY][x - otherX] == CELL_WALL;
    }
    return IsWallCell(sStepTheme, x, y);
}

static bool32 Room_HasWallStep(const struct RandomDungeonTheme *theme, const struct PuzzleRoom *room)
{
    s32 baseX = (room->chunk % sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;
    s32 baseY = (room->chunk / sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;
    s32 x, y, mid[2][2];

    sStepTheme = theme;
    sStepRoom = room;
    for (y = baseY - 2; y < baseY + ROOM_CELLS; y++)
        for (x = baseX - 2; x < baseX + ROOM_CELLS; x++)
            if (FindWallStep(IsRoomWallCell, x, y, mid))
                return TRUE;
    return FALSE;
}

static void AddPuzzleRoom(const struct RandomDungeonTheme *theme, const struct FloorPlan *plan, u32 chunk, u32 index)
{
    struct PuzzleRoom *room = &sPuzzleRooms[sNumPuzzleRooms++];
    u32 savedRng = sRngState, shape, floor = VarGet(VAR_RANDOM_DUNGEON_FLOOR);
    u32 minCracked = min(14 + 2 * floor, 28u);
    u32 minMoves = (index == 0 ? 5 : 4) + min(floor, 2u);
    u32 minRuns = 2 + (index == 0 && floor >= 2);
    bool32 done = FALSE;

    memset(room, 0, sizeof(*room));
    room->chunk = chunk;
    room->index = index;
    SeedPuzzleRandom(chunk);
    // Strength puzzles only guard side prizes, and only once Strength can be used.
    // (Not rolled for at all otherwise, so the other rooms keep their shapes.)
    room->type = theme->puzzleType;
    if (theme->puzzleType2 != PUZZLE_TYPE_NONE
     && !(theme->puzzleType2 == PUZZLE_TYPE_BOULDERS && (index == 0 || !CanUseStrength()))
     && (DungeonRandom() & 1))
        room->type = theme->puzzleType2;
    for (shape = 0; shape < 24 && !done; shape++)
    {
        // A boulder room that won't fit becomes the dungeon's usual puzzle.
        if (shape == 12 && HasBoulders(room))
            room->type = theme->puzzleType;
        memset(room->tiles, PUZZLE_TILE_FLOOR, sizeof(room->tiles));
        if (!Room_Shape(room, plan->links[chunk], GetPocketSize(theme, index == 0, shape),
                        theme->puzzleType == PUZZLE_TYPE_GATES ? 25 : 40))
            continue;
        if (theme->noWallSteps && Room_HasWallStep(theme, room))
            continue;
        if (IsGatePuzzle(room->type))
            done = Gates_Generate(theme, room, (shape < 12) ? 4 : 3);
        else if (room->type == PUZZLE_TYPE_VENTS)
            done = Vents_Generate(room, (shape < 12) ? minMoves : minMoves - 1);
        else if (room->type == PUZZLE_TYPE_CONVEYORS)
            done = Belts_Generate(theme, room, (shape < 12) ? minMoves : minMoves - 1);
        else if (room->type == PUZZLE_TYPE_CRUST)
            done = Crust_Generate(room, (shape < 12) ? minRuns : 2);
        else if (room->type == PUZZLE_TYPE_BOULDERS)
            done = Boulders_Generate(room, 3 + min(floor, 3u));
        else if (room->type == PUZZLE_TYPE_DUNES)
            done = Boulders_Generate(room, 2 + min(floor, 3u));
        else if (room->type == PUZZLE_TYPE_QUICKSAND)
            done = Quicksand_Generate(room, (shape < 12) ? 2 + (floor >= 2) + (floor >= 4) : 2);
        else
            done = Cracked_Generate(room, (shape < 12) ? minCracked : max(minCracked - (shape - 11) * 2, 10u));
        // (Checked once the puzzle is laid out: some reshape the clearing.)
        if (done && theme->noWallSteps && Room_HasWallStep(theme, room))
            done = FALSE;
    }
    if (!done)
    {
        // Nothing fit (very unlikely): an open room, the prize or the way down in it.
        memset(room->cells, CELL_WALL, sizeof(room->cells));
        memset(room->tiles, PUZZLE_TILE_FLOOR, sizeof(room->tiles));
        {
            u8 anchors[4];
            s32 x, y;
            Room_OpenDoors(room, plan->links[chunk], anchors);
            for (y = 1; y < ROOM_CELLS - 1; y++)
                for (x = 1; x < ROOM_CELLS - 1; x++)
                    // A stub of wall, the way down in its middle (wide enough
                    // that a one-tile cave mouth sits in a straight face).
                    room->cells[y][x] = (y == 1 && x >= 1 && x <= 3) ? CELL_WALL : CELL_PATH;
        }
        room->prizeX = 2 * RANDOM_DUNGEON_CELL_SIZE;
        room->prizeY = (index == 0 && !theme->stairsOnFloor) ? RANDOM_DUNGEON_CELL_SIZE : 2 * RANDOM_DUNGEON_CELL_SIZE;
        room->numCracked = 0;
        room->openX = room->openY = -1;
    }
    Room_Decorate(theme, room);
    sRngState = savedRng;
}

// --- HM obstacles --------------------------------------------------------------

#define GATE_SHORTCUT_MIN_CHUNKS 3 // Doors the long way round, for a shortcut to be worth it.

// A door between two chunks, narrowed to one of its two cells: the edge cells
// on both sides of the boundary, the cells in front of them, and the edge
// cells of the door's other half. Always given from the upper or left chunk.
struct GateCrossing
{
    s16 approachA[2];
    s16 edgeA[2];
    s16 edgeB[2];
    s16 approachB[2];
    s16 otherA[2];
    s16 otherB[2];
    bool8 vertical; // The gap runs up and down.
};

static void GetGateCrossing(u32 chunkA, u32 side, u32 neighbor, u32 along, struct GateCrossing *out)
{
    s32 ax, ay, bx, by, other = 2 * RANDOM_DUNGEON_DOOR_CELL_START + RANDOM_DUNGEON_DOOR_CELLS - 1 - along;
    s32 last = RANDOM_DUNGEON_CHUNK_CELLS - 1;

    if (side == SIDE_UP || side == SIDE_LEFT)
    {
        u32 swap = chunkA;
        chunkA = neighbor;
        neighbor = swap;
        side = GetOppositeSide(side);
    }
    ax = (chunkA % sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;
    ay = (chunkA / sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;
    bx = (neighbor % sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;
    by = (neighbor / sGridWidth) * RANDOM_DUNGEON_CHUNK_CELLS;
    out->vertical = (side == SIDE_DOWN);
#define SET(cell, cx, cy) do { (cell)[0] = (cx); (cell)[1] = (cy); } while (0)
    if (out->vertical)
    {
        SET(out->approachA, ax + along, ay + last - 1);
        SET(out->edgeA, ax + along, ay + last);
        SET(out->edgeB, bx + along, by);
        SET(out->approachB, bx + along, by + 1);
        SET(out->otherA, ax + other, ay + last);
        SET(out->otherB, bx + other, by);
    }
    else
    {
        SET(out->approachA, ax + last - 1, ay + along);
        SET(out->edgeA, ax + last, ay + along);
        SET(out->edgeB, bx, by + along);
        SET(out->approachB, bx + 1, by + along);
        SET(out->otherA, ax + last, ay + other);
        SET(out->otherB, bx, by + other);
    }
#undef SET
}

// The obstacle stands across the start of the second chunk's edge cell; the
// gap is all four cells of the door.
static void SetGateTiles(const struct GateCrossing *crossing)
{
    s32 x = crossing->edgeB[0] * RANDOM_DUNGEON_CELL_SIZE, y = crossing->edgeB[1] * RANDOM_DUNGEON_CELL_SIZE;

    sGateX[0] = x;
    sGateY[0] = y;
    sGateX[1] = crossing->vertical ? x + 1 : x;
    sGateY[1] = crossing->vertical ? y : y + 1;
    sGapX = min(crossing->edgeA[0], crossing->otherA[0]) * RANDOM_DUNGEON_CELL_SIZE;
    sGapY = min(crossing->edgeA[1], crossing->otherA[1]) * RANDOM_DUNGEON_CELL_SIZE;
    sGapW = sGapH = 2 * RANDOM_DUNGEON_CELL_SIZE;
}

static void SaveGateCells(const struct GateCrossing *crossing, u16 *saved, bool32 restore)
{
    const s16 *cells[4] = {crossing->edgeA, crossing->edgeB, crossing->otherA, crossing->otherB};
    u32 i, n = 0;
    s32 x, y;

    for (i = 0; i < ARRAY_COUNT(cells); i++)
    {
        for (y = 0; y < RANDOM_DUNGEON_CELL_SIZE; y++)
        {
            for (x = 0; x < RANDOM_DUNGEON_CELL_SIZE; x++, n++)
            {
                u16 *tile = GetTile(cells[i][0] * RANDOM_DUNGEON_CELL_SIZE + x, cells[i][1] * RANDOM_DUNGEON_CELL_SIZE + y);
                if (restore)
                    *tile = saved[n];
                else
                    saved[n] = *tile;
            }
        }
    }
}

static void SetFloorCell(const struct RandomDungeonTheme *theme, s32 cellX, s32 cellY)
{
    s32 x, y;

    for (y = 0; y < RANDOM_DUNGEON_CELL_SIZE; y++)
        for (x = 0; x < RANDOM_DUNGEON_CELL_SIZE; x++)
            *GetTile(cellX * RANDOM_DUNGEON_CELL_SIZE + x, cellY * RANDOM_DUNGEON_CELL_SIZE + y) = theme->floorTile;
}

// Whether a door can take the obstacle at all: neither side a puzzle room,
// clear of the way in, ground in front of it on both sides, and (Cut trees)
// running up and down: across a gap running left and right the lower tree
// would stand under the leaves of the tree below it.
static bool32 CanGateCrossing(const struct RandomDungeonTheme *theme, const struct GateCrossing *crossing)
{
    s32 x = min(crossing->edgeA[0], crossing->otherA[0]) * RANDOM_DUNGEON_CELL_SIZE;
    s32 y = min(crossing->edgeA[1], crossing->otherA[1]) * RANDOM_DUNGEON_CELL_SIZE;

    if (theme->hmGate == HM_GATE_CUT && !crossing->vertical)
        return FALSE;
    if (IsPuzzleChunk(GetChunkAt(crossing->edgeA[0] * RANDOM_DUNGEON_CELL_SIZE, crossing->edgeA[1] * RANDOM_DUNGEON_CELL_SIZE))
     || IsPuzzleChunk(GetChunkAt(crossing->edgeB[0] * RANDOM_DUNGEON_CELL_SIZE, crossing->edgeB[1] * RANDOM_DUNGEON_CELL_SIZE)))
        return FALSE;
    if (OverlapsEntrance(theme, x - 1, y - 1, 2 * RANDOM_DUNGEON_CELL_SIZE + 2, 2 * RANDOM_DUNGEON_CELL_SIZE + 2))
        return FALSE;
    return !IsWallCell(theme, crossing->approachA[0], crossing->approachA[1])
        && !IsWallCell(theme, crossing->approachB[0], crossing->approachB[1]);
}

// Doors from one chunk to another through the floor's maze.
static u32 GetChunkDistance(const struct FloorPlan *plan, u32 from, u32 to)
{
    u8 dist[RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_MAX_GRID];
    u8 queue[RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_MAX_GRID];
    u32 head = 0, tail = 0, side, neighbor;

    memset(dist, 0xFF, sizeof(dist));
    dist[from] = 0;
    queue[tail++] = from;
    while (head < tail)
    {
        u32 chunk = queue[head++];
        if (chunk == to)
            return dist[chunk];
        for (side = 0; side < SIDE_COUNT; side++)
        {
            if ((plan->links[chunk] & (1 << side)) && GetNeighborChunk(chunk, side, &neighbor) && dist[neighbor] == 0xFF)
            {
                dist[neighbor] = dist[chunk] + 1;
                queue[tail++] = neighbor;
            }
        }
    }
    return 0xFF;
}

// A dead-end chunk (one door, not the way in or down) is shut off by the
// obstacle across half its door, the other half walled up.
static bool32 TryGateNook(const struct RandomDungeonTheme *theme, const struct FloorPlan *plan, u16 wallTile)
{
    u32 numChunks = sGridWidth * sGridHeight;
    u32 first = DungeonRandom() % numChunks, firstAlong = DungeonRandom() & 1;
    u32 i, j, side, neighbor;
    u16 saved[4 * RANDOM_DUNGEON_CELL_SIZE * RANDOM_DUNGEON_CELL_SIZE];

    for (i = 0; i < numChunks; i++)
    {
        u32 chunk = (first + i) % numChunks;
        u8 links = plan->links[chunk];

        if (chunk == plan->start || chunk == plan->exit || IsPuzzleChunk(chunk) || (links & (links - 1)) != 0 || links == 0)
            continue;
        for (side = 0; !(links & (1 << side)); side++)
            ;
        if (!GetNeighborChunk(chunk, side, &neighbor))
            continue;
        for (j = 0; j < RANDOM_DUNGEON_DOOR_CELLS; j++)
        {
            struct GateCrossing crossing;

            GetGateCrossing(chunk, side, neighbor, RANDOM_DUNGEON_DOOR_CELL_START + (firstAlong + j) % RANDOM_DUNGEON_DOOR_CELLS, &crossing);
            if (!CanGateCrossing(theme, &crossing)
             || IsWallCell(theme, crossing.edgeA[0], crossing.edgeA[1]) || IsWallCell(theme, crossing.edgeB[0], crossing.edgeB[1]))
                continue;
            SaveGateCells(&crossing, saved, FALSE);
            SetWallCell(crossing.otherA[0], crossing.otherA[1], wallTile);
            SetWallCell(crossing.otherB[0], crossing.otherB[1], wallTile);
            // Walling up half the door mustn't cut anything off.
            if (IsFloorConnected(sEntranceX, sEntranceY + 1))
            {
                SetGateTiles(&crossing);
                sGateKind = GATE_NOOK;
                sNookChunk = chunk;
                return TRUE;
            }
            SaveGateCells(&crossing, saved, TRUE);
        }
    }
    return FALSE;
}

// Two chunks side by side with no door between them, a long way apart through
// the maze, get one with the obstacle in it.
static bool32 TryGateShortcut(const struct RandomDungeonTheme *theme, const struct FloorPlan *plan)
{
    u32 numChunks = sGridWidth * sGridHeight;
    u32 chunk, side, neighbor, along;
    s32 best = -1, bestScore = 0;
    u16 saved[4 * RANDOM_DUNGEON_CELL_SIZE * RANDOM_DUNGEON_CELL_SIZE];
    struct GateCrossing crossing;

    for (chunk = 0; chunk < numChunks; chunk++)
    {
        for (side = SIDE_DOWN; side < SIDE_COUNT; side += 2) // Down and right, so each pair is tried once.
        {
            if ((plan->links[chunk] & (1 << side)) || !GetNeighborChunk(chunk, side, &neighbor))
                continue;
            for (along = RANDOM_DUNGEON_DOOR_CELL_START; along < RANDOM_DUNGEON_DOOR_CELL_START + RANDOM_DUNGEON_DOOR_CELLS; along++)
            {
                u32 distance = GetChunkDistance(plan, chunk, neighbor);
                s32 score;

                GetGateCrossing(chunk, side, neighbor, along, &crossing);
                if (distance < GATE_SHORTCUT_MIN_CHUNKS || !CanGateCrossing(theme, &crossing))
                    continue;
                score = distance * 16 + DungeonRandom() % 16;
                if (score > bestScore)
                {
                    bestScore = score;
                    best = (chunk * SIDE_COUNT + side) * RANDOM_DUNGEON_CHUNK_CELLS + along;
                }
            }
        }
    }
    if (best < 0)
        return FALSE;
    along = best % RANDOM_DUNGEON_CHUNK_CELLS;
    side = (best / RANDOM_DUNGEON_CHUNK_CELLS) % SIDE_COUNT;
    chunk = best / RANDOM_DUNGEON_CHUNK_CELLS / SIDE_COUNT;
    GetNeighborChunk(chunk, side, &neighbor);
    GetGateCrossing(chunk, side, neighbor, along, &crossing);
    SaveGateCells(&crossing, saved, FALSE);
    SetFloorCell(theme, crossing.edgeA[0], crossing.edgeA[1]);
    SetFloorCell(theme, crossing.edgeB[0], crossing.edgeB[1]);
    SetGateTiles(&crossing);
    // The floor must hold together without the shortcut (it always should,
    // as nothing was walled up).
    SetGateCollision(TRUE);
    if (!IsFloorConnected(sEntranceX, sEntranceY + 1))
    {
        SetGateCollision(FALSE);
        SaveGateCells(&crossing, saved, TRUE);
        return FALSE;
    }
    SetGateCollision(FALSE);
    sGateKind = GATE_SHORTCUT;
    return TRUE;
}

// The floor's HM obstacle, a nook or a shortcut half the time each (the
// other if there's nowhere for the one rolled). Small floors whose dead ends
// and gaps are taken by puzzle rooms and the ways in and down go without. Returns whether the floor's
// walls changed. Rolled from its own seed so the rest of the floor stays put.
static bool32 SetUpHMGate(const struct RandomDungeonTheme *theme, const struct FloorPlan *plan, u16 wallTile)
{
    u32 savedRng = sRngState;
    bool32 placed = FALSE;

    sGateKind = GATE_NONE;
    if (sEntranceX < 0 || !IsOpenTile(sEntranceX, sEntranceY + 1))
        return FALSE;
    sRngState = GetDungeonSeed(GetCurrentRandomDungeon(), VarGet(VAR_RANDOM_DUNGEON_DAY), VarGet(VAR_RANDOM_DUNGEON_FLOOR)) ^ 0x48474154;
    if (DungeonRandom() & 1)
        placed = TryGateNook(theme, plan, wallTile) || TryGateShortcut(theme, plan);
    else
        placed = TryGateShortcut(theme, plan) || TryGateNook(theme, plan, wallTile);
    sRngState = savedRng;
    return placed;
}

// Picks the floor's puzzle rooms (never the one with the way in) and rebuilds them.
static void SetUpPuzzleRooms(const struct RandomDungeonTheme *theme, const struct FloorPlan *plan, u16 wallTile)
{
    u32 numChunks = sGridWidth * sGridHeight;
    u32 numSide, i, attempt;
    s32 x, y, entranceX, entranceY;
    u16 saved[16];

    sNumPuzzleRooms = 0;
    sCrustTimer = 0;
    sCrustDrawn = 0;
    sHasCrust = FALSE;
    if (theme->puzzleType != PUZZLE_TYPE_NONE)
    {
        if (plan->exit != plan->start && DungeonRandom() % 100 < RANDOM_DUNGEON_FULL_PUZZLE_CHANCE)
            AddPuzzleRoom(theme, plan, plan->exit, 0);
        numSide = DungeonRandomRange(1, RANDOM_DUNGEON_MAX_PRIZES_PER_FLOOR);
        for (i = 0, attempt = 0; i < numSide && attempt < 20; attempt++)
        {
            u32 chunk = DungeonRandom() % numChunks;
            if (chunk == plan->start || chunk == plan->exit || IsPuzzleChunk(chunk))
                continue;
            AddPuzzleRoom(theme, plan, chunk, 1 + i);
            i++;
        }
    }

    for (i = 0; i < sNumPuzzleRooms; i++)
    {
        WritePuzzleRoomFrame(theme, &sPuzzleRooms[i], wallTile);
        sHasCrust |= (sPuzzleRooms[i].type == PUZZLE_TYPE_CRUST);
    }
    if (!SetUpHMGate(theme, plan, wallTile) && sNumPuzzleRooms == 0)
        return;
    // Redraw the walls, keeping the way in (drawn over them already).
    entranceX = sEntranceX - theme->entranceMouthX;
    entranceY = sEntranceY - (theme->entranceHeight - 1);
    if (sEntranceX >= 0)
        for (y = 0; y < theme->entranceHeight; y++)
            for (x = 0; x < theme->entranceWidth; x++)
            {
                // Cleared to ground meanwhile: a lump of rock drawn with wall
                // pieces would otherwise grow into the rock around it.
                saved[y * theme->entranceWidth + x] = *GetTile(entranceX + x, entranceY + y);
                *GetTile(entranceX + x, entranceY + y) = theme->floorTile;
            }
    theme->autotile(theme);
    if (sEntranceX >= 0)
        for (y = 0; y < theme->entranceHeight; y++)
            for (x = 0; x < theme->entranceWidth; x++)
                *GetTile(entranceX + x, entranceY + y) = saved[y * theme->entranceWidth + x];
}

static void PlacePuzzleStairs(const struct RandomDungeonTheme *theme, const struct PuzzleRoom *room)
{
    s32 x, y;

    GetRoomOrigin(room, &x, &y);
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
        // (Only brown rubble in the cave, so the grey boulder stands out.)
        if (forest)
            *metatile = METATILE_Forest_MossyRock;
        else if (theme->puzzleType == PUZZLE_TYPE_BARRIERS && IsOnRim(theme, room, x, y))
        {
            // A barrier's place on a rim: left as the rim, still solid.
            s32 originX, originY;
            GetRoomOrigin(room, &originX, &originY);
            *metatile = Facility_TileFor(NULL, originX + x, originY + y);
        }
        else if (theme->puzzleType == PUZZLE_TYPE_BARRIERS)
            *metatile = ((x * 7 + y * 3) & 2) ? METATILE_Facility_Crates : METATILE_Facility_Crates3;
        else if (theme->puzzleType == PUZZLE_TYPE_VENTS)
            *metatile = METATILE_Volcanic_Boulder;
        else
            *metatile = ((x * 7 + y * 3) & 2) ? METATILE_Cave_Rubble2 : METATILE_Cave_Rubble;
        *blocked = TRUE;
        return TRUE;
    case PUZZLE_TILE_CRACKED:
    {
        bool32 broken = !playerHere && (solved || (active && IsCrackVisited(GetCrackedIndex(room, x, y))));
        *metatile = broken ? METATILE_Cave_CrackedFloor_Hole : METATILE_Cave_CrackedFloor;
        return TRUE;
    }
    case PUZZLE_TILE_GATE_A:
    case PUZZLE_TILE_GATE_B:
    case PUZZLE_TILE_GATE_C:
    case PUZZLE_TILE_GATE_D:
    {
        u32 state = active ? progress->gatesFlipped : 0;
        bool32 raised = !solved && !Gates_IsGateOpen(tile, state);
        if (room->type == PUZZLE_TYPE_BARRIERS)
        {
            // Blue barriers (the first set) and green ones, sunk into the floor when down.
            bool32 blue = (tile == PUZZLE_TILE_GATE_A || tile == PUZZLE_TILE_GATE_B);
            if (blue)
                *metatile = raised ? METATILE_Facility_Barrier_Blue : METATILE_Facility_Barrier_Blue_Down;
            else
                *metatile = raised ? METATILE_Facility_Barrier_Green : METATILE_Facility_Barrier_Green_Down;
        }
        else if (raised)
            *metatile = Forest_BushFor(theme, room, x, y);
        else if (IsUnderLeaves(theme, room, x, y))
            *metatile = (x % 2 == 0) ? METATILE_General_TallGrass_TreeLeft : METATILE_General_TallGrass_TreeRight;
        else
            *metatile = METATILE_General_TallGrass;
        *blocked = raised;
        return TRUE;
    }
    case PUZZLE_TILE_LEAVES:
        // A bush in front of the tree, so the way is shut by something that shows.
        *metatile = Forest_BushFor(theme, room, x, y);
        *blocked = TRUE;
        return TRUE;
    case PUZZLE_TILE_SWITCH:
        *metatile = (room->type == PUZZLE_TYPE_BARRIERS) ? METATILE_BikeShop_Button_Blue : METATILE_Forest_Flowers;
        return TRUE;
    case PUZZLE_TILE_SWITCH_2:
        *metatile = METATILE_BikeShop_Button_Green;
        return TRUE;
    case PUZZLE_TILE_BELT_UP:
    case PUZZLE_TILE_BELT_DOWN:
    case PUZZLE_TILE_BELT_LEFT:
    case PUZZLE_TILE_BELT_RIGHT:
        *metatile = METATILE_Facility_BeltUp + tile - PUZZLE_TILE_BELT_UP;
        return TRUE;
    case PUZZLE_TILE_FLOWERS:
        *metatile = METATILE_Forest_Flowers;
        return TRUE;
    case PUZZLE_TILE_GRASS:
        *metatile = METATILE_General_TallGrass;
        return TRUE;
    case PUZZLE_TILE_ISLAND:
        *metatile = METATILE_Volcanic_Floor;
        return TRUE;
    case PUZZLE_TILE_PIT:
        // Filled with a boulder: ground again.
        if (room->type == PUZZLE_TYPE_DUNES)
        {
            // A sinkhole: walked into, the player sinks (see Puzzle_OnStep).
            *metatile = Boulders_IsPitFilled(room, x, y) ? METATILE_Cave_Floor : METATILE_Desert_Sinkhole;
            return TRUE;
        }
        *blocked = !Boulders_IsPitFilled(room, x, y);
        *metatile = *blocked ? METATILE_Cave_CrackedFloor_Hole : METATILE_Cave_Floor;
        return TRUE;
    case PUZZLE_TILE_SAND_UP:
        *metatile = METATILE_Desert_Quicksand_Up;
        return TRUE;
    case PUZZLE_TILE_SAND_DOWN:
        *metatile = METATILE_Desert_Quicksand_Down;
        return TRUE;
    case PUZZLE_TILE_SAND_LEFT:
        *metatile = METATILE_Desert_Quicksand_Left;
        return TRUE;
    case PUZZLE_TILE_SAND_RIGHT:
        *metatile = METATILE_Desert_Quicksand_Right;
        return TRUE;
    case PUZZLE_TILE_SINKHOLE:
        *metatile = METATILE_Desert_Sinkhole;
        return TRUE;
    case PUZZLE_TILE_CRUST_A:
    case PUZZLE_TILE_CRUST_B:
    case PUZZLE_TILE_LAVA:
    {
        u32 sides = 0;

        if (tile != PUZZLE_TILE_LAVA && Crust_IsHard(room, tile))
        {
            // Hard crust blinks (still safe) just before it melts.
            if (solved || !Crust_Blinking())
            {
                *metatile = METATILE_Volcanic_Crust;
                return TRUE;
            }
        }
        else
        {
            *blocked = TRUE;
        }
        sides |= Puzzle_IsLavaPiece(room, x, y - 1) ? PATCH_N : 0;
        sides |= Puzzle_IsLavaPiece(room, x + 1, y) ? PATCH_E : 0;
        sides |= Puzzle_IsLavaPiece(room, x, y + 1) ? PATCH_S : 0;
        sides |= Puzzle_IsLavaPiece(room, x - 1, y) ? PATCH_W : 0;
        sides |= Puzzle_IsLavaPiece(room, x + 1, y - 1) ? PATCH_NE : 0;
        sides |= Puzzle_IsLavaPiece(room, x - 1, y - 1) ? PATCH_NW : 0;
        sides |= Puzzle_IsLavaPiece(room, x + 1, y + 1) ? PATCH_SE : 0;
        sides |= Puzzle_IsLavaPiece(room, x - 1, y + 1) ? PATCH_SW : 0;
        // The same pieces as the lava pools on the floor.
        *metatile = Volcanic_PatchPiece(sides, x, y, 0) & MAPGRID_METATILE_ID_MASK;
        return TRUE;
    }
    case PUZZLE_TILE_VENT:
        // Two puffs out of step with each other, so the field doesn't pulse as one.
        *metatile = (HashU32(x * 31 + y * 17) & 1) ? METATILE_Volcanic_Floor_Steam : METATILE_Volcanic_Floor_Steam2;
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

    GetRoomOrigin(room, &originX, &originY);
    for (y = 0; y < ROOM_TILES; y++)
    {
        for (x = 0; x < ROOM_TILES; x++)
        {
            u16 metatile, raw, *tile;
            bool32 blocked;

            tile = GetTile(originX + x, originY + y);
            if (!GetPuzzleMetatile(theme, room, x, y, (originX + x == playerX && originY + y == playerY), &metatile, &blocked))
            {
                continue;
            }
            if (theme->objectOnFloor != NULL)
                metatile = theme->objectOnFloor(originX + x, originY + y, metatile);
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

// The path tile next to (x, y) the player can leave the cracked field by.
static bool32 FindFieldOpening(const struct PuzzleRoom *room, s32 x, s32 y, s32 *outX, s32 *outY)
{
    u32 d;

    for (d = 0; d < 4; d++)
    {
        s32 nx = x + sPuzzleDirs[d][0], ny = y + sPuzzleDirs[d][1];
        if (IsPathTile(room, nx, ny))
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
    u32 i = GetCrackedIndex(room, x, y), count = 0, n;
    s32 originX, originY, openX, openY;

    if (IsPuzzleSolved(room) || IsCrackVisited(i))
        return RandomDungeon_EventScript_PuzzleFall;

    GetRoomOrigin(room, &originX, &originY);
    for (n = 0; n < MAX_CRACKED; n++)
        count += IsCrackVisited(n);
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
    // The floor creaks underfoot: a hint that it won't hold twice.
    PlaySE(SE_ICE_CRACK);
    DrawPuzzleRoom(theme, room, playerX, playerY, TRUE);
    return NULL;
}

// Puts a boulder room's boulders back where they started.
static void Boulders_Reset(const struct PuzzleRoom *room)
{
    s32 originX, originY;
    u32 i, j;

    GetRoomOrigin(room, &originX, &originY);
    for (i = 0; i < room->numBoulders; i++)
    {
        s32 x = originX + room->boulders[i] % ROOM_TILES, y = originY + room->boulders[i] / ROOM_TILES;
        u8 localId = room->boulderLocalIds[i], objectId;

        for (j = 0; j < sNumObjects; j++)
        {
            if (gSaveBlock1Ptr->objectEventTemplates[j].localId == localId)
            {
                gSaveBlock1Ptr->objectEventTemplates[j].x = x;
                gSaveBlock1Ptr->objectEventTemplates[j].y = y;
            }
        }
        FlagClear(Boulders_FlagOf(room, i));
        objectId = GetObjectEventIdByLocalIdAndMap(localId, gSaveBlock1Ptr->location.mapNum, gSaveBlock1Ptr->location.mapGroup);
        if (objectId != OBJECT_EVENTS_COUNT)
            MoveObjectEventToMapCoords(&gObjectEvents[objectId], x + MAP_OFFSET, y + MAP_OFFSET);
        else
            TrySpawnObjectEvent(localId, gSaveBlock1Ptr->location.mapNum, gSaveBlock1Ptr->location.mapGroup);
    }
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
        if (room != NULL && HasBoulders(room) && !IsPuzzleSolved(room))
            Boulders_Reset(room);
        ClearPuzzleProgress();
        if (room != NULL)
            DrawPuzzleRoom(theme, room, playerX, playerY, TRUE);
    }
    room = GetPuzzleRoom(chunk);
    if (room == NULL)
        return NULL;
    progress->chunk = chunk;
    GetRoomOrigin(room, &x, &y);
    x = playerX - x;
    y = playerY - y;
    switch (room->tiles[y][x])
    {
    case PUZZLE_TILE_CRACKED:
        return Cracked_OnStep(theme, room, x, y, playerX, playerY);
    case PUZZLE_TILE_VENT:
        return Vents_OnStep(room, x, y);
    case PUZZLE_TILE_SAND_UP:
    case PUZZLE_TILE_SAND_DOWN:
    case PUZZLE_TILE_SAND_LEFT:
    case PUZZLE_TILE_SAND_RIGHT:
    case PUZZLE_TILE_SINKHOLE:
        return Quicksand_OnStep(room, x, y);
    case PUZZLE_TILE_PIT:
        // A dune room's sinkholes can be walked into, and sunk in.
        if (room->type == PUZZLE_TYPE_DUNES && !Boulders_IsPitFilled(room, x, y))
        {
            s32 originX, originY;
            GetRoomOrigin(room, &originX, &originY);
            progress->returnX = originX + room->openX;
            progress->returnY = originY + room->openY;
            return RandomDungeon_EventScript_Sink;
        }
        break;
    case PUZZLE_TILE_SWITCH:
    case PUZZLE_TILE_SWITCH_2:
        if (!IsPuzzleSolved(room))
        {
            progress->gatesFlipped ^= Gates_SwitchMask(room->tiles[y][x]);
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
    // Stepping off cracked floor breaks it.
    DrawPuzzleRoom(theme, room, playerX, playerY, TRUE);
    return NULL;
}

// The prize of a side puzzle: half the time one of the dungeon's rarest finds
// (the items that never turn up on its first floor), otherwise one of the
// common-tier items in its reward table (which the reward room itself never gives).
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

static bool32 InGateGap(s32 x, s32 y)
{
    return sGateKind != GATE_NONE && x >= sGapX && x < sGapX + sGapW && y >= sGapY && y < sGapY + sGapH;
}

static bool32 IsObjectAt(s32 x, s32 y)
{
    u32 i;

    if (InGateGap(x, y))
        return TRUE;
    for (i = 0; i < sNumSpots; i++)
    {
        if (sSpotX[i] == x && sSpotY[i] == y)
            return TRUE;
    }
    return FALSE;
}

static void SetGateCollision(bool32 blocked)
{
    u32 i;

    for (i = 0; i < HM_GATE_OBJECTS; i++)
    {
        u16 *tile = GetTile(sGateX[i], sGateY[i]);
        if (blocked)
            *tile |= PACK_COLLISION(1);
        else
            *tile &= ~MAPGRID_COLLISION_MASK;
    }
}

// Objects count as walls when checking the floor holds together, and so does
// a shortcut's obstacle: the floor mustn't need it before the HM can be used.
// (A nook's obstacle counts as open, or the nook would seem cut off.)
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
    if (sGateKind == GATE_SHORTCUT)
        SetGateCollision(blocked);
}

// Tiles where nothing may be put: the way in, the way down, and in front of them.
static bool32 IsReservedTile(s32 x, s32 y)
{
    if (x == sEntranceX && (y == sEntranceY || y == sEntranceY + 1))
        return TRUE;
    if ((x == sStairsX || x == sStairsX + 1) && (y == sStairsY || y == sStairsY + 1))
        return TRUE;
    return InGateGap(x, y);
}

// --- Patches of scenery ------------------------------------------------------

#define PATCH_MAX_W 7
#define PATCH_MAX_H 5

static bool32 InPatch(const u8 mask[PATCH_MAX_H][PATCH_MAX_W], s32 x, s32 y, s32 w, s32 h)
{
    return x >= 0 && y >= 0 && x < w && y < h && mask[y][x];
}

// A rectangle with some of its corners cut away, so it looks like a pool and
// not a box. A flat-bottomed patch only loses its top corners (there are no
// pieces for a bottom bank that steps). Every tile must have patch on at least
// one side each way, as no piece has a bank on both sides.
static bool32 MakePatchShape(const struct RandomDungeonTheme *theme, u8 mask[PATCH_MAX_H][PATCH_MAX_W], s32 w, s32 h)
{
    s32 x, y, corner;

    memset(mask, TRUE, PATCH_MAX_H * PATCH_MAX_W);
    for (corner = 0; corner < 4; corner++)
    {
        s32 cutW = DungeonRandomRange(0, (w - 1) / 2), cutH = DungeonRandomRange(0, (h - 1) / 2);
        bool32 bottom = corner >= 2, right = corner & 1;

        if (bottom && theme->patchFlatBottom)
            continue;
        for (y = 0; y < cutH; y++)
            for (x = 0; x < cutW; x++)
                mask[bottom ? h - 1 - y : y][right ? w - 1 - x : x] = FALSE;
    }
    for (y = 0; y < h; y++)
    {
        for (x = 0; x < w; x++)
        {
            if (!mask[y][x])
                continue;
            if (!InPatch(mask, x - 1, y, w, h) && !InPatch(mask, x + 1, y, w, h))
                return FALSE;
            if (!theme->patchFlatBottom && !InPatch(mask, x, y - 1, w, h) && !InPatch(mask, x, y + 1, w, h))
                return FALSE;
        }
    }
    return TRUE;
}

// Counts of tiles where a patch may go (plain ground, outside puzzle rooms and
// the ways in and out), summed over every rectangle from the top-left, so any
// rectangle can be checked at once: sums[(y * (w + 1)) + x] covers [0, x) x [0, y).
static void SumPatchGround(const struct RandomDungeonTheme *theme, u16 *sums)
{
    s32 w = GetFloorWidth(), h = GetFloorHeight(), x, y;

    for (x = 0; x <= w; x++)
        sums[x] = 0;
    for (y = 1; y <= h; y++)
    {
        u16 row = 0;

        sums[y * (w + 1)] = 0;
        for (x = 1; x <= w; x++)
        {
            s32 tx = x - 1, ty = y - 1;
            u16 id = *GetTile(tx, ty) & MAPGRID_METATILE_ID_MASK;
            bool32 ground = (UNPACK_COLLISION(*GetTile(tx, ty)) == 0
                          && (id == (theme->floorTile & MAPGRID_METATILE_ID_MASK) || (theme->patchGround2 != 0 && id == theme->patchGround2)));

            row += (ground && !IsReservedTile(tx, ty) && !IsPuzzleChunk(GetChunkAt(tx, ty)));
            sums[y * (w + 1) + x] = sums[(y - 1) * (w + 1) + x] + row;
        }
    }
}

// Whether a patch with its top-left at (x, y) has plain ground under it and a
// tile of plain ground all round it (so it can't touch a wall, block the way
// or cut the floor in two).
static bool32 CanPlacePatch(const u16 *sums, s32 x, s32 y, s32 w, s32 h)
{
    s32 stride = GetFloorWidth() + 1;
    s32 left = x - 1, top = y - 1, right = x + w + 1, bottom = y + h + 1;

    if (left < 0 || top < 0 || right > GetFloorWidth() || bottom > GetFloorHeight())
        return FALSE;
    return sums[bottom * stride + right] - sums[top * stride + right] - sums[bottom * stride + left] + sums[top * stride + left]
        == (right - left) * (bottom - top);
}

static void PlacePatches(const struct RandomDungeonTheme *theme)
{
    u8 mask[PATCH_MAX_H][PATCH_MAX_W];
    u32 count, i, attempt;
    u16 *sums;

    if (theme->patchPiece == NULL)
        return;
    sums = Alloc((GetFloorWidth() + 1) * (GetFloorHeight() + 1) * sizeof(u16));
    count = DungeonRandomRange(theme->minPatches, theme->maxPatches);
    for (i = 0; i < count; i++)
    {
        u32 kind = (theme->numPatchKinds > 1) ? DungeonRandom() % theme->numPatchKinds : 0;
        s32 maxW = PATCH_MAX_W, maxH = PATCH_MAX_H;

        if (theme->patchKindMaxSize[kind] != 0)
        {
            maxW = min(maxW, theme->patchKindMaxSize[kind]);
            maxH = min(maxH, theme->patchKindMaxSize[kind]);
        }
        SumPatchGround(theme, sums);
        // Smaller each try that finds nowhere to fit (a floor may have no room).
        for (attempt = 0; attempt < 6; attempt++)
        {
            s32 w = DungeonRandomRange(theme->minPatchSize, max(theme->minPatchSize, maxW - (s32)attempt));
            s32 h = DungeonRandomRange(theme->minPatchSize, max(theme->minPatchSize, maxH - (s32)attempt));
            s32 x, y, dx, dy, numSpots = 0, pick;

            if (!MakePatchShape(theme, mask, w, h))
                continue;
            for (y = 0; y < GetFloorHeight(); y++)
                for (x = 0; x < GetFloorWidth(); x++)
                    numSpots += CanPlacePatch(sums, x, y, w, h);
            if (numSpots == 0)
                continue;
            pick = DungeonRandom() % numSpots;
            for (y = 0; y < GetFloorHeight() && pick >= 0; y++)
                for (x = 0; x < GetFloorWidth() && pick >= 0; x++)
                    if (CanPlacePatch(sums, x, y, w, h) && pick-- == 0)
                        goto found;
            continue;
        found:
            for (dy = 0; dy < h; dy++)
            {
                for (dx = 0; dx < w; dx++)
                {
                    u32 sides = 0;

                    if (!mask[dy][dx])
                        continue;
                    sides |= InPatch(mask, dx, dy - 1, w, h) ? PATCH_N : 0;
                    sides |= InPatch(mask, dx + 1, dy, w, h) ? PATCH_E : 0;
                    sides |= InPatch(mask, dx, dy + 1, w, h) ? PATCH_S : 0;
                    sides |= InPatch(mask, dx - 1, dy, w, h) ? PATCH_W : 0;
                    sides |= InPatch(mask, dx + 1, dy - 1, w, h) ? PATCH_NE : 0;
                    sides |= InPatch(mask, dx - 1, dy - 1, w, h) ? PATCH_NW : 0;
                    sides |= InPatch(mask, dx + 1, dy + 1, w, h) ? PATCH_SE : 0;
                    sides |= InPatch(mask, dx - 1, dy + 1, w, h) ? PATCH_SW : 0;
                    *GetTile(x + dx, y + dy) = theme->patchPiece(sides, x + dx, y + dy, kind);
                }
            }
            // The ground below a flat-bottomed patch carries its bottom bank.
            if (theme->patchFlatBottom)
                for (dx = 0; dx < w; dx++)
                    *GetTile(x + dx, y + h) = theme->patchBankBelow;
            break;
        }
    }
    Free(sums);
}

// Finds an open tile for an object outside the start chunk (where possible)
// that doesn't cut the floor in two. onlyChunk >= 0 looks only in that chunk;
// avoidNook keeps out of the side area behind the floor's HM obstacle.
static bool32 FindObjectSpotIn(const struct FloorPlan *plan, s32 onlyChunk, bool32 avoidNook, s16 *outX, s16 *outY)
{
    u32 numChunks = sGridWidth * sGridHeight;
    u32 attempt;

    for (attempt = 0; attempt < 24; attempt++)
    {
        u32 chunk = (onlyChunk >= 0) ? (u32)onlyChunk : DungeonRandom() % numChunks;
        s32 x, y;
        u16 *tile;
        bool32 connected;

        if ((chunk == plan->start && numChunks > 1) || IsPuzzleChunk(chunk))
            continue;
        if (avoidNook && sGateKind == GATE_NOOK && chunk == sNookChunk)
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

static bool32 FindObjectSpot(const struct FloorPlan *plan, s16 *outX, s16 *outY)
{
    return FindObjectSpotIn(plan, -1, FALSE, outX, outY);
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
        GetRoomOrigin(room, &x, &y);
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

static bool32 IsNookItemTaken(u32 i)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();
    u32 bit = VarGet(VAR_RANDOM_DUNGEON_FLOOR) * MAX_NOOK_ITEMS + i;

    return dungeon < RANDOM_DUNGEON_COUNT && bit < 16 && ((gSaveBlock3Ptr->randomDungeonNookItemsTaken[dungeon] >> bit) & 1);
}

// The side area behind a floor's HM obstacle has 1-2 item balls of its own,
// rolled as if a floor deeper (from their own seed, so the rest stays put).
static void PlaceNookItems(const struct RandomDungeon *data, const struct FloorPlan *plan)
{
    u32 floor = VarGet(VAR_RANDOM_DUNGEON_FLOOR);
    u32 savedRng = sRngState, tier, count, i;

    if (sGateKind != GATE_NOOK)
        return;
    tier = min(GetItemTier(data - sRandomDungeons, floor) + 1, (u32)ITEM_TIER_LAST_FLOOR);
    sRngState = GetDungeonSeed(data - sRandomDungeons, VarGet(VAR_RANDOM_DUNGEON_DAY), floor) ^ 0x4E4F4F4B;
    count = DungeonRandomRange(1, MAX_NOOK_ITEMS);
    for (i = 0; i < count; i++)
    {
        u32 itemIndex = PickWeighted(&data->items[0].weights[tier], data->numItems, sizeof(struct RandomDungeonItem), DungeonRandom());
        struct ObjectEventTemplate *template;
        s16 x, y;

        if (!FindObjectSpotIn(plan, sNookChunk, FALSE, &x, &y) || IsNookItemTaken(i))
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
        template->flagId = FLAG_TEMP_9 + i;
        sObjectItems[sNumObjects] = data->items[itemIndex].item;
        sObjectItemSlots[sNumObjects] = NOOK_SLOT_START + floor * MAX_NOOK_ITEMS + i;
        sObjectItemQuantities[sNumObjects] = 1;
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
    PlaceNookItems(data, plan);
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
    else if (slot < NOOK_SLOT_START)
        GetDungeonRecord(GetCurrentRandomDungeon())->puzzlePrizesTaken |= 1u << (slot - PRIZE_SLOT_START);
    else if (GetCurrentRandomDungeon() < RANDOM_DUNGEON_COUNT && slot - NOOK_SLOT_START < 16)
        gSaveBlock3Ptr->randomDungeonNookItemsTaken[GetCurrentRandomDungeon()] |= 1u << (slot - NOOK_SLOT_START);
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

// What dungeon levels scale with: the average level of the party's three
// strongest Pokémon (rounded; fewer if the party is smaller, Eggs left out), so
// one over-levelled Pokémon doesn't drag the dungeon up and low-level filler
// can't drag it down (user's call).
#define PARTY_LEVEL_TOP_COUNT 3

static s32 GetPartyLevel(void)
{
    u32 top[PARTY_LEVEL_TOP_COUNT] = {0};
    u32 i, j, count = 0, sum = 0;

    for (i = 0; i < PARTY_SIZE; i++)
    {
        u32 species = GetMonData(&gParties[B_TRAINER_PLAYER][i], MON_DATA_SPECIES_OR_EGG);
        u32 level;

        if (species == SPECIES_NONE || species == SPECIES_EGG)
            continue;
        // Keep the highest levels, highest first.
        level = GetMonData(&gParties[B_TRAINER_PLAYER][i], MON_DATA_LEVEL);
        for (j = 0; j < PARTY_LEVEL_TOP_COUNT; j++)
        {
            if (level > top[j])
            {
                u32 swap = top[j];
                top[j] = level;
                level = swap;
            }
        }
    }
    for (j = 0; j < PARTY_LEVEL_TOP_COUNT; j++)
    {
        if (top[j] != 0)
        {
            sum += top[j];
            count++;
        }
    }
    if (count == 0)
        return 1;
    return (sum + count / 2) / count;
}

static u32 ClampDungeonLevel(const struct RandomDungeon *data, s32 level)
{
    return min(max(level, (s32)data->minLevel), (s32)data->maxLevel);
}

// The level of a wild Pokémon here: 2-4 below the party's level on the first
// floor (user's call), one higher per floor, within the dungeon's range.
static u32 GetWildLevel(const struct RandomDungeon *data)
{
    return ClampDungeonLevel(data, GetPartyLevel() - 4 + VarGet(VAR_RANDOM_DUNGEON_FLOOR) + Random() % 3);
}

// ---------------------------------------------------------------------------
// Trainers
// ---------------------------------------------------------------------------

static bool32 IsTrainerSlotBeaten(u32 slot)
{
    u32 beaten = GetDungeonRecord(GetCurrentRandomDungeon())->trainersBeaten;
    return (beaten >> slot) & 1;
}

// How many trainers stand on a floor. Rolled apart from the floor's layout, so
// the trainers on the floors before it can be counted without building them.
static u32 GetFloorTrainerCount(const struct RandomDungeon *data, u32 floor)
{
    u32 savedState = sRngState, count;

    sRngState = HashU32(GetDungeonSeed(data - sRandomDungeons, VarGet(VAR_RANDOM_DUNGEON_DAY), floor) ^ 0x7EA1C0DE);
    count = DungeonRandomRange(data->minTrainersPerFloor, data->maxTrainersPerFloor);
    sRngState = savedState;
    return min(count, min((u32)RANDOM_DUNGEON_MAX_TRAINERS_PER_FLOOR, (u32)data->numTrainers));
}

// The dungeon's trainers shuffled for the day.
static void GetDayTrainerOrder(const struct RandomDungeon *data, u8 *order)
{
    u32 savedState = sRngState, i;

    sRngState = HashU32(GetDungeonSeed(data - sRandomDungeons, VarGet(VAR_RANDOM_DUNGEON_DAY), 0xFFFE));
    for (i = 0; i < data->numTrainers; i++)
        order[i] = i;
    for (i = data->numTrainers - 1; i > 0; i--)
    {
        u32 j = DungeonRandom() % (i + 1), t = order[i];

        order[i] = order[j];
        order[j] = t;
    }
    sRngState = savedState;
}

static void PlaceTrainers(const struct RandomDungeon *data, const struct FloorPlan *plan)
{
    static const u8 sFacingTypes[] = {MOVEMENT_TYPE_LOOK_AROUND, MOVEMENT_TYPE_FACE_DOWN_AND_UP, MOVEMENT_TYPE_FACE_LEFT_AND_RIGHT};
    u32 floor = VarGet(VAR_RANDOM_DUNGEON_FLOOR);
    u32 count, i, j, start;
    u8 order[MAX_DUNGEON_TRAINERS];

    sNumItemObjects = sNumObjects;
    if (data->numTrainers == 0)
        return;
    // The day's run goes through the whole pool before anyone comes back: the
    // pool is shuffled once for the day and handed out floor by floor.
    GetDayTrainerOrder(data, order);
    for (start = 0, j = 0; j < floor; j++)
        start += GetFloorTrainerCount(data, j);
    count = GetFloorTrainerCount(data, floor);
    for (i = 0; i < count; i++)
    {
        struct ObjectEventTemplate *template;
        u32 index = order[(start + i) % data->numTrainers];
        s16 x, y;

        // Not behind the HM obstacle, so every trainer can be met without it.
        if (!FindObjectSpotIn(plan, -1, TRUE, &x, &y))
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
    if (index < 0 || index >= sFirstBoulderObject - sNumItemObjects)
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
// them and when they spot the player), with their strongest Pokémon 2 below the
// party's level plus one per floor below the first, and the rest keeping their gap below it.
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
    target = ClampDungeonLevel(&sRandomDungeons[dungeon], GetPartyLevel() - 2 + VarGet(VAR_RANDOM_DUNGEON_FLOOR));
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

// Over this many levels after an evolved form in a wild table starts
// appearing, its pre-evolution's weight passes to it bit by bit, up to this
// share of it: the unevolved Pokémon gets rarer but never goes away (user's
// call, every dungeon).
#define WILD_EVO_FADE_LEVELS  10
#define WILD_EVO_FADE_PERCENT 75

// Whether the species evolves into the target at a level (time of day and the
// Diglett/Magnemite merge count). Only those fade out: evolving by item, trade
// or friendship isn't a given, so Onix stays alongside Steelix (user's call).
static bool32 EvolvesByLevel(u32 species, u32 target)
{
    const struct Evolution *evolutions = GetSpeciesEvolutions(species);
    u32 i;

    for (i = 0; evolutions != NULL && evolutions[i].method != EVOLUTIONS_END; i++)
    {
        // Friendship evolutions are EVO_LEVEL with no level (Pichu).
        if (evolutions[i].targetSpecies == target)
            return evolutions[i].method == EVO_LEVEL && evolutions[i].param > 0;
    }
    return FALSE;
}

// Once a level-up evolution in the table can appear, its pre-evolution hands
// its weight over to it a share per level, so the family's share stays the
// same while the unevolved Pokémon gets rarer (split evenly when it has more
// than one, like Wurmple). Pre-evolutions come before their evolutions in the
// tables, so a three-stage line passes weight down the chain.
static void FadeUnevolvedWeights(const struct EvoLookup *lookup, const struct RandomDungeonWildMon *table,
                                 u32 count, u32 level, u16 *weights)
{
    u32 i, j;

    if (lookup->preEvolution == NULL)
        return;
    for (i = 0; i < count; i++)
    {
        u32 evos[4], numEvos = 0, weight = weights[i];

        if (weight == 0)
            continue;
        for (j = i + 1; j < count && numEvos < ARRAY_COUNT(evos); j++)
        {
            // An evolution that can't appear yet (too low or too deep) gets nothing.
            if (weights[j] != 0 && lookup->preEvolution[table[j].species] == table[i].species
             && EvolvesByLevel(table[i].species, table[j].species))
                evos[numEvos++] = j;
        }
        for (j = 0; j < numEvos; j++)
        {
            u32 evoLevel = GetSpeciesMinLevel(lookup, table[evos[j]].species);
            u32 moved = weight * WILD_EVO_FADE_PERCENT * min(level - evoLevel, WILD_EVO_FADE_LEVELS)
                      / (WILD_EVO_FADE_LEVELS * 100) / numEvos;

            weights[i] -= moved;
            weights[evos[j]] += moved;
        }
    }
}

// Picks from one of the dungeon's tables, by weight, leaving out what's too
// deep (minFloor; a fishing table passes the rod instead) or below the level
// it evolves at.
static bool32 ChooseFromWildTable(const struct RandomDungeon *data, const struct RandomDungeonWildMon *table, u32 count,
                                  u32 limit, u16 *species, u8 *level)
{
    struct EvoLookup lookup;
    u32 i, total = 0, roll;
    u16 weights[64];

    if (count == 0)
        return FALSE;
    count = min(count, ARRAY_COUNT(weights));
    *level = GetWildLevel(data);

    BuildEvoLookup(&lookup);
    for (i = 0; i < count; i++)
    {
        if (table[i].minFloor <= limit && GetSpeciesMinLevel(&lookup, table[i].species) <= *level)
            weights[i] = table[i].weight;
        else
            weights[i] = 0;
    }
    FadeUnevolvedWeights(&lookup, table, count, *level, weights);
    FreeEvoLookup(&lookup);
    for (i = 0; i < count; i++)
        total += weights[i];
    if (total == 0)
        return FALSE;

    roll = Random() % total;
    for (i = 0; i < count; i++)
    {
        if (roll < weights[i])
            break;
        roll -= weights[i];
    }
    *species = table[i].species;
    return TRUE;
}

bool32 RandomDungeon_ChooseWildMon(u16 *species, u8 *level)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();

    if (dungeon == RANDOM_DUNGEON_NONE)
        return FALSE;
    return ChooseFromWildTable(&sRandomDungeons[dungeon], sRandomDungeons[dungeon].wildMons, sRandomDungeons[dungeon].numWildMons,
                               VarGet(VAR_RANDOM_DUNGEON_FLOOR), species, level);
}

bool32 RandomDungeon_ChooseWaterMon(u16 *species, u8 *level)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();

    if (dungeon == RANDOM_DUNGEON_NONE)
        return FALSE;
    return ChooseFromWildTable(&sRandomDungeons[dungeon], sRandomDungeons[dungeon].waterMons, sRandomDungeons[dungeon].numWaterMons,
                               VarGet(VAR_RANDOM_DUNGEON_FLOOR), species, level);
}

bool32 RandomDungeon_HasFishingMons(void)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();

    return dungeon != RANDOM_DUNGEON_NONE && sRandomDungeons[dungeon].numFishingMons != 0;
}

// rod: OLD_ROD, GOOD_ROD or SUPER_ROD.
bool32 RandomDungeon_ChooseFishingMon(u32 rod, u16 *species, u8 *level)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();

    if (dungeon == RANDOM_DUNGEON_NONE)
        return FALSE;
    return ChooseFromWildTable(&sRandomDungeons[dungeon], sRandomDungeons[dungeon].fishingMons, sRandomDungeons[dungeon].numFishingMons,
                               rod, species, level);
}

// In front of the way in, or of the way down when coming back up.
// Open ground outside the puzzle rooms with nothing on it. (Hidden items don't
// block the way, so unlike FindObjectSpot there's no need to check that.)
static bool32 FindHiddenItemSpot(const struct FloorPlan *plan, s16 *outX, s16 *outY)
{
    u32 numChunks = sGridWidth * sGridHeight;
    u32 attempt, i;

    for (attempt = 0; attempt < 32; attempt++)
    {
        u32 chunk = DungeonRandom() % numChunks;
        s32 x, y;
        bool32 taken = FALSE;

        if ((chunk == plan->start && numChunks > 1) || IsPuzzleChunk(chunk))
            continue;
        x = (chunk % sGridWidth) * RANDOM_DUNGEON_CHUNK_SIZE + DungeonRandom() % RANDOM_DUNGEON_CHUNK_SIZE;
        y = (chunk / sGridWidth) * RANDOM_DUNGEON_CHUNK_SIZE + DungeonRandom() % RANDOM_DUNGEON_CHUNK_SIZE;
        for (i = 0; i < sNumHiddenItems; i++)
            taken |= (sHiddenX[i] == x && sHiddenY[i] == y);
        if (taken || !IsOpenTile(x, y) || IsReservedTile(x, y) || IsObjectAt(x, y))
            continue;
        *outX = x;
        *outY = y;
        return TRUE;
    }
    return FALSE;
}

// Hidden items: 1-2 per floor on open ground, rolled as if a floor deeper.
static void PlaceHiddenItems(const struct RandomDungeon *data, const struct FloorPlan *plan)
{
    u32 floor = VarGet(VAR_RANDOM_DUNGEON_FLOOR);
    u32 savedRng = sRngState, tier, count, i;
    u16 taken = GetDungeonRecord(data - sRandomDungeons)->hiddenItemsTaken;

    tier = GetItemTier(data - sRandomDungeons, floor);
    sRngState = savedRng;
    tier = min(tier + 1, (u32)ITEM_TIER_LAST_FLOOR);
    count = DungeonRandomRange(1, MAX_HIDDEN_ITEMS);
    sNumHiddenItems = 0;
    for (i = 0; i < count; i++)
    {
        u32 itemIndex = PickWeighted(&data->items[0].weights[tier], data->numItems, sizeof(struct RandomDungeonItem), DungeonRandom());
        s16 x, y;

        // Its flag says whether it's been found (only for this visit; the day record keeps it).
        if ((taken >> (floor * MAX_HIDDEN_ITEMS + i)) & 1)
            FlagSet(FLAG_TEMP_1E + i);
        else
            FlagClear(FLAG_TEMP_1E + i);
        if (!FindHiddenItemSpot(plan, &x, &y))
            continue;
        sHiddenX[sNumHiddenItems] = x;
        sHiddenY[sNumHiddenItems] = y;
        sHiddenItems[sNumHiddenItems] = data->items[itemIndex].item;
        sNumHiddenItems++;
    }
    // (Indexed by place in the list; a missing spot shifts nothing that's saved.)
    for (i = sNumHiddenItems; i < MAX_HIDDEN_ITEMS; i++)
        sHiddenItems[i] = ITEM_NONE;
}

// The Strength boulders of the floor's boulder rooms, where they are now.
static void PlaceBoulders(void)
{
    u32 r, i, pit;

    sFirstBoulderObject = sNumObjects;
    for (r = 0; r < sNumPuzzleRooms; r++)
    {
        struct PuzzleRoom *room = &sPuzzleRooms[r];
        s32 originX, originY;

        if (!HasBoulders(room))
            continue;
        GetRoomOrigin(room, &originX, &originY);
        for (i = 0; i < room->numBoulders && sNumObjects < OBJECT_EVENT_TEMPLATES_COUNT; i++)
        {
            struct ObjectEventTemplate *template = &gSaveBlock1Ptr->objectEventTemplates[sNumObjects];
            u32 pos = Boulders_Position(room, i, &pit);

            room->boulderLocalIds[i] = sNumObjects + 1;
            template->localId = sNumObjects + 1;
            template->graphicsId = (room->type == PUZZLE_TYPE_DUNES) ? OBJ_EVENT_GFX_SAND_DUNE : OBJ_EVENT_GFX_PUSHABLE_BOULDER;
            template->kind = OBJ_KIND_NORMAL;
            template->x = originX + (pos == BOULDER_NONE ? room->boulders[i] : pos) % ROOM_TILES;
            template->y = originY + (pos == BOULDER_NONE ? room->boulders[i] : pos) / ROOM_TILES;
            template->elevation = 3;
            template->movementType = MOVEMENT_TYPE_LOOK_AROUND;
            template->trainerType = TRAINER_TYPE_NONE;
            template->script = (room->type == PUZZLE_TYPE_DUNES) ? RandomDungeon_EventScript_SandDune : EventScript_StrengthBoulder;
            template->flagId = Boulders_FlagOf(room, i);
            // Gone once it's in a pit, or once the puzzle is solved.
            if (pos == BOULDER_NONE || IsPuzzleSolved(room))
                FlagSet(template->flagId);
            else
                FlagClear(template->flagId);
            sNumObjects++;
        }
    }
}

// The Cut trees or Rock Smash rocks; cut or smashed they stay gone for the visit.
static void PlaceGateObjects(const struct RandomDungeonTheme *theme)
{
    u32 i;

    if (sGateKind == GATE_NONE)
        return;
    for (i = 0; i < HM_GATE_OBJECTS && sNumObjects < OBJECT_EVENT_TEMPLATES_COUNT; i++)
    {
        struct ObjectEventTemplate *template = &gSaveBlock1Ptr->objectEventTemplates[sNumObjects];

        template->localId = sNumObjects + 1;
        if (theme->hmGate == HM_GATE_CUT)
            template->graphicsId = OBJ_EVENT_GFX_CUTTABLE_TREE;
        else if (theme->hmGate == HM_GATE_CRATES)
            template->graphicsId = OBJ_EVENT_GFX_HEAVY_CRATE;
        else
            template->graphicsId = OBJ_EVENT_GFX_BREAKABLE_ROCK;
        template->kind = OBJ_KIND_NORMAL;
        template->x = sGateX[i];
        template->y = sGateY[i];
        template->elevation = 3;
        template->movementType = MOVEMENT_TYPE_LOOK_AROUND;
        template->trainerType = TRAINER_TYPE_NONE;
        if (theme->hmGate == HM_GATE_CUT)
            template->script = EventScript_CutTree;
        else if (theme->hmGate == HM_GATE_CRATES)
            template->script = RandomDungeon_EventScript_HeavyCrate;
        else
            template->script = EventScript_RockSmash;
        template->flagId = FLAG_TEMP_7 + i;
        sNumObjects++;
    }
}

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

// ---------------------------------------------------------------------------
// Pinwheels: chunks stitched together (and flipped) can line their walls up
// into a swastika-like shape, a centre with four arms that each bend the same
// way round. The user saw some, so they're found and broken up.
// ---------------------------------------------------------------------------

#define PINWHEEL_MIN_SIZE 3
#define PINWHEEL_MAX_SIZE 10
#define PINWHEEL_GRID     (RANDOM_DUNGEON_MAX_GRID * RANDOM_DUNGEON_CHUNK_CELLS)

static EWRAM_DATA u16 sPinwheelsBroken = 0; // For the tests.
static EWRAM_DATA u8 sPinwheelWalls[PINWHEEL_GRID][PINWHEEL_GRID] = {0};

// A square of cells reads as a pinwheel (a swastika-like shape) if it looks the
// same turned a quarter turn but not in a mirror, whichever way the mirror is
// held. The square is size cells across, with its top-left at (x, y).
static bool32 IsPinwheelSquare(s32 x, s32 y, s32 size)
{
    s32 i, j;
    bool32 mirrors[4] = {TRUE, TRUE, TRUE, TRUE};
    u32 walls = 0;

#define W(i, j) sPinwheelWalls[y + (j)][x + (i)]
    for (j = 0; j < size; j++)
    {
        for (i = 0; i < size; i++)
        {
            if (W(i, j) != W(size - 1 - j, i))
                return FALSE;
            walls += W(i, j);
            if (W(i, j) != W(size - 1 - i, j))
                mirrors[0] = FALSE;
            if (W(i, j) != W(i, size - 1 - j))
                mirrors[1] = FALSE;
            if (W(i, j) != W(j, i))
                mirrors[2] = FALSE;
            if (W(i, j) != W(size - 1 - j, size - 1 - i))
                mirrors[3] = FALSE;
        }
    }
#undef W
    // All wall or all ground mirrors trivially; this is about shapes.
    return walls != 0 && walls != (u32)(size * size)
        && !mirrors[0] && !mirrors[1] && !mirrors[2] && !mirrors[3];
}

static void OpenCell(const struct RandomDungeonTheme *theme, s32 cellX, s32 cellY)
{
    SetWallCell(cellX, cellY, theme->floorTile);
    sPinwheelWalls[cellY][cellX] = FALSE;
}

// Pinwheels in the floor's walls. Broken up by opening the wall cell farthest
// from the middle (the tip of an arm): opening ground never cuts anything off,
// and the floor's outer wall stays shut.
static u32 FindPinwheels(const struct RandomDungeonTheme *theme, bool32 breakThem)
{
    s32 cellsW = GetFloorWidth() / RANDOM_DUNGEON_CELL_SIZE;
    s32 cellsH = GetFloorHeight() / RANDOM_DUNGEON_CELL_SIZE;
    s32 x, y, size;
    u32 count = 0;

    for (y = 0; y < cellsH; y++)
        for (x = 0; x < cellsW; x++)
            sPinwheelWalls[y][x] = IsWallCell(theme, x, y);
    for (size = PINWHEEL_MIN_SIZE; size <= PINWHEEL_MAX_SIZE; size++)
    {
        for (y = 0; y + size <= cellsH; y++)
        {
            for (x = 0; x + size <= cellsW; x++)
            {
                s32 i, j, bestI = -1, bestJ = -1, bestDist = -1;

                if (!IsPinwheelSquare(x, y, size))
                    continue;
                count++;
                if (!breakThem)
                    continue;
                for (j = 0; j < size; j++)
                {
                    for (i = 0; i < size; i++)
                    {
                        // Doubled distance from the middle, so odd sizes stay whole.
                        s32 dist = max(abs(2 * i - (size - 1)), abs(2 * j - (size - 1)));

                        if (!sPinwheelWalls[y + j][x + i] || dist <= bestDist
                         || x + i <= 0 || y + j <= 0 || x + i >= cellsW - 1 || y + j >= cellsH - 1)
                            continue;
                        bestDist = dist;
                        bestI = i;
                        bestJ = j;
                    }
                }
                if (bestI >= 0)
                {
                    OpenCell(theme, x + bestI, y + bestJ);
                    sPinwheelsBroken++;
                }
            }
        }
    }
    return count;
}

// Opens one of the middle cells of every step (one not on the floor's edge),
// leaving two separate walls.
static void BreakWallSteps(const struct RandomDungeonTheme *theme)
{
    s32 cellsW = GetFloorWidth() / RANDOM_DUNGEON_CELL_SIZE;
    s32 cellsH = GetFloorHeight() / RANDOM_DUNGEON_CELL_SIZE;
    s32 x, y, i, mid[2][2];
    u32 tries;
    bool32 found = TRUE;

    if (!theme->noWallSteps)
        return;
    sStepTheme = theme;
    for (tries = 0; tries < 8 && found; tries++)
    {
        found = FALSE;
        for (y = -1; y < cellsH; y++)
        {
            for (x = -1; x < cellsW; x++)
            {
                if (!FindWallStep(IsFloorWallCell, x, y, mid))
                    continue;
                found = TRUE;
                for (i = 0; i < 2; i++)
                {
                    if (mid[i][0] > 0 && mid[i][1] > 0 && mid[i][0] < cellsW - 1 && mid[i][1] < cellsH - 1)
                    {
                        OpenCell(theme, mid[i][0], mid[i][1]);
                        break;
                    }
                }
            }
        }
    }
}

u32 RandomDungeon_CountWallSteps(void)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();
    s32 cellsW = GetFloorWidth() / RANDOM_DUNGEON_CELL_SIZE;
    s32 cellsH = GetFloorHeight() / RANDOM_DUNGEON_CELL_SIZE;
    s32 x, y, mid[2][2];
    u32 count = 0;

    if (dungeon == RANDOM_DUNGEON_NONE)
        return 0;
    sStepTheme = sRandomDungeons[dungeon].theme;
    for (y = -1; y < cellsH; y++)
        for (x = -1; x < cellsW; x++)
            count += FindWallStep(IsFloorWallCell, x, y, mid);
    return count;
}

// Called before anything is placed on the floor, while it's only walls and ground.
static void BreakPinwheels(const struct RandomDungeonTheme *theme)
{
    u32 tries;

    for (tries = 0; tries < 8 && FindPinwheels(theme, TRUE) != 0; tries++)
        ;
}

u32 RandomDungeon_CountPinwheels(void)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();

    if (dungeon == RANDOM_DUNGEON_NONE)
        return 0;
    return FindPinwheels(sRandomDungeons[dungeon].theme, FALSE);
}

u32 RandomDungeon_GetPinwheelsBroken(void)
{
    return sPinwheelsBroken;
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
    BreakPinwheels(theme);
    BreakWallSteps(theme);
    theme->autotile(theme);
    PlaceEntrance(theme, &plan);
    FindExitChunk(theme, &plan);
    SetUpPuzzleRooms(theme, &plan, wallTile);
    if (IsPuzzleChunk(plan.exit))
        PlacePuzzleStairs(theme, GetPuzzleRoom(plan.exit));
    else
        PlaceStairs(theme, plan.exit);
    PlacePatches(theme);
    PlaceItems(data, &plan);
    PlaceTrainers(data, &plan);
    PlaceHiddenItems(data, &plan);
    if (!fromSave)
    {
        // A new arrival starts every puzzle afresh.
        ClearPuzzleProgress();
        PlacePlayer();
    }
    PlaceBoulders();
    PlaceGateObjects(theme);
    DrawPuzzleRooms(theme, FALSE);
    RunOnLoadMapScript();
}

const u8 *RandomDungeon_GetInteractionScript(struct MapPosition *position)
{
    s32 x = position->x - MAP_OFFSET, y = position->y - MAP_OFFSET;
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();

    if (dungeon == RANDOM_DUNGEON_NONE || sRandomDungeons[dungeon].theme->stairsOnFloor)
        return NULL;
    if (y == sStairsY && x >= sStairsX && x < sStairsX + (sRandomDungeons[dungeon].theme->stairsWidth ?: 2))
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

// Whether the current floor is dark, needing Flash like a cave whose map
// header says so (the floor map is shared by every floor, so the header can't).
bool32 RandomDungeon_IsDarkFloor(void)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();

    if (dungeon == RANDOM_DUNGEON_NONE || sRandomDungeons[dungeon].darkFromFloor == 0)
        return FALSE;
    return VarGet(VAR_RANDOM_DUNGEON_FLOOR) + 1 >= sRandomDungeons[dungeon].darkFromFloor;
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
                RandomDungeon_StartNewDay(i, RtcGetLocalDayCount());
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

// An item prize is never from the common tier (the user dropped it: those
// items are only side-puzzle prizes now); its share goes to the others.
static u32 RollRewardTier(enum RandomDungeonId dungeon, bool32 forItem)
{
    const struct RandomDungeon *data = &sRandomDungeons[dungeon];
    u32 rngState = sRngState;
    u32 extraFloors = RandomDungeon_GetFloorCount(dungeon, VarGet(VAR_RANDOM_DUNGEON_DAY)) - data->minFloors;
    u8 weights[REWARD_TIER_COUNT];
    u32 i;

    sRngState = rngState; // GetFloorCount reseeds.
    for (i = 0; i < REWARD_TIER_COUNT; i++)
        weights[i] = max(0, (s32)sRewardTierWeights[i] + sRewardTierPerFloor[i] * (s32)extraFloors);
    if (forItem)
        weights[REWARD_TIER_COMMON] = 0;
    return PickWeighted(weights, REWARD_TIER_COUNT, 1, DungeonRandom());
}

// The reward Pokémon's level: a little above the trainers', within the dungeon's range.
static u32 GetRewardMonLevel(const struct RandomDungeon *data, enum RandomDungeonId dungeon)
{
    u32 rngState = sRngState;
    u32 floors = RandomDungeon_GetFloorCount(dungeon, VarGet(VAR_RANDOM_DUNGEON_DAY));
    s32 level = GetPartyLevel() + (s32)floors - 1;

    sRngState = rngState;
    // It can be a little stronger than anything else in the dungeon.
    return min(max(level, (s32)data->minLevel), (s32)data->maxLevel + RANDOM_DUNGEON_REWARD_LEVEL_BONUS);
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
    // The player's very first clear of a dungeon always has a Pokémon (all
    // that day, like any prize; from the next day prizes are rolled).
    if (!GetDungeonRecord(dungeon)->firstRunDone && sRandomDungeons[dungeon].numRewardMons > 0)
    {
        GetDungeonRecord(dungeon)->firstRunToday = TRUE;
        isMon = TRUE;
    }
    *tier = RollRewardTier(dungeon, !isMon);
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
    struct Pokemon *mon = &gParties[B_TRAINER_OPPONENT_A][0];
    u32 stat, perfect = MAX_PER_STAT_IVS;

    CreateScriptedWildMon(VarGet(VAR_TEMP_2), VarGet(VAR_TEMP_3), ITEM_NONE);
    if (VarGet(VAR_TEMP_4))
    {
        bool32 shiny = TRUE;
        SetMonData(mon, MON_DATA_IS_SHINY, &shiny);
    }
    // At least one perfect IV (user's rule), a random stat if none rolled one.
    for (stat = 0; stat < NUM_STATS; stat++)
        if (GetMonData(mon, MON_DATA_HP_IV + stat) == MAX_PER_STAT_IVS)
            break;
    if (stat == NUM_STATS)
    {
        SetMonData(mon, MON_DATA_HP_IV + Random() % NUM_STATS, &perfect);
        CalculateMonStats(mon);
    }
}

void RandomDungeon_MarkRewardClaimed(void)
{
    enum RandomDungeonId dungeon = GetRewardRoomDungeon();

    if (dungeon != RANDOM_DUNGEON_NONE)
    {
        GetDungeonRecord(dungeon)->rewardClaimed = TRUE;
    }
}

// The way the player came into the reward room: back up to the last floor,
// arriving at its way down (the floor number is still the last floor's).
void RandomDungeon_ReturnFromRewardRoom(void)
{
    enum RandomDungeonId dungeon = GetRewardRoomDungeon();
    const struct RandomDungeon *data;

    if (dungeon == RANDOM_DUNGEON_NONE)
        return;
    data = &sRandomDungeons[dungeon];
    sArriveAtExit = TRUE;
    SetWarpDestination(data->mapGroup, data->mapNum, WARP_ID_NONE, 0, 0);
    DoWarp();
    ResetInitialPlayerAvatarState();
}

// The reward room's own way out, back to where the dungeon was entered.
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
        s32 originX, originY, rx, ry, bestDist = 0x7FFF;

        x = playerX - MAP_OFFSET;
        y = playerY - MAP_OFFSET;
        if (room != NULL && room->type == PUZZLE_TYPE_CRUST)
        {
            // Melted crust: back to the way in.
            GetRoomOrigin(room, &originX, &originY);
            x = originX + room->openX;
            y = originY + room->openY;
        }
        else if (room != NULL)
        {
            GetRoomOrigin(room, &originX, &originY);
            for (ry = 0; ry < ROOM_TILES; ry++)
            {
                for (rx = 0; rx < ROOM_TILES; rx++)
                {
                    s32 openX, openY, dist;
                    if (room->tiles[ry][rx] != PUZZLE_TILE_CRACKED || !FindFieldOpening(room, rx, ry, &openX, &openY))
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

// The puzzle room's top-left tile, and whether it's the full puzzle.
void RandomDungeon_GetPuzzleOrigin(u32 i, s16 *x, s16 *y, bool32 *full)
{
    s32 originX, originY;

    GetRoomOrigin(&sPuzzleRooms[i], &originX, &originY);
    *x = originX;
    *y = originY;
    *full = (sPuzzleRooms[i].index == 0);
}

// Whether a tile is part of a puzzle (the patch, or the cave's nook).
bool32 RandomDungeon_IsPuzzleTile(s16 x, s16 y)
{
    const struct PuzzleRoom *room = GetPuzzleRoom(GetChunkAt(x, y));
    s32 originX, originY;
    u32 cell;

    if (room == NULL)
        return FALSE;
    GetRoomOrigin(room, &originX, &originY);
    cell = CellOfTile(room, x - originX, y - originY);
    return cell == CELL_POCKET || cell == CELL_VAULT;
}

bool32 RandomDungeon_IsPuzzleChunkAt(s16 x, s16 y)
{
    return IsPuzzleChunk(GetChunkAt(x, y));
}

// Whether every vent puzzle on the floor can be solved and never shuts the player in.
static struct PuzzleRoom *GetBoulderRoom(const struct ObjectEvent *boulder, u32 *index)
{
    struct PuzzleRoom *room;
    u32 i;

    if (GetCurrentRandomDungeon() == RANDOM_DUNGEON_NONE)
        return NULL;
    room = GetPuzzleRoom(GetChunkAt(boulder->currentCoords.x - MAP_OFFSET, boulder->currentCoords.y - MAP_OFFSET));
    if (room == NULL || !HasBoulders(room))
        return NULL;
    for (i = 0; i < room->numBoulders; i++)
    {
        if (room->boulderLocalIds[i] == boulder->localId)
        {
            *index = i;
            return room;
        }
    }
    return NULL;
}

// Flood fill over open ground (heavy crates count as wall) from (x, y),
// marking seen (floor coordinates).
static void FloodOpenGround(s32 x, s32 y, u8 *seen, u16 *queue)
{
    s32 w = GetFloorWidth();
    u32 head = 0, tail = 0, i;

    if (!IsOpenTile(x, y))
        return;
    seen[y * w + x] = TRUE;
    queue[tail++] = y * w + x;
    while (head < tail)
    {
        u32 pos = queue[head++];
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
}

// (From the object templates, which follow the crates as they're pushed, so
// crates off screen count too.)
static void SetHeavyCrateCollision(bool32 blocked)
{
    u32 i;

    for (i = 0; i < sNumObjects; i++)
    {
        const struct ObjectEventTemplate *template = &gSaveBlock1Ptr->objectEventTemplates[i];
        u16 *tile;

        if (template->graphicsId != OBJ_EVENT_GFX_HEAVY_CRATE)
            continue;
        tile = GetTile(template->x, template->y);
        if (blocked)
            *tile |= PACK_COLLISION(1);
        else
            *tile &= ~MAPGRID_COLLISION_MASK;
    }
}

// A heavy crate pushed with Strength (floor coordinates). It never goes into a
// puzzle room or onto the ways in and out or a hidden item, and never shuts
// off anywhere the player could get to before.
static bool32 CanPushHeavyCrate(s32 fromX, s32 fromY, s32 toX, s32 toY, s32 playerX, s32 playerY)
{
    s32 w = GetFloorWidth(), h = GetFloorHeight(), i;
    u8 *before, *after;
    u16 *queue;
    bool32 ok = TRUE;

    if (toX < 0 || toY < 0 || toX >= w || toY >= h || !IsOpenTile(toX, toY) || IsPuzzleChunk(GetChunkAt(toX, toY))
     || (toX == sStairsX && toY == sStairsY) || (toX == sEntranceX && toY == sEntranceY))
        return FALSE;
    for (i = 0; i < sNumHiddenItems; i++)
        if (toX == sHiddenX[i] && toY == sHiddenY[i])
            return FALSE;
    before = AllocZeroed(w * h);
    after = AllocZeroed(w * h);
    queue = Alloc(w * h * sizeof(u16));
    SetHeavyCrateCollision(TRUE);
    FloodOpenGround(playerX, playerY, before, queue);
    *GetTile(fromX, fromY) &= ~MAPGRID_COLLISION_MASK;
    *GetTile(toX, toY) |= PACK_COLLISION(1);
    FloodOpenGround(fromX, fromY, after, queue); // The player steps in behind it.
    *GetTile(toX, toY) &= ~MAPGRID_COLLISION_MASK;
    SetHeavyCrateCollision(FALSE);
    for (i = 0; i < w * h && ok; i++)
        if (before[i] && !after[i] && i != toY * w + toX)
            ok = FALSE;
    Free(before);
    Free(after);
    Free(queue);
    return ok;
}

// From TryPushBoulder: whether a boulder in a puzzle room can be pushed to
// (toX, toY) (map coordinates). Boulders go into pits and stay in their room,
// and a push that would shut the player in doesn't budge.
enum BoulderPush RandomDungeon_CheckBoulderPush(const struct ObjectEvent *boulder, s16 toX, s16 toY)
{
    struct BoulderState state, next;
    struct PuzzleRoom *room;
    s16 playerX, playerY;
    s32 originX, originY, x, y, tx, ty;
    u32 i, d;

    if (boulder->graphicsId == OBJ_EVENT_GFX_HEAVY_CRATE && GetCurrentRandomDungeon() != RANDOM_DUNGEON_NONE)
    {
        PlayerGetDestCoords(&playerX, &playerY);
        if (GetObjectEventIdByXY(toX, toY) != OBJECT_EVENTS_COUNT
         || !CanPushHeavyCrate(boulder->currentCoords.x - MAP_OFFSET, boulder->currentCoords.y - MAP_OFFSET,
                               toX - MAP_OFFSET, toY - MAP_OFFSET, playerX - MAP_OFFSET, playerY - MAP_OFFSET))
            return BOULDER_PUSH_DENY;
        return BOULDER_PUSH_DEFAULT;
    }
    room = GetBoulderRoom(boulder, &i);
    if (room == NULL)
        return BOULDER_PUSH_DEFAULT;
    GetRoomOrigin(room, &originX, &originY);
    x = boulder->currentCoords.x - MAP_OFFSET - originX;
    y = boulder->currentCoords.y - MAP_OFFSET - originY;
    tx = toX - MAP_OFFSET - originX;
    ty = toY - MAP_OFFSET - originY;
    for (d = 0; d < 4; d++)
        if (x + sPuzzleDirs[d][0] == tx && y + sPuzzleDirs[d][1] == ty)
            break;
    if (d == 4 || GetObjectEventIdByXY(toX, toY) != OBJECT_EVENTS_COUNT)
        return BOULDER_PUSH_DENY;
    PlayerGetDestCoords(&playerX, &playerY);
    Boulders_CurrentState(room, &state);
    // (The solver's state, with the boulders in object order.)
    state.boulders[i] = y * ROOM_TILES + x;
    memset(sCrustSeen, 0, sizeof(sCrustSeen));
    if (InRoom(playerX - MAP_OFFSET - originX, playerY - MAP_OFFSET - originY))
        sCrustSeen[(playerY - MAP_OFFSET - originY) * ROOM_TILES + playerX - MAP_OFFSET - originX] = TRUE;
    return Boulders_Push(room, &state, sCrustSeen, i, d, &next) ? BOULDER_PUSH_ALLOW : BOULDER_PUSH_DENY;
}

// From TryPushBoulder, the player walking into a sand dune: how many tiles it
// slides (0: it doesn't budge, as it can't move or would shut the player in).
u32 RandomDungeon_GetDuneSlide(const struct ObjectEvent *dune, u32 direction)
{
    static const u8 sSideOfDirection[] = {[DIR_SOUTH] = SIDE_DOWN, [DIR_NORTH] = SIDE_UP, [DIR_WEST] = SIDE_LEFT, [DIR_EAST] = SIDE_RIGHT};
    struct BoulderState state, next;
    struct PuzzleRoom *room;
    s16 playerX, playerY;
    s32 originX, originY, x, y, px, py;
    u32 i, d, to;

    room = GetBoulderRoom(dune, &i);
    if (room == NULL || room->type != PUZZLE_TYPE_DUNES || direction < DIR_SOUTH || direction > DIR_EAST)
        return 0;
    d = sSideOfDirection[direction];
    GetRoomOrigin(room, &originX, &originY);
    x = dune->currentCoords.x - MAP_OFFSET - originX;
    y = dune->currentCoords.y - MAP_OFFSET - originY;
    PlayerGetDestCoords(&playerX, &playerY);
    px = playerX - MAP_OFFSET - originX;
    py = playerY - MAP_OFFSET - originY;
    if (!InRoom(px, py))
        return 0;
    Boulders_CurrentState(room, &state);
    // (The solver's state, with the dunes in object order.)
    state.boulders[i] = y * ROOM_TILES + x;
    memset(sCrustSeen, 0, sizeof(sCrustSeen));
    sCrustSeen[py * ROOM_TILES + px] = TRUE;
    if (!Boulders_Push(room, &state, sCrustSeen, i, d, &next))
        return 0;
    // Where it ends up: on in its slide, or in the sinkhole it filled.
    to = next.boulders[0];
    for (d = 0; d < 3; d++)
        if (!Boulders_HasBoulder(&state, next.boulders[d]))
            to = next.boulders[d];
    if (next.filled != state.filled)
    {
        u32 pit = 0;
        while (!((next.filled ^ state.filled) & (1u << pit)))
            pit++;
        for (to = 0; to < ROOM_TILES * ROOM_TILES && sBoulderPitIndex[to] != pit; to++)
            ;
    }
    return abs((s32)(to % ROOM_TILES) - x) + abs((s32)(to / ROOM_TILES) - y);
}

// From the end of a Strength push: a boulder that lands on a pit fills it.
void RandomDungeon_OnBoulderPushed(struct ObjectEvent *boulder)
{
    struct RandomDungeonPuzzleProgress *progress = &gSaveBlock3Ptr->randomDungeonPuzzle;
    struct PuzzleRoom *room;
    u8 *positions = (u8 *)&progress->visited[0];
    s32 originX, originY, x, y;
    u32 i;

    if (boulder->graphicsId == OBJ_EVENT_GFX_HEAVY_CRATE)
    {
        // So it stays put if it goes off screen and comes back.
        OverrideTemplateCoordsForObjectEvent(boulder);
        return;
    }
    room = GetBoulderRoom(boulder, &i);
    if (room == NULL)
        return;
    GetRoomOrigin(room, &originX, &originY);
    x = boulder->currentCoords.x - MAP_OFFSET - originX;
    y = boulder->currentCoords.y - MAP_OFFSET - originY;
    if (progress->chunk != room->chunk)
    {
        ClearPuzzleProgress();
        progress->chunk = room->chunk;
    }
    if (room->tiles[y][x] == PUZZLE_TILE_PIT && !Boulders_IsPitFilled(room, x, y))
    {
        positions[i] = y * ROOM_TILES + x;
        progress->visited[1] |= 1u << i;
        PlaySE(SE_FALL);
        FlagSet(Boulders_FlagOf(room, i));
        RemoveObjectEventByLocalIdAndMap(boulder->localId, gSaveBlock1Ptr->location.mapNum, gSaveBlock1Ptr->location.mapGroup);
        DrawPuzzleRoom(sRandomDungeons[GetCurrentRandomDungeon()].theme, room, -1, -1, TRUE);
    }
    else
    {
        positions[i] = y * ROOM_TILES + x;
        // So it stays put if it goes off screen and comes back.
        OverrideTemplateCoordsForObjectEvent(boulder);
    }
}

// Pressing A facing a hidden item.
const u8 *RandomDungeon_GetHiddenItemScript(struct MapPosition *position)
{
    u32 i;

    if (GetCurrentRandomDungeon() == RANDOM_DUNGEON_NONE)
        return NULL;
    for (i = 0; i < sNumHiddenItems; i++)
    {
        if (sHiddenX[i] + MAP_OFFSET != position->x || sHiddenY[i] + MAP_OFFSET != position->y || FlagGet(FLAG_TEMP_1E + i))
            continue;
        gSpecialVar_0x8004 = FLAG_TEMP_1E + i;
        gSpecialVar_0x8005 = sHiddenItems[i];
        gSpecialVar_0x8009 = 1;
        return EventScript_HiddenItemScript;
    }
    return NULL;
}

// The hidden items still to find on the floor (for the Itemfinder).
u32 RandomDungeon_GetHiddenItems(s16 *xs, s16 *ys)
{
    u32 i, n = 0;

    if (GetCurrentRandomDungeon() == RANDOM_DUNGEON_NONE)
        return 0;
    for (i = 0; i < sNumHiddenItems; i++)
    {
        if (FlagGet(FLAG_TEMP_1E + i))
            continue;
        xs[n] = sHiddenX[i];
        ys[n] = sHiddenY[i];
        n++;
    }
    return n;
}

// From SetHiddenItemFlag: a found hidden item stays gone for the rest of the day.
void RandomDungeon_OnHiddenItemFound(u16 flag)
{
    enum RandomDungeonId dungeon = GetCurrentRandomDungeon();

    if (dungeon == RANDOM_DUNGEON_NONE || flag < FLAG_TEMP_1E || flag >= FLAG_TEMP_1E + MAX_HIDDEN_ITEMS)
        return;
    GetDungeonRecord(dungeon)->hiddenItemsTaken |= 1u << (VarGet(VAR_RANDOM_DUNGEON_FLOOR) * MAX_HIDDEN_ITEMS + flag - FLAG_TEMP_1E);
}

// Every frame on the overworld: the crust in the player's room hardens and melts.
void RandomDungeon_OnFrame(void)
{
    enum RandomDungeonId dungeon;
    const struct PuzzleRoom *room;
    s16 playerX, playerY;
    s32 originX, originY;
    u32 state, tile;

    if (!sHasCrust || ArePlayerFieldControlsLocked() || gPaletteFade.active)
        return;
    dungeon = GetCurrentRandomDungeon();
    if (dungeon == RANDOM_DUNGEON_NONE)
        return;
    PlayerGetDestCoords(&playerX, &playerY);
    playerX -= MAP_OFFSET;
    playerY -= MAP_OFFSET;
    room = GetPuzzleRoom(GetChunkAt(playerX, playerY));
    if (room == NULL || room->type != PUZZLE_TYPE_CRUST || IsPuzzleSolved(room))
        return;
    sCrustTimer = (sCrustTimer + 1) % (2 * CRUST_PHASE_FRAMES);
    state = Crust_HardSet() | (Crust_Blinking() << 1);
    if (state != sCrustDrawn)
    {
        sCrustDrawn = state;
        DrawPuzzleRoom(sRandomDungeons[dungeon].theme, room, playerX, playerY, TRUE);
    }
    GetRoomOrigin(room, &originX, &originY);
    tile = room->tiles[playerY - originY][playerX - originX];
    if (Crust_IsCrust(tile) && !Crust_IsHard(room, tile) && IsPlayerStandingStill())
        ScriptContext_SetupScript(RandomDungeon_EventScript_CrustMelt);
}

// For tests: moves the crust's cycle on and redraws it.
void RandomDungeon_SetCrustTimer(u32 frames)
{
    u32 i;

    sCrustTimer = frames % (2 * CRUST_PHASE_FRAMES);
    for (i = 0; i < sNumPuzzleRooms; i++)
        if (sPuzzleRooms[i].type == PUZZLE_TYPE_CRUST)
            DrawPuzzleRoom(sRandomDungeons[GetCurrentRandomDungeon()].theme, &sPuzzleRooms[i], -1, -1, FALSE);
}

// Whether every boulder (or dune) puzzle on the floor can be solved, with its
// boulders placed, and boulder puzzles are side puzzles; counts them.
bool32 RandomDungeon_CheckBoulderPuzzles(u32 *count)
{
    u32 i, b, j;

    *count = 0;
    for (i = 0; i < sNumPuzzleRooms; i++)
    {
        const struct PuzzleRoom *room = &sPuzzleRooms[i];
        u16 graphicsId = (room->type == PUZZLE_TYPE_DUNES) ? OBJ_EVENT_GFX_SAND_DUNE : OBJ_EVENT_GFX_PUSHABLE_BOULDER;

        if (!HasBoulders(room))
            continue;
        if ((room->index == 0 && room->type == PUZZLE_TYPE_BOULDERS) || room->numBoulders < 2 || Boulders_Solve(room) < 0)
            return FALSE;
        for (b = 0; b < room->numBoulders; b++)
        {
            for (j = 0; j < sNumObjects; j++)
                if (gSaveBlock1Ptr->objectEventTemplates[j].localId == room->boulderLocalIds[b]
                 && gSaveBlock1Ptr->objectEventTemplates[j].graphicsId == graphicsId)
                    break;
            if (j == sNumObjects)
                return FALSE;
        }
        (*count)++;
    }
    return TRUE;
}

// Whether every quicksand field on the floor can be crossed (also once its
// prize is taken), but not on firm ground alone; counts them and gives the
// fewest steps onto quicksand any of them takes.
bool32 RandomDungeon_CheckQuicksandPuzzles(u32 *count, u32 *fewestSteps)
{
    u32 i;

    *count = 0;
    *fewestSteps = 0xFF;
    for (i = 0; i < sNumPuzzleRooms; i++)
    {
        const struct PuzzleRoom *room = &sPuzzleRooms[i];
        s32 steps;

        if (room->type != PUZZLE_TYPE_QUICKSAND)
            continue;
        if (room->openX < 0)
            return FALSE;
        steps = Quicksand_Solve(room, room->index != 0);
        if (steps < 0 || Quicksand_Solve(room, FALSE) < 0 || Quicksand_WalkReachesGoal(room, room->index != 0))
            return FALSE;
        *fewestSteps = min(*fewestSteps, (u32)steps);
        (*count)++;
    }
    return TRUE;
}

// Whether every crust puzzle on the floor needs both sets and can be crossed; counts them.
bool32 RandomDungeon_CheckCrustPuzzles(u32 *count)
{
    u32 i;

    *count = 0;
    for (i = 0; i < sNumPuzzleRooms; i++)
    {
        const struct PuzzleRoom *room = &sPuzzleRooms[i];

        if (room->type != PUZZLE_TYPE_CRUST)
            continue;
        if (room->openX < 0)
            return FALSE; // Nothing fit: an open room.
        if (!Crust_Reaches(room, 3) || Crust_Reaches(room, 1) || Crust_Reaches(room, 2))
            return FALSE;
        (*count)++;
    }
    return TRUE;
}

bool32 RandomDungeon_CheckVentPuzzles(u32 *fewestMoves)
{
    u32 i;

    *fewestMoves = 0xFF;
    for (i = 0; i < sNumPuzzleRooms; i++)
    {
        const struct PuzzleRoom *room = &sPuzzleRooms[i];
        u8 dist[ROOM_TILES * ROOM_TILES];
        s32 moves;

        if (room->type != PUZZLE_TYPE_VENTS && room->type != PUZZLE_TYPE_CONVEYORS)
            continue;
        if (room->openX < 0)
            return FALSE;
        moves = Vents_Solve(room, room->index != 0, dist);
        if (moves < 0 || !Vents_CanAlwaysLeave(room, room->index != 0) || !Vents_CanAlwaysLeave(room, FALSE)
         || (room->type == PUZZLE_TYPE_CONVEYORS && (Belts_HasLoop(room) || Vents_WalkReachesGoal(room, room->index != 0))))
            return FALSE;
        *fewestMoves = min(*fewestMoves, (u32)moves);
    }
    return TRUE;
}

// Whether every gate puzzle on the floor can be solved and never shuts the player in.
bool32 RandomDungeon_CheckGatePuzzles(u32 *fewestPresses)
{
    u32 i;

    *fewestPresses = 0xFF;
    for (i = 0; i < sNumPuzzleRooms; i++)
    {
        const struct PuzzleRoom *room = &sPuzzleRooms[i];
        s32 presses;

        if (!IsGatePuzzle(room->type))
            continue;
        if (room->openX < 0)
            return FALSE;
        presses = Gates_Solve(room);
        if (presses < 0 || !Gates_CanAlwaysLeave(room))
            return FALSE;
        *fewestPresses = min(*fewestPresses, (u32)presses);
    }
    return TRUE;
}

// For tests: whether a heavy crate at (fromX, fromY) can be pushed to (toX,
// toY) by the player at (playerX, playerY) (floor coordinates).
bool32 RandomDungeon_CanPushHeavyCrate(s16 fromX, s16 fromY, s16 toX, s16 toY, s16 playerX, s16 playerY)
{
    return CanPushHeavyCrate(fromX, fromY, toX, toY, playerX, playerY);
}

// For tests: the floor's HM obstacle (0: none, 1: a nook behind it, 2: a
// shortcut) and the tiles of its two objects.
u32 RandomDungeon_GetHMGate(s16 *xs, s16 *ys)
{
    u32 i;

    for (i = 0; i < HM_GATE_OBJECTS; i++)
    {
        xs[i] = sGateX[i];
        ys[i] = sGateY[i];
    }
    return sGateKind;
}
