#ifndef GUARD_PC_LINK_H
#define GUARD_PC_LINK_H

// Hack: PC Link key item. While the player has it, items picked up or received
// in scripts (item balls, hidden items, gifts) go to the PC when they don't fit
// in the Bag. Key items and the Battle Pyramid's bag are never redirected.

bool32 CheckItemSpaceWithPCLink(enum Item itemId, u16 count);
bool32 AddItemWithPCLink(enum Item itemId, u16 count);
bool8 WasItemSentToPC(void);

#endif // GUARD_PC_LINK_H
