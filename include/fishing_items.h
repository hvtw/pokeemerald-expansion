#ifndef GUARD_FISHING_ITEMS_H
#define GUARD_FISHING_ITEMS_H

#include "constants/items.h"

// Hack: how often (in %) what's on the hook is an item instead of a Pokémon.
#define FISHING_ITEM_CHANCE 15

enum Item ChooseFishedItem(u32 rod);
enum Item RollFishedItem(u32 rod);

#endif // GUARD_FISHING_ITEMS_H
