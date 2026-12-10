#include "global.h"
#include "event_data.h"
#include "item.h"
#include "pc_link.h"
#include "test/overworld_script.h"
#include "test/test.h"
#include "constants/items.h"

// Hack: PC Link key item (src/pc_link.c).

static void ClearBagAndPC(void)
{
    ClearBag();
    memset(gSaveBlock1Ptr->pcItems, 0, sizeof(gSaveBlock1Ptr->pcItems));
}

// Fills every slot of the Items pocket with items other than the Potion.
static void FillItemsPocket(void)
{
    struct BagPocket *pocket = &gBagPockets[POCKET_ITEMS];
    u32 used = 0;

    for (enum Item item = ITEM_NONE + 1; item < ITEMS_COUNT && used < pocket->capacity; item++)
    {
        if (item == ITEM_POTION || GetItemPocket(item) != POCKET_ITEMS)
            continue;
        if (AddBagItem(item, 1))
            used++;
    }
}

// Fills every PC slot with items other than the Potion.
static void FillPC(void)
{
    u32 used = 0;

    for (enum Item item = ITEM_NONE + 1; item < ITEMS_COUNT && used < PC_ITEMS_COUNT; item++)
    {
        if (item == ITEM_POTION || GetItemPocket(item) != POCKET_ITEMS)
            continue;
        if (AddPCItem(item, 1))
            used++;
    }
}

TEST("PC Link: without it, items don't fit in a full Bag")
{
    ASSUME(GetItemPocket(ITEM_POTION) == POCKET_ITEMS);
    ClearBagAndPC();
    FillItemsPocket();
    EXPECT(!CheckBagHasSpace(ITEM_POTION, 1));

    RUN_OVERWORLD_SCRIPT(
        checkitemspace ITEM_POTION, 1;
    );
    EXPECT_EQ(gSpecialVar_Result, FALSE);

    RUN_OVERWORLD_SCRIPT(
        additem ITEM_POTION, 1;
    );
    EXPECT_EQ(gSpecialVar_Result, FALSE);
    EXPECT(!CheckPCHasItem(ITEM_POTION, 1));
}

TEST("PC Link: items that don't fit in the Bag go to the PC")
{
    ASSUME(GetItemPocket(ITEM_POTION) == POCKET_ITEMS);
    ClearBagAndPC();
    AddBagItem(ITEM_PC_LINK, 1);
    FillItemsPocket();
    EXPECT(!CheckBagHasSpace(ITEM_POTION, 1));

    RUN_OVERWORLD_SCRIPT(
        checkitemspace ITEM_POTION, 3;
    );
    EXPECT_EQ(gSpecialVar_Result, TRUE);

    RUN_OVERWORLD_SCRIPT(
        additem ITEM_POTION, 3;
    );
    EXPECT_EQ(gSpecialVar_Result, TRUE);
    EXPECT(WasItemSentToPC());
    EXPECT(CheckPCHasItem(ITEM_POTION, 3));
    EXPECT(!CheckBagHasItem(ITEM_POTION, 1));
}

TEST("PC Link: items that fit in the Bag still go to the Bag")
{
    ClearBagAndPC();
    AddBagItem(ITEM_PC_LINK, 1);

    RUN_OVERWORLD_SCRIPT(
        additem ITEM_POTION, 1;
    );
    EXPECT_EQ(gSpecialVar_Result, TRUE);
    EXPECT(!WasItemSentToPC());
    EXPECT(CheckBagHasItem(ITEM_POTION, 1));
    EXPECT(!CheckPCHasItem(ITEM_POTION, 1));
}

TEST("PC Link: nothing is sent when the PC is full too")
{
    ASSUME(GetItemPocket(ITEM_POTION) == POCKET_ITEMS);
    ClearBagAndPC();
    AddBagItem(ITEM_PC_LINK, 1);
    FillItemsPocket();
    FillPC();

    RUN_OVERWORLD_SCRIPT(
        checkitemspace ITEM_POTION, 1;
    );
    EXPECT_EQ(gSpecialVar_Result, FALSE);

    RUN_OVERWORLD_SCRIPT(
        additem ITEM_POTION, 1;
    );
    EXPECT_EQ(gSpecialVar_Result, FALSE);
    EXPECT(!WasItemSentToPC());
    EXPECT(!CheckPCHasItem(ITEM_POTION, 1));
}
