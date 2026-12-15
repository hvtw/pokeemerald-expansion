#ifndef GUARD_TAIL_BUNDLE_H
#define GUARD_TAIL_BUNDLE_H

// Hack: Tail Bundle. A Pokémon with it can hold up to three items at once
// (slot I is the normal held item, slots II and III are MON_DATA_HELD_ITEM_2/3).
// Holding the same item twice doesn't stack its effect.

// MAX_HELD_ITEMS is in include/pokemon.h.

enum Item GetBoxMonHeldItemInSlot(struct BoxPokemon *boxMon, u32 slot);
enum Item GetMonHeldItemInSlot(struct Pokemon *mon, u32 slot);
void SetBoxMonHeldItemInSlot(struct BoxPokemon *boxMon, u32 slot, enum Item item);
void SetMonHeldItemInSlot(struct Pokemon *mon, u32 slot, enum Item item);
// Whether any of the Pokémon's held items has this hold effect.
bool32 MonHasHeldItemEffect(struct Pokemon *mon, enum HoldEffect holdEffect);
bool32 BoxMonHasHeldItemEffect(struct BoxPokemon *boxMon, enum HoldEffect holdEffect);
// How many items the Pokémon can hold: 3 with Tail Bundle, otherwise 1.
u32 GetMonHeldItemCapacity(struct Pokemon *mon);
u32 GetBoxMonHeldItemCapacity(struct BoxPokemon *boxMon);
u32 GetMonHeldItemCount(struct Pokemon *mon);
// The first slot without an item that the Pokémon can use, or MAX_HELD_ITEMS.
u32 GetMonFirstFreeHeldItemSlot(struct Pokemon *mon);
// Moves the items up so the filled slots come first (slot I holds an item
// whenever any slot does, so code that only looks at slot I still works).
void CompactBoxMonHeldItems(struct BoxPokemon *boxMon);
void CompactMonHeldItems(struct Pokemon *mon);

// Battle. A battler's items are gBattleMons[b].items[]; filled slots come first.
// Hold effects are negated as for slot I (Embargo, Magic Room, Klutz).
enum HoldEffect GetBattlerHoldEffectInSlot(enum BattlerId battler, u32 slot, bool32 ignoreAbility);
// Whether an item in slot II or III has this hold effect.
bool32 BattlerHasExtraHoldEffect(enum BattlerId battler, enum HoldEffect holdEffect, bool32 ignoreAbility);
bool32 BattlerHasHoldEffect(enum BattlerId battler, enum HoldEffect holdEffect);
bool32 BattlerHasHoldEffectIgnoreAbility(enum BattlerId battler, enum HoldEffect holdEffect);
// `value` is the battler's slot I hold effect as the caller has it (e.g. ctx->holdEffects[b]).
#define HAS_HOLD_EFFECT(battler, value, holdEffect) ((value) == (holdEffect) || BattlerHasExtraHoldEffect(battler, holdEffect, FALSE))
// For looping over a battler's items for passive effects: the next slot after
// `slot` (from slot II on) whose item isn't the same as an earlier slot's (the
// same item twice doesn't stack), or MAX_HELD_ITEMS. Start the loop at slot 0.
u32 GetNextExtraItemSlot(enum BattlerId battler, u32 slot);
// The hold effect of the item in a slot: `slotIValue` (the caller's value) for slot I.
#define HOLD_EFFECT_IN_SLOT(battler, slot, slotIValue) ((slot) == 0 ? (slotIValue) : GetBattlerHoldEffectInSlot(battler, slot, FALSE))
// Whether the battler holds a Choice item; `value` is its slot I hold effect.
#define HAS_CHOICE_ITEM(battler, value) (IsHoldEffectChoice(value) \
    || BattlerHasExtraHoldEffect(battler, HOLD_EFFECT_CHOICE_BAND, FALSE) \
    || BattlerHasExtraHoldEffect(battler, HOLD_EFFECT_CHOICE_SPECS, FALSE) \
    || BattlerHasExtraHoldEffect(battler, HOLD_EFFECT_CHOICE_SCARF, FALSE))
enum Item GetBattlerChoiceItem(enum BattlerId battler);
// The battler's held item with this hold effect (slot I first), or ITEM_NONE.
enum Item GetBattlerItemWithHoldEffect(enum BattlerId battler, enum HoldEffect holdEffect);
// The param (strength) of the battler's item with this hold effect (slot I first).
u32 GetBattlerHoldEffectParamFor(enum BattlerId battler, enum HoldEffect holdEffect);
bool32 BattlerHoldsItem(enum BattlerId battler, enum Item item);
u32 GetBattlerHeldItemCount(enum BattlerId battler);
// How many items the battler can hold: 3 with Tail Bundle, otherwise 1.
u32 GetBattlerHeldItemCapacity(enum BattlerId battler);
// Puts the item in the given slot in slot I and moves the items before it down
// one, so code that uses or removes slot I's item acts on it and the other
// items keep their order.
void MoveBattlerItemToFront(enum BattlerId battler, u32 slot);
// Undoes MoveBattlerItemToFront.
void MoveBattlerItemBackFromFront(enum BattlerId battler, u32 slot);
// If the battler holds an item with this hold effect, puts it in slot I and returns TRUE.
bool32 BringHoldEffectToFront(enum BattlerId battler, enum HoldEffect holdEffect);
// Moves the battler's items up so filled slots come first.
void CompactBattlerItems(enum BattlerId battler);
// Item theft and swaps (Thief, Covet, Knock Off, Trick, Pickpocket, ...) take a
// random one of the battler's items: this puts a random one in slot I, where
// that code looks, and returns its old slot (for MoveBattlerItemBackFromFront
// if nothing happens).
u32 PickRandomBattlerItem(enum BattlerId battler);
struct LostItem;
// After battle: gives back the Pokémon's original non-Berry items, then keeps
// whatever else it holds now (and `extraItem`), as far as there's room.
void RestoreMonHeldItems(struct Pokemon *mon, const struct LostItem *lostItem, enum Item extraItem);
// Picks a random item of `battler` (as PickRandomBattlerItem) that it can lose to
// `otherBattler` (CanBattlerGetOrLoseItem); if it can't lose that one, the items
// are put back and it returns FALSE.
bool32 TryPickRandomLosableBattlerItem(enum BattlerId battler, enum BattlerId otherBattler);
// The same for `stealer` stealing from `battler` (CanStealItem); returns the item
// now in slot I, or ITEM_NONE.
enum Item PickRandomStealableBattlerItem(enum BattlerId stealer, enum BattlerId battler);
// Like PickRandomBattlerItem, but only among the battler's Berries (Bug Bite,
// Pluck, Incinerate); does nothing if it has none.
u32 PickRandomBattlerBerry(enum BattlerId battler);
// Whether the battler can take another item: no item yet, or a free slot with Tail Bundle.
bool32 CanBattlerReceiveItem(enum BattlerId battler);
// Gives the battler an item: slot I if it has none, otherwise its first free slot
// (Tail Bundle). Returns FALSE if there's no room.
bool32 GiveBattlerItem(enum BattlerId battler, enum Item item);

#endif // GUARD_TAIL_BUNDLE_H
