// Hack: key items that replace HMs. The Cutters and Pickaxe cut trees and
// smash rocks like Cut and Rock Smash (data/scripts/field_move_scripts.inc),
// the Flashlight lights dark caves like Flash as soon as you walk in, and the
// Wailmer Raft is ridden like Surf (the surf blob is drawn as the raft). They
// are sold at the outfitter's stall in Slateport's market, each from one badge
// after the badge its HM needs; before that the clerk says it's still being
// shipped. Once the player has a tool, Pokémon may forget its HM.
#include "global.h"
#include "event_data.h"
#include "field_player_avatar.h"
#include "hm_tools.h"
#include "item.h"
#include "random_battle.h"
#include "constants/items.h"
#include "constants/moves.h"

STATIC_ASSERT(HM_TOOLS_NO_MON == PARTY_SIZE, HMToolsNoMonIsPartySize);

struct HMTool
{
    enum Item item;
    enum Move move; // The HM it replaces.
    u8 badges;
};

static const struct HMTool sHMTools[HM_TOOL_COUNT] =
{
    // Prices are the items' own (src/data/items.h).
    [HM_TOOL_CUTTERS]      = { ITEM_CUTTERS,      MOVE_CUT,        2 }, // Cut: Stone Badge.
    [HM_TOOL_FLASHLIGHT]   = { ITEM_FLASHLIGHT,   MOVE_FLASH,      3 }, // Flash: Knuckle Badge.
    [HM_TOOL_PICKAXE]      = { ITEM_PICKAXE,      MOVE_ROCK_SMASH, 4 }, // Rock Smash: Dynamo Badge.
    [HM_TOOL_WAILMER_RAFT] = { ITEM_WAILMER_RAFT, MOVE_SURF,       6 }, // Surf: Balance Badge.
};

enum Item HMTools_GetItem(u32 tool)
{
    return sHMTools[tool].item;
}

u32 HMTools_GetBadgesNeeded(u32 tool)
{
    return sHMTools[tool].badges;
}

// Once the player has the tool for an HM, Pokémon may forget that HM.
bool32 HMTools_PlayerHasToolForMove(enum Move move)
{
    for (u32 tool = 0; tool < HM_TOOL_COUNT; tool++)
    {
        if (sHMTools[tool].move == move)
            return CheckBagHasItem(sHMTools[tool].item, 1);
    }
    return FALSE;
}

// Whether walking into surfable water offers the Wailmer Raft.
bool32 HMTools_CanUseWailmerRaft(void)
{
    return CheckBagHasItem(ITEM_WAILMER_RAFT, 1) && !TestPlayerAvatarFlags(PLAYER_AVATAR_FLAG_SURFING);
}

// Called when surfing starts: remembers whether it's on the raft, so the surf
// blob is drawn as the raft (also after warps and loading the game).
void HMTools_OnSurfStart(u32 monId)
{
    if (monId == HM_TOOLS_NO_MON)
        FlagSet(FLAG_WAILMER_RAFT_IN_USE);
    else
        FlagClear(FLAG_WAILMER_RAFT_IN_USE);
}

bool32 HMTools_IsOnWailmerRaft(void)
{
    return FlagGet(FLAG_WAILMER_RAFT_IN_USE);
}

// Dark caves start lit, the same as after using Flash.
bool32 HMTools_FlashlightLightsCave(void)
{
    return CheckBagHasItem(ITEM_FLASHLIGHT, 1);
}

// How many tools the outfitter stocks: they arrive in HM_TOOL_* order, each
// from its badge count. Special: VAR_RESULT = the count, VAR_0x8004 = the
// badges needed for the next one.
u32 HMToolShop_GetStockedCount(u32 badges)
{
    u32 count = 0;

    while (count < HM_TOOL_COUNT && badges >= sHMTools[count].badges)
        count++;
    return count;
}

void HMToolShop_CountStocked(void)
{
    gSpecialVar_Result = HMToolShop_GetStockedCount(GetPlayerBadgeCount());
    if (gSpecialVar_Result < HM_TOOL_COUNT)
        gSpecialVar_0x8004 = sHMTools[gSpecialVar_Result].badges;
}
