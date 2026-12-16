#include "global.h"
#include "climbing_shoes.h"
#include "event_data.h"
#include "event_object_movement.h"
#include "field_player_avatar.h"
#include "fieldmap.h"
#include "item.h"
#include "constants/flags.h"
#include "metatile_behavior.h"
#include "constants/items.h"

// Hack: Climbing Shoes, an upgrade to the Running Shoes (see include/climbing_shoes.h).

static bool32 IsLedge(u8 behavior)
{
    return MetatileBehavior_IsJumpNorth(behavior)
        || MetatileBehavior_IsJumpSouth(behavior)
        || MetatileBehavior_IsJumpEast(behavior)
        || MetatileBehavior_IsJumpWest(behavior);
}

// Whether the player, standing at (x, y), can climb up a ledge in the given direction.
bool32 CanClimbLedge(s16 x, s16 y, enum Direction direction)
{
    struct ObjectEvent *player = &gObjectEvents[gPlayerAvatar.objectEventId];
    s16 ledgeX = x, ledgeY = y;
    s16 landX, landY;

    if (!FlagGet(FLAG_SYS_B_DASH) || !FlagGet(FLAG_CLIMBING_SHOES))
        return FALSE;
    // Only on foot: not on a bike, surfing or underwater.
    if (gPlayerAvatar.flags & (PLAYER_AVATAR_FLAG_MACH_BIKE | PLAYER_AVATAR_FLAG_ACRO_BIKE
                             | PLAYER_AVATAR_FLAG_SURFING | PLAYER_AVATAR_FLAG_UNDERWATER))
        return FALSE;

    // The next tile must be a ledge that jumps down towards the player.
    MoveCoords(direction, &ledgeX, &ledgeY);
    if (GetLedgeJumpDirection(ledgeX, ledgeY, GetOppositeDirection(direction)) == DIR_NONE)
        return FALSE;

    // The tile past the ledge must be free ground the player could stand on.
    landX = ledgeX;
    landY = ledgeY;
    MoveCoords(direction, &landX, &landY);
    if (IsLedge(MapGridGetMetatileBehaviorAt(landX, landY)))
        return FALSE;
    return GetCollisionAtCoords(player, landX, landY, direction) == COLLISION_NONE;
}

// The Climbing Shoes used to be a key item. Saves from then have the flag
// already, so the old item (now a blank entry) is just thrown away.
void ClimbingShoes_RemoveOldItem(void)
{
    if (CheckBagHasItem(ITEM_CLIMBING_SHOES, 1))
        RemoveBagItem(ITEM_CLIMBING_SHOES, 1);
}

bool32 TryClimbLedge(enum Direction direction)
{
    struct ObjectEvent *player = &gObjectEvents[gPlayerAvatar.objectEventId];

    if (!CanClimbLedge(player->currentCoords.x, player->currentCoords.y, direction))
        return FALSE;
    PlayerJumpLedge(direction);
    return TRUE;
}
