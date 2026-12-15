#include "global.h"
#include "ability_slots.h"
#include "pokemon.h"
#include "tail_bundle.h"
#include "constants/abilities.h"
#include "constants/items.h"

// Hack: Tail Bundle. See include/tail_bundle.h.

static const u8 sHeldItemFields[MAX_HELD_ITEMS] =
{
    MON_DATA_HELD_ITEM,
    MON_DATA_HELD_ITEM_2,
    MON_DATA_HELD_ITEM_3,
};

enum Item GetBoxMonHeldItemInSlot(struct BoxPokemon *boxMon, u32 slot)
{
    if (slot >= MAX_HELD_ITEMS)
        return ITEM_NONE;
    return GetBoxMonData(boxMon, sHeldItemFields[slot]);
}

enum Item GetMonHeldItemInSlot(struct Pokemon *mon, u32 slot)
{
    return GetBoxMonHeldItemInSlot(&mon->box, slot);
}

void SetBoxMonHeldItemInSlot(struct BoxPokemon *boxMon, u32 slot, enum Item item)
{
    if (slot < MAX_HELD_ITEMS)
        SetBoxMonData(boxMon, sHeldItemFields[slot], &item);
}

void SetMonHeldItemInSlot(struct Pokemon *mon, u32 slot, enum Item item)
{
    SetBoxMonHeldItemInSlot(&mon->box, slot, item);
}

u32 GetBoxMonHeldItemCapacity(struct BoxPokemon *boxMon)
{
    if (BoxMonHasAbility(boxMon, ABILITY_TAIL_BUNDLE))
        return MAX_HELD_ITEMS;
    return 1;
}

u32 GetMonHeldItemCapacity(struct Pokemon *mon)
{
    return GetBoxMonHeldItemCapacity(&mon->box);
}

u32 GetMonHeldItemCount(struct Pokemon *mon)
{
    u32 count = 0;
    for (u32 slot = 0; slot < MAX_HELD_ITEMS; slot++)
    {
        if (GetMonHeldItemInSlot(mon, slot) != ITEM_NONE)
            count++;
    }
    return count;
}

u32 GetMonFirstFreeHeldItemSlot(struct Pokemon *mon)
{
    u32 capacity = GetMonHeldItemCapacity(mon);
    for (u32 slot = 0; slot < capacity; slot++)
    {
        if (GetMonHeldItemInSlot(mon, slot) == ITEM_NONE)
            return slot;
    }
    return MAX_HELD_ITEMS;
}

void CompactBoxMonHeldItems(struct BoxPokemon *boxMon)
{
    enum Item items[MAX_HELD_ITEMS];
    u32 count = 0, slot;

    for (slot = 0; slot < MAX_HELD_ITEMS; slot++)
    {
        enum Item item = GetBoxMonHeldItemInSlot(boxMon, slot);
        if (item != ITEM_NONE)
            items[count++] = item;
    }
    for (slot = 0; slot < MAX_HELD_ITEMS; slot++)
    {
        enum Item item = (slot < count) ? items[slot] : ITEM_NONE;
        if (GetBoxMonHeldItemInSlot(boxMon, slot) != item)
            SetBoxMonHeldItemInSlot(boxMon, slot, item);
    }
}

void CompactMonHeldItems(struct Pokemon *mon)
{
    CompactBoxMonHeldItems(&mon->box);
}
