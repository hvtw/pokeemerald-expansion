#ifndef GUARD_CLIMBING_SHOES_H
#define GUARD_CLIMBING_SHOES_H

// Hack: Climbing Shoes, an upgrade the Route 112 Hiker makes to the Running
// Shoes (FLAG_CLIMBING_SHOES; not an item). While the player has them and is on
// foot, walking into a ledge from below jumps up over it, like jumping down.

bool32 CanClimbLedge(s16 x, s16 y, enum Direction direction);
bool32 TryClimbLedge(enum Direction direction);
void ClimbingShoes_RemoveOldItem(void);

#endif // GUARD_CLIMBING_SHOES_H
