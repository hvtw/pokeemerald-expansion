#ifndef GUARD_TAIL_BUNDLE_H
#define GUARD_TAIL_BUNDLE_H

// Hack: Tail Bundle. A Pokémon with it can hold up to three items at once
// (slot I is the normal held item, slots II and III are MON_DATA_HELD_ITEM_2/3).
// Holding the same item twice doesn't stack its effect.

#define MAX_HELD_ITEMS 3

enum Item GetBoxMonHeldItemInSlot(struct BoxPokemon *boxMon, u32 slot);
enum Item GetMonHeldItemInSlot(struct Pokemon *mon, u32 slot);
void SetBoxMonHeldItemInSlot(struct BoxPokemon *boxMon, u32 slot, enum Item item);
void SetMonHeldItemInSlot(struct Pokemon *mon, u32 slot, enum Item item);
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

#endif // GUARD_TAIL_BUNDLE_H
