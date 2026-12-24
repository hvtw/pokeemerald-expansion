// Hack: fishing sometimes brings up an item instead of a Pokémon, and a better
// rod brings up better ones. Rolled in src/fishing.c once something is reeled in.
#include "global.h"
#include "fishing_items.h"
#include "item.h"
#include "random.h"

struct FishedItem
{
    enum Item item;
    u8 weight;
};

// Each rod's weights add up to 100.
static const struct FishedItem sOldRodItems[] =
{
    { ITEM_FRESH_WATER, 25 },
    { ITEM_POTION,      20 },
    { ITEM_POKE_BALL,   20 },
    { ITEM_ORAN_BERRY,  15 },
    { ITEM_NET_BALL,    10 },
    { ITEM_PEARL,       10 },
};

static const struct FishedItem sGoodRodItems[] =
{
    { ITEM_SUPER_POTION, 20 },
    { ITEM_NET_BALL,     20 },
    { ITEM_PEARL,        20 },
    { ITEM_ETHER,        15 },
    { ITEM_HEART_SCALE,  15 },
    { ITEM_DIVE_BALL,    10 },
};

static const struct FishedItem sSuperRodItems[] =
{
    { ITEM_HYPER_POTION, 20 },
    { ITEM_DIVE_BALL,    20 },
    { ITEM_SUPER_ETHER,  15 },
    { ITEM_HEART_SCALE,  15 },
    { ITEM_PEARL,        10 },
    { ITEM_BIG_PEARL,    10 },
    { ITEM_WATER_STONE,   5 },
    { ITEM_MYSTIC_WATER,  5 },
};

enum Item ChooseFishedItem(u32 rod)
{
    const struct FishedItem *items;
    u32 count, roll;

    switch (rod)
    {
    case SUPER_ROD:
        items = sSuperRodItems;
        count = ARRAY_COUNT(sSuperRodItems);
        break;
    case GOOD_ROD:
        items = sGoodRodItems;
        count = ARRAY_COUNT(sGoodRodItems);
        break;
    case OLD_ROD:
    default:
        items = sOldRodItems;
        count = ARRAY_COUNT(sOldRodItems);
        break;
    }

    roll = Random() % 100;
    for (u32 i = 0; i < count - 1; i++)
    {
        if (roll < items[i].weight)
            return items[i].item;
        roll -= items[i].weight;
    }
    return items[count - 1].item;
}

// ITEM_NONE when it's a Pokémon on the hook.
enum Item RollFishedItem(u32 rod)
{
    if (Random() % 100 >= FISHING_ITEM_CHANCE)
        return ITEM_NONE;
    return ChooseFishedItem(rod);
}
