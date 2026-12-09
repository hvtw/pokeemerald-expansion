#ifndef GUARD_ITEM_STORAGE_MOVE_H
#define GUARD_ITEM_STORAGE_MOVE_H

#include "task.h"

// Hack: PC Item Storage's MOVE ITEMS screen. PC items on the left, the Bag on the
// right; A moves the item under the cursor to the other side.
void StartItemStorageMoveItems(u8 taskId, TaskFunc returnFunc);

#endif // GUARD_ITEM_STORAGE_MOVE_H
