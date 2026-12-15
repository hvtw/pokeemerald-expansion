#include "global.h"
#include "ability_slots.h"
#include "battle.h"
#include "battle_util.h"
#include "item.h"
#include "pokemon.h"
#include "random.h"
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

bool32 BoxMonHasHeldItemEffect(struct BoxPokemon *boxMon, enum HoldEffect holdEffect)
{
    for (u32 slot = 0; slot < MAX_HELD_ITEMS; slot++)
    {
        enum Item item = GetBoxMonHeldItemInSlot(boxMon, slot);
        if (item == ITEM_NONE)
            continue;
        if (item == ITEM_ENIGMA_BERRY_E_READER)
        {
            if (gSaveBlock1Ptr->enigmaBerry.holdEffect == holdEffect)
                return TRUE;
        }
        else if (GetItemHoldEffect(item) == holdEffect)
        {
            return TRUE;
        }
    }
    return FALSE;
}

bool32 MonHasHeldItemEffect(struct Pokemon *mon, enum HoldEffect holdEffect)
{
    return BoxMonHasHeldItemEffect(&mon->box, holdEffect);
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

// Battle.

enum HoldEffect GetBattlerHoldEffectInSlot(enum BattlerId battler, u32 slot, bool32 ignoreAbility)
{
    enum Item item;
    enum HoldEffect holdEffect;

    if (slot >= MAX_HELD_ITEMS)
        return HOLD_EFFECT_NONE;
    if (slot == 0)
        return ignoreAbility ? GetBattlerHoldEffectIgnoreAbility(battler) : GetBattlerHoldEffect(battler);

    item = gBattleMons[battler].items[slot];
    if (item == ITEM_NONE
     || gBattleStruct->battlerState[battler].notOnField
     || gSpecialStatuses[battler].attackerInParty)
        return HOLD_EFFECT_NONE;

    holdEffect = GetItemHoldEffect(item);
    if (gBattleMons[battler].volatiles.embargoTimer
     || gFieldStatuses & STATUS_FIELD_MAGIC_ROOM
     || (!ignoreAbility && !gBattleMons[battler].volatiles.gastroAcid && BattlerHasAbility(battler, ABILITY_KLUTZ)))
    {
        if (holdEffect != HOLD_EFFECT_DOUBLE_PRIZE)
            return HOLD_EFFECT_NONE;
    }
    return holdEffect;
}

bool32 BattlerHasExtraHoldEffect(enum BattlerId battler, enum HoldEffect holdEffect, bool32 ignoreAbility)
{
    if (holdEffect == HOLD_EFFECT_NONE || battler >= MAX_BATTLERS_COUNT)
        return FALSE;
    for (u32 slot = 1; slot < MAX_HELD_ITEMS; slot++)
    {
        if (gBattleMons[battler].items[slot] != ITEM_NONE
         && GetBattlerHoldEffectInSlot(battler, slot, ignoreAbility) == holdEffect)
        {
            gPotentialItemEffectBattler = battler;
            return TRUE;
        }
    }
    return FALSE;
}

bool32 BattlerHasHoldEffect(enum BattlerId battler, enum HoldEffect holdEffect)
{
    return GetBattlerHoldEffect(battler) == holdEffect || BattlerHasExtraHoldEffect(battler, holdEffect, FALSE);
}

bool32 BattlerHasHoldEffectIgnoreAbility(enum BattlerId battler, enum HoldEffect holdEffect)
{
    return GetBattlerHoldEffectIgnoreAbility(battler) == holdEffect || BattlerHasExtraHoldEffect(battler, holdEffect, TRUE);
}

u32 GetNextExtraItemSlot(enum BattlerId battler, u32 slot)
{
    for (slot++; slot < MAX_HELD_ITEMS; slot++)
    {
        enum Item item = gBattleMons[battler].items[slot];
        bool32 duplicate = FALSE;

        if (item == ITEM_NONE)
            continue;
        for (u32 earlier = 0; earlier < slot; earlier++)
        {
            if (gBattleMons[battler].items[earlier] == item)
                duplicate = TRUE;
        }
        if (!duplicate)
            return slot;
    }
    return MAX_HELD_ITEMS;
}

enum Item GetBattlerItemWithHoldEffect(enum BattlerId battler, enum HoldEffect holdEffect)
{
    for (u32 slot = 0; slot < MAX_HELD_ITEMS; slot++)
    {
        if (gBattleMons[battler].items[slot] != ITEM_NONE
         && GetBattlerHoldEffectInSlot(battler, slot, FALSE) == holdEffect)
            return gBattleMons[battler].items[slot];
    }
    return ITEM_NONE;
}

u32 GetBattlerHoldEffectParamFor(enum BattlerId battler, enum HoldEffect holdEffect)
{
    for (u32 slot = 1; slot < MAX_HELD_ITEMS; slot++)
    {
        if (GetBattlerHoldEffect(battler) != holdEffect
         && gBattleMons[battler].items[slot] != ITEM_NONE
         && GetBattlerHoldEffectInSlot(battler, slot, FALSE) == holdEffect)
            return GetItemHoldEffectParam(gBattleMons[battler].items[slot]);
    }
    return GetBattlerHoldEffectParam(battler);
}

enum Item GetBattlerChoiceItem(enum BattlerId battler)
{
    for (u32 slot = 0; slot < MAX_HELD_ITEMS; slot++)
    {
        if (gBattleMons[battler].items[slot] != ITEM_NONE
         && IsHoldEffectChoice(GetBattlerHoldEffectInSlot(battler, slot, FALSE)))
            return gBattleMons[battler].items[slot];
    }
    return gBattleMons[battler].item;
}

bool32 BattlerHoldsItem(enum BattlerId battler, enum Item item)
{
    for (u32 slot = 0; slot < MAX_HELD_ITEMS; slot++)
    {
        if (gBattleMons[battler].items[slot] == item)
            return item != ITEM_NONE;
    }
    return FALSE;
}

u32 GetBattlerHeldItemCount(enum BattlerId battler)
{
    u32 count = 0;
    for (u32 slot = 0; slot < MAX_HELD_ITEMS; slot++)
    {
        if (gBattleMons[battler].items[slot] != ITEM_NONE)
            count++;
    }
    return count;
}

u32 GetBattlerHeldItemCapacity(enum BattlerId battler)
{
    if (BattlerHasAbilityIgnoreMoldBreaker(battler, ABILITY_TAIL_BUNDLE))
        return MAX_HELD_ITEMS;
    return 1;
}

void MoveBattlerItemToFront(enum BattlerId battler, u32 slot)
{
    enum Item item;

    if (slot == 0 || slot >= MAX_HELD_ITEMS)
        return;
    item = gBattleMons[battler].items[slot];
    for (u32 i = slot; i > 0; i--)
        gBattleMons[battler].items[i] = gBattleMons[battler].items[i - 1];
    gBattleMons[battler].items[0] = item;
}

void MoveBattlerItemBackFromFront(enum BattlerId battler, u32 slot)
{
    enum Item item;

    if (slot == 0 || slot >= MAX_HELD_ITEMS)
        return;
    item = gBattleMons[battler].items[0];
    for (u32 i = 0; i < slot; i++)
        gBattleMons[battler].items[i] = gBattleMons[battler].items[i + 1];
    gBattleMons[battler].items[slot] = item;
}

bool32 BringHoldEffectToFront(enum BattlerId battler, enum HoldEffect holdEffect)
{
    if (GetBattlerHoldEffect(battler) == holdEffect)
        return holdEffect != HOLD_EFFECT_NONE;
    for (u32 slot = 1; slot < MAX_HELD_ITEMS; slot++)
    {
        if (gBattleMons[battler].items[slot] != ITEM_NONE
         && GetBattlerHoldEffectInSlot(battler, slot, FALSE) == holdEffect)
        {
            MoveBattlerItemToFront(battler, slot);
            return TRUE;
        }
    }
    return FALSE;
}

void CompactBattlerItems(enum BattlerId battler)
{
    u32 count = 0;
    enum Item items[MAX_HELD_ITEMS];

    for (u32 slot = 0; slot < MAX_HELD_ITEMS; slot++)
    {
        if (gBattleMons[battler].items[slot] != ITEM_NONE)
            items[count++] = gBattleMons[battler].items[slot];
    }
    for (u32 slot = 0; slot < MAX_HELD_ITEMS; slot++)
        gBattleMons[battler].items[slot] = (slot < count) ? items[slot] : ITEM_NONE;
}

u32 PickRandomBattlerItem(enum BattlerId battler)
{
    u32 count = GetBattlerHeldItemCount(battler);
    u32 slot;

    CompactBattlerItems(battler);
    if (count <= 1)
        return 0;
    slot = RandomUniform(RNG_TAIL_BUNDLE_ITEM, 0, count - 1);
    MoveBattlerItemToFront(battler, slot);
    return slot;
}

bool32 CanBattlerReceiveItem(enum BattlerId battler)
{
    return gBattleMons[battler].item == ITEM_NONE
        || GetBattlerHeldItemCount(battler) < GetBattlerHeldItemCapacity(battler);
}

bool32 GiveBattlerItem(enum BattlerId battler, enum Item item)
{
    CompactBattlerItems(battler);
    if (gBattleMons[battler].item == ITEM_NONE)
    {
        gBattleMons[battler].item = item;
        return TRUE;
    }
    for (u32 slot = 1; slot < GetBattlerHeldItemCapacity(battler); slot++)
    {
        if (gBattleMons[battler].items[slot] == ITEM_NONE)
        {
            gBattleMons[battler].items[slot] = item;
            return TRUE;
        }
    }
    return FALSE;
}

u32 PickRandomBattlerBerry(enum BattlerId battler)
{
    u32 berrySlots[MAX_HELD_ITEMS];
    u32 count = 0;
    u32 slot;

    CompactBattlerItems(battler);
    for (slot = 0; slot < MAX_HELD_ITEMS; slot++)
    {
        if (gBattleMons[battler].items[slot] != ITEM_NONE
         && GetItemPocket(gBattleMons[battler].items[slot]) == POCKET_BERRIES)
            berrySlots[count++] = slot;
    }
    if (count == 0)
        return 0;
    slot = berrySlots[count == 1 ? 0 : RandomUniform(RNG_TAIL_BUNDLE_ITEM, 0, count - 1)];
    MoveBattlerItemToFront(battler, slot);
    return slot;
}

void RestoreMonHeldItems(struct Pokemon *mon, const struct LostItem *lostItem, enum Item extraItem)
{
    enum Item originals[MAX_HELD_ITEMS] = {lostItem->originalItem, lostItem->originalExtraItems[0], lostItem->originalExtraItems[1]};
    enum Item current[MAX_HELD_ITEMS + 1];
    enum Item result[MAX_HELD_ITEMS] = {ITEM_NONE};
    bool8 matched[MAX_HELD_ITEMS + 1] = {FALSE};
    u32 capacity = GetMonHeldItemCapacity(mon);
    u32 count = 0;
    u32 i, j;

    for (i = 0; i < MAX_HELD_ITEMS; i++)
        current[i] = GetMonHeldItemInSlot(mon, i);
    current[MAX_HELD_ITEMS] = extraItem;

    // The original non-Berry items come back (still held ones count as given back).
    for (i = 0; i < MAX_HELD_ITEMS && count < capacity; i++)
    {
        if (originals[i] == ITEM_NONE || GetItemPocket(originals[i]) == POCKET_BERRIES)
            continue;
        result[count++] = originals[i];
        for (j = 0; j <= MAX_HELD_ITEMS; j++)
        {
            if (!matched[j] && current[j] == originals[i])
            {
                matched[j] = TRUE;
                break;
            }
        }
    }
    // Then whatever else it holds: Berries it didn't use, items it got in battle.
    for (j = 0; j <= MAX_HELD_ITEMS && count < capacity; j++)
    {
        if (!matched[j] && current[j] != ITEM_NONE)
            result[count++] = current[j];
    }
    for (i = 0; i < MAX_HELD_ITEMS; i++)
        SetMonHeldItemInSlot(mon, i, result[i]);
}

bool32 TryPickRandomLosableBattlerItem(enum BattlerId battler, enum BattlerId otherBattler)
{
    u32 slot = PickRandomBattlerItem(battler);
    if (CanBattlerGetOrLoseItem(battler, otherBattler, gBattleMons[battler].item))
        return TRUE;
    MoveBattlerItemBackFromFront(battler, slot);
    return FALSE;
}

enum Item PickRandomStealableBattlerItem(enum BattlerId stealer, enum BattlerId battler)
{
    u32 slot = PickRandomBattlerItem(battler);
    if (gBattleMons[battler].item != ITEM_NONE && CanStealItem(stealer, battler, gBattleMons[battler].item))
        return gBattleMons[battler].item;
    MoveBattlerItemBackFromFront(battler, slot);
    return ITEM_NONE;
}
