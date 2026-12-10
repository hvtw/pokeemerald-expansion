#include "global.h"
#include "battle_pyramid.h"
#include "event_data.h"
#include "item.h"
#include "pc_link.h"
#include "constants/battle_pyramid.h"
#include "constants/items.h"

// Hack: PC Link key item (see include/pc_link.h).

// Whether the last item added by a script went to the PC, for its message.
static EWRAM_DATA bool8 sItemSentToPC = FALSE;

static bool32 CanSendItemToPC(enum Item itemId, u16 count)
{
    if (!CheckBagHasItem(ITEM_PC_LINK, 1))
        return FALSE;
    // The Battle Pyramid uses its own bag, which can't reach the PC.
    if (CurrentBattlePyramidLocation() != PYRAMID_LOCATION_NONE || FlagGet(FLAG_STORING_ITEMS_IN_PYRAMID_BAG))
        return FALSE;
    // Key items always stay in the Bag.
    if (GetItemPocket(itemId) == POCKET_KEY_ITEMS || GetItemPocket(itemId) >= POCKETS_COUNT)
        return FALSE;
    return GetFreeSpaceForItemInPC(itemId) >= count;
}

bool32 CheckItemSpaceWithPCLink(enum Item itemId, u16 count)
{
    return CheckBagHasSpace(itemId, count) || CanSendItemToPC(itemId, count);
}

bool32 AddItemWithPCLink(enum Item itemId, u16 count)
{
    sItemSentToPC = FALSE;
    if (AddBagItem(itemId, count))
        return TRUE;
    if (CanSendItemToPC(itemId, count) && AddPCItem(itemId, count))
    {
        sItemSentToPC = TRUE;
        return TRUE;
    }
    return FALSE;
}

// Special: VAR_RESULT = whether the last script additem sent the item to the PC.
bool8 WasItemSentToPC(void)
{
    return sItemSentToPC;
}
