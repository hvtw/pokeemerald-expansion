#ifndef GUARD_CONSTANTS_RANDOM_DUNGEON_H
#define GUARD_CONSTANTS_RANDOM_DUNGEON_H

// Hack: randomly generated dungeons. Each dungeon has one floor map whose
// layout is rebuilt from hand-drawn chunks every time a floor is entered.
enum RandomDungeonId
{
    RANDOM_DUNGEON_PETALBURG_WOODS,
    RANDOM_DUNGEON_GRANITE_CAVE,
    RANDOM_DUNGEON_FIERY_PATH,
    RANDOM_DUNGEON_DESERT,
    RANDOM_DUNGEON_NEW_MAUVILLE,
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

// Puzzle rooms: the room with the way down may be a full puzzle room (the way
// down is behind the puzzle), and other rooms are side puzzles guarding a prize.
// Puzzles solved and prizes taken are remembered for the day, a bit per
// (floor, puzzle) and (floor, prize).
#define RANDOM_DUNGEON_MAX_PUZZLES_PER_FLOOR 3 // The full puzzle, then side puzzles.
#define RANDOM_DUNGEON_MAX_PRIZES_PER_FLOOR  (RANDOM_DUNGEON_MAX_PUZZLES_PER_FLOOR - 1)
// Half the time the way down is behind a puzzle (percent).
#define RANDOM_DUNGEON_FULL_PUZZLE_CHANCE    50

enum RandomDungeonPuzzleType
{
    PUZZLE_TYPE_NONE,
    PUZZLE_TYPE_GATES,         // Switches flip which gates are raised.
    PUZZLE_TYPE_CRACKED_FLOOR, // Step on every cracked tile once to open the way.
    PUZZLE_TYPE_VENTS,         // Steam vents blast the player along until something stops them.
    PUZZLE_TYPE_CRUST,         // Cooling lava: two sets of crust take turns being hard.
    PUZZLE_TYPE_BOULDERS,      // Strength boulders pushed into pits to cross them.
    PUZZLE_TYPE_QUICKSAND,     // Quicksand drags the player a tile towards a sinkhole after each step.
    PUZZLE_TYPE_DUNES,         // Sand dunes slide when walked into; they fill the sinkholes they reach.
    PUZZLE_TYPE_BARRIERS,      // Blue and green switches each flip their own colour of barriers.
    PUZZLE_TYPE_CONVEYORS,     // Conveyor belts carry the player the way they run.
};

// What blocks each floor's HM side area or shortcut.
enum RandomDungeonHMGate
{
    HM_GATE_CUT,        // Cut trees.
    HM_GATE_ROCK_SMASH, // Rock Smash rocks.
    HM_GATE_CRATES,     // Crates: flimsy ones Rock Smash breaks or heavy ones Strength pushes (rolled per floor).
};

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
#define RANDOM_DUNGEON_FIERY_1         20
#define RANDOM_DUNGEON_FIERY_2         21
#define RANDOM_DUNGEON_FIERY_3         22
#define RANDOM_DUNGEON_FIERY_4         23
#define RANDOM_DUNGEON_FIERY_5         24
#define RANDOM_DUNGEON_FIERY_6         25
#define RANDOM_DUNGEON_FIERY_7         26
#define RANDOM_DUNGEON_FIERY_8         27
#define RANDOM_DUNGEON_FIERY_9         28
#define RANDOM_DUNGEON_FIERY_10        29
#define RANDOM_DUNGEON_DESERT_1        30
#define RANDOM_DUNGEON_DESERT_2        31
#define RANDOM_DUNGEON_DESERT_3        32
#define RANDOM_DUNGEON_DESERT_4        33
#define RANDOM_DUNGEON_DESERT_5        34
#define RANDOM_DUNGEON_DESERT_6        35
#define RANDOM_DUNGEON_DESERT_7        36
#define RANDOM_DUNGEON_DESERT_8        37
#define RANDOM_DUNGEON_DESERT_9        38
#define RANDOM_DUNGEON_DESERT_10       39
#define RANDOM_DUNGEON_NEW_MAUVILLE_1   40
#define RANDOM_DUNGEON_NEW_MAUVILLE_2   41
#define RANDOM_DUNGEON_NEW_MAUVILLE_3   42
#define RANDOM_DUNGEON_NEW_MAUVILLE_4   43
#define RANDOM_DUNGEON_NEW_MAUVILLE_5   44
#define RANDOM_DUNGEON_NEW_MAUVILLE_6   45
#define RANDOM_DUNGEON_NEW_MAUVILLE_7   46
#define RANDOM_DUNGEON_NEW_MAUVILLE_8   47
#define RANDOM_DUNGEON_NEW_MAUVILLE_9   48
#define RANDOM_DUNGEON_NEW_MAUVILLE_10  49
#define RANDOM_DUNGEON_TRAINERS_COUNT  50

// In random dungeons no Pokémon appears below the level it evolves at; a stone
// evolution that doesn't name a level counts as this one.
#define RANDOM_DUNGEON_STONE_EVO_LEVEL 20

// Clearing a dungeon leads to its reward room, which has a reward item or, this
// often (percent), a Pokémon to battle and catch.
#define RANDOM_DUNGEON_REWARD_MON_CHANCE 50 // Percent (user's call); always a Pokémon on the player's very first clear of a dungeon.
// The reward room's Pokémon can be up to this many levels above the dungeon's
// highest level (so prizes that evolve late, like Magcargo, can turn up).
#define RANDOM_DUNGEON_REWARD_LEVEL_BONUS 5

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
