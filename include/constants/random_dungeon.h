#ifndef GUARD_CONSTANTS_RANDOM_DUNGEON_H
#define GUARD_CONSTANTS_RANDOM_DUNGEON_H

// Hack: randomly generated dungeons. Each dungeon has one floor map whose
// layout is rebuilt from hand-drawn chunks every time a floor is entered.
enum RandomDungeonId
{
    RANDOM_DUNGEON_PETALBURG_WOODS,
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

// Floors are at most this many chunks across and down.
#define RANDOM_DUNGEON_MAX_GRID        4

#endif // GUARD_CONSTANTS_RANDOM_DUNGEON_H
