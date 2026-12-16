#include "global.h"
#include "climbing_shoes.h"
#include "event_data.h"
#include "event_object_movement.h"
#include "fieldmap.h"
#include "item.h"
#include "metatile_behavior.h"
#include "overworld.h"
#include "test/test.h"
#include "constants/items.h"
#include "constants/maps.h"

// Hack: Climbing Shoes key item (src/climbing_shoes.c).

static bool32 IsLedgeTile(s16 x, s16 y)
{
    u8 behavior = MapGridGetMetatileBehaviorAt(x, y);
    return MetatileBehavior_IsJumpNorth(behavior) || MetatileBehavior_IsJumpSouth(behavior)
        || MetatileBehavior_IsJumpEast(behavior) || MetatileBehavior_IsJumpWest(behavior);
}

static bool32 IsOpenGround(s16 x, s16 y)
{
    return !MapGridGetCollisionAt(x, y) && !IsLedgeTile(x, y);
}

// Loads a route with ledges and finds one with open ground on both sides.
// Sets (*belowX, *belowY) to the tile at the foot of the ledge and *climbDir
// to the direction that climbs it.
static bool32 FindLedge(s16 *belowX, s16 *belowY, enum Direction *climbDir)
{
    static const u16 maps[] = {MAP_ROUTE102, MAP_ROUTE103, MAP_ROUTE104, MAP_ROUTE116, MAP_ROUTE112};
    s16 x, y, topX, topY, footX, footY;
    u32 i;
    enum Direction jumpDir;

    for (i = 0; i < ARRAY_COUNT(maps); i++)
    {
        gMapHeader = *Overworld_GetMapHeaderByGroupAndId(MAP_GROUP(maps[i]), MAP_NUM(maps[i]));
        InitMap();
        for (y = MAP_OFFSET + 1; y < gBackupMapLayout.height - MAP_OFFSET - 1; y++)
        {
            for (x = MAP_OFFSET + 1; x < gBackupMapLayout.width - MAP_OFFSET - 1; x++)
            {
                for (jumpDir = DIR_SOUTH; jumpDir <= DIR_EAST; jumpDir++)
                {
                    if (GetLedgeJumpDirection(x, y, jumpDir) == DIR_NONE)
                        continue;
                    topX = footX = x;
                    topY = footY = y;
                    MoveCoords(GetOppositeDirection(jumpDir), &topX, &topY);
                    MoveCoords(jumpDir, &footX, &footY);
                    if (!IsOpenGround(topX, topY) || !IsOpenGround(footX, footY))
                        continue;
                    if (MapGridGetElevationAt(topX, topY) != MapGridGetElevationAt(footX, footY))
                        continue;
                    *belowX = footX;
                    *belowY = footY;
                    *climbDir = GetOppositeDirection(jumpDir);
                    return TRUE;
                }
            }
        }
    }
    return FALSE;
}

static void PlacePlayer(s16 x, s16 y, u8 avatarFlags)
{
    struct ObjectEvent *player = &gObjectEvents[0];

    memset(gObjectEvents, 0, sizeof(gObjectEvents));
    player->active = TRUE;
    player->isPlayer = TRUE;
    player->currentCoords.x = player->initialCoords.x = x;
    player->currentCoords.y = player->initialCoords.y = y;
    player->currentElevation = MapGridGetElevationAt(x, y);
    gPlayerAvatar.objectEventId = 0;
    gPlayerAvatar.flags = avatarFlags;
}

TEST("Climbing Shoes: the player can jump up a ledge from below")
{
    s16 x, y;
    enum Direction dir;
    ASSUME(FindLedge(&x, &y, &dir));
    FlagSet(FLAG_SYS_B_DASH);
    FlagSet(FLAG_CLIMBING_SHOES);
    PlacePlayer(x, y, PLAYER_AVATAR_FLAG_ON_FOOT);
    EXPECT(CanClimbLedge(x, y, dir));
}

TEST("Climbing Shoes: without them, ledges can't be climbed")
{
    s16 x, y;
    enum Direction dir;
    ASSUME(FindLedge(&x, &y, &dir));
    FlagSet(FLAG_SYS_B_DASH);
    FlagClear(FLAG_CLIMBING_SHOES);
    PlacePlayer(x, y, PLAYER_AVATAR_FLAG_ON_FOOT);
    EXPECT(!CanClimbLedge(x, y, dir));
}

TEST("Climbing Shoes: ledges can't be climbed on a bike")
{
    s16 x, y;
    enum Direction dir;
    ASSUME(FindLedge(&x, &y, &dir));
    FlagSet(FLAG_SYS_B_DASH);
    FlagSet(FLAG_CLIMBING_SHOES);
    PlacePlayer(x, y, PLAYER_AVATAR_FLAG_MACH_BIKE);
    EXPECT(!CanClimbLedge(x, y, dir));
}

TEST("Climbing Shoes: jumping down a ledge from above isn't a climb")
{
    s16 x, y, topX, topY;
    enum Direction dir;
    ASSUME(FindLedge(&x, &y, &dir));
    topX = x;
    topY = y;
    MoveCoords(dir, &topX, &topY);
    MoveCoords(dir, &topX, &topY);
    FlagSet(FLAG_SYS_B_DASH);
    FlagSet(FLAG_CLIMBING_SHOES);
    PlacePlayer(topX, topY, PLAYER_AVATAR_FLAG_ON_FOOT);
    EXPECT(!CanClimbLedge(topX, topY, GetOppositeDirection(dir)));
}

TEST("Climbing Shoes: a ledge can't be climbed onto a blocked tile")
{
    s16 x, y, topX, topY;
    enum Direction dir;
    ASSUME(FindLedge(&x, &y, &dir));
    topX = x;
    topY = y;
    MoveCoords(dir, &topX, &topY);
    MoveCoords(dir, &topX, &topY);
    FlagSet(FLAG_SYS_B_DASH);
    FlagSet(FLAG_CLIMBING_SHOES);
    PlacePlayer(x, y, PLAYER_AVATAR_FLAG_ON_FOOT);
    // Put another object on the landing tile.
    gObjectEvents[1].active = TRUE;
    gObjectEvents[1].currentCoords.x = topX;
    gObjectEvents[1].currentCoords.y = topY;
    gObjectEvents[1].currentElevation = gObjectEvents[0].currentElevation;
    EXPECT(!CanClimbLedge(x, y, dir));
}

TEST("Climbing Shoes: they're an upgrade to the Running Shoes, so they need them")
{
    s16 x, y;
    enum Direction dir;
    ASSUME(FindLedge(&x, &y, &dir));
    FlagClear(FLAG_SYS_B_DASH);
    FlagSet(FLAG_CLIMBING_SHOES);
    PlacePlayer(x, y, PLAYER_AVATAR_FLAG_ON_FOOT);
    EXPECT(!CanClimbLedge(x, y, dir));
}

TEST("Climbing Shoes: the old key item is removed from saves")
{
    ASSUME(GetItemPocket(ITEM_CLIMBING_SHOES) == POCKET_KEY_ITEMS);
    ClearBag();
    AddBagItem(ITEM_CLIMBING_SHOES, 1);
    ClimbingShoes_RemoveOldItem();
    EXPECT(!CheckBagHasItem(ITEM_CLIMBING_SHOES, 1));
}
