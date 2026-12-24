#include "global.h"
#include "event_data.h"
#include "fishing_items.h"
#include "item.h"
#include "random.h"
#include "test/overworld_script.h"
#include "test/test.h"

// Hack: fishing sometimes brings up an item (src/fishing_items.c).

static u32 GetAverageFishedItemPrice(u32 rod)
{
    u32 total = 0;

    for (u32 i = 0; i < 500; i++)
    {
        enum Item item = ChooseFishedItem(rod);

        EXPECT(item != ITEM_NONE && item < ITEMS_COUNT);
        EXPECT(GetItemPocket(item) != POCKET_KEY_ITEMS);
        total += GetItemPrice(item);
    }
    return total / 500;
}

TEST("Fishing items: better rods bring up better items")
{
    u32 oldRod, goodRod, superRod;

    SeedRng(1234);
    oldRod = GetAverageFishedItemPrice(OLD_ROD);
    goodRod = GetAverageFishedItemPrice(GOOD_ROD);
    superRod = GetAverageFishedItemPrice(SUPER_ROD);
    EXPECT_GT(goodRod, oldRod);
    EXPECT_GT(superRod, goodRod);
}

TEST("Fishing items: an item comes up about FISHING_ITEM_CHANCE percent of the time")
{
    u32 items = 0;

    SeedRng(1234);
    for (u32 i = 0; i < 2000; i++)
    {
        if (RollFishedItem(OLD_ROD) != ITEM_NONE)
            items++;
    }
    EXPECT_GE(items, 2000 * (FISHING_ITEM_CHANCE - 3) / 100);
    EXPECT_LE(items, 2000 * (FISHING_ITEM_CHANCE + 3) / 100);
}

TEST("Fishing items: the item goes into the Bag")
{
    ClearBag();
    gSpecialVar_0x8004 = ITEM_BIG_PEARL;
    RUN_OVERWORLD_SCRIPT(
        additem VAR_0x8004;
    );
    EXPECT(CheckBagHasItem(ITEM_BIG_PEARL, 1));
}
