#ifndef GUARD_CONSTANTS_RANDOM_DUNGEON_H
#define GUARD_CONSTANTS_RANDOM_DUNGEON_H

// Hack: randomly generated dungeons. Each dungeon has one floor map whose
// layout is rebuilt from hand-drawn chunks every time a floor is entered.
enum RandomDungeonId
{
    RANDOM_DUNGEON_PETALBURG_WOODS,
    RANDOM_DUNGEON_GRANITE_CAVE,
    RANDOM_DUNGEON_COUNT,
    RANDOM_DUNGEON_NONE = 0xFF,
};

// A chunk is RANDOM_DUNGEON_CHUNK_SIZE tiles square, made of 2x2-tile cells.
// Its outer ring of cells is wall except the doors in the middle of each side.
#define RANDOM_DUNGEON_CHUNK_SIZE      16
#define RANDOM_DUNGEON_CELL_SIZE       2
#define RANDOM_DUNGEON_CHUNK_CELLS     (RANDOM_DUNGEON_CHUNK_SIZE / RANDOM_DUNGEON_CELL_SIZE)
#define RANDOM_DUNGEON_DOOR_CELL_START 3
#define RANDOM_DUNGEON_DOOR_CELLS      2

// Items picked up are remembered in two vars, a bit per (floor, item), so a
// dungeon can have up to 32 / RANDOM_DUNGEON_MAX_ITEMS_PER_FLOOR floors with items.
#define RANDOM_DUNGEON_MAX_ITEMS_PER_FLOOR 4

// Trainers beaten today are remembered the same way, a bit per (floor, trainer).
#define RANDOM_DUNGEON_MAX_TRAINERS_PER_FLOOR 3

// Trainer pools (src/data/random_dungeon_trainers.party).
#define RANDOM_DUNGEON_WOODS_1         0
#define RANDOM_DUNGEON_WOODS_2         1
#define RANDOM_DUNGEON_WOODS_3         2
#define RANDOM_DUNGEON_WOODS_4         3
#define RANDOM_DUNGEON_WOODS_5         4
#define RANDOM_DUNGEON_WOODS_6         5
#define RANDOM_DUNGEON_WOODS_7         6
#define RANDOM_DUNGEON_WOODS_8         7
#define RANDOM_DUNGEON_WOODS_9         8
#define RANDOM_DUNGEON_WOODS_10        9
#define RANDOM_DUNGEON_GRANITE_1        10
#define RANDOM_DUNGEON_GRANITE_2        11
#define RANDOM_DUNGEON_GRANITE_3        12
#define RANDOM_DUNGEON_GRANITE_4        13
#define RANDOM_DUNGEON_GRANITE_5        14
#define RANDOM_DUNGEON_GRANITE_6        15
#define RANDOM_DUNGEON_GRANITE_7        16
#define RANDOM_DUNGEON_GRANITE_8        17
#define RANDOM_DUNGEON_GRANITE_9        18
#define RANDOM_DUNGEON_GRANITE_10       19
#define RANDOM_DUNGEON_TRAINERS_COUNT  20

// In random dungeons no Pokémon appears below the level it evolves at; a stone
// evolution that doesn't name a level counts as this one.
#define RANDOM_DUNGEON_STONE_EVO_LEVEL 20

// Clearing a dungeon leads to its reward room, which has a reward item or, this
// often (percent), a Pokémon to battle and catch.
#define RANDOM_DUNGEON_REWARD_MON_CHANCE 20

enum RandomDungeonRewardTier
{
    REWARD_TIER_COMMON,
    REWARD_TIER_UNCOMMON,
    REWARD_TIER_RARE,
    REWARD_TIER_VERY_RARE, // Pokémon at this tier are shiny.
    REWARD_TIER_COUNT,
};

// Save space for each dungeon's day record (gSaveBlock3Ptr->randomDungeons).
#define RANDOM_DUNGEON_SAVE_SLOTS 16

// Floors are at most this many chunks across and down.
#define RANDOM_DUNGEON_MAX_GRID        4

#endif // GUARD_CONSTANTS_RANDOM_DUNGEON_H
