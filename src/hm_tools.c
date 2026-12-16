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
#include "money.h"
#include "random_battle.h"
#include "string_util.h"
#include "constants/items.h"
#include "constants/moves.h"

STATIC_ASSERT(HM_TOOLS_NO_MON == PARTY_SIZE, HMToolsNoMonIsPartySize);

struct HMTool
{
    enum Item item;
    enum Move move; // The HM it replaces.
    u16 price;
    u8 badges;
};

static const struct HMTool sHMTools[HM_TOOL_COUNT] =
{
    [HM_TOOL_CUTTERS]    = { ITEM_CUTTERS,    MOVE_CUT,        3000, 2 }, // Cut: Stone Badge.
    [HM_TOOL_FLASHLIGHT] = { ITEM_FLASHLIGHT, MOVE_FLASH,      3000, 3 }, // Flash: Knuckle Badge.
    [HM_TOOL_PICKAXE]    = { ITEM_PICKAXE,    MOVE_ROCK_SMASH, 5000, 4 }, // Rock Smash: Dynamo Badge.
    [HM_TOOL_WAILMER_RAFT] = { ITEM_WAILMER_RAFT, MOVE_SURF,  10000, 6 }, // Surf: Balance Badge.
};

enum Item HMTools_GetItem(u32 tool)
{
    return sHMTools[tool].item;
}

u32 HMTools_GetPrice(u32 tool)
{
    return sHMTools[tool].price;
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

// Special. In: VAR_0x8004 = HM_TOOL_*. Out: VAR_RESULT = HM_TOOL_SHOP_*,
// VAR_0x8005 = the item, STR_VAR_2 = its name, STR_VAR_3 = its price (or,
// while it's still being shipped, the badges it needs). STR_VAR_1 is left
// alone, as the money box writes into it.
void HMToolShop_Prepare(void)
{
    u32 tool = gSpecialVar_0x8004;
    const struct HMTool *info = &sHMTools[tool];

    gSpecialVar_0x8005 = info->item;
    CopyItemName(info->item, gStringVar2);
    if (CheckBagHasItem(info->item, 1))
    {
        gSpecialVar_Result = HM_TOOL_SHOP_OWNED;
    }
    else if (GetPlayerBadgeCount() < info->badges)
    {
        ConvertIntToDecimalStringN(gStringVar3, info->badges, STR_CONV_MODE_LEFT_ALIGN, 1);
        gSpecialVar_Result = HM_TOOL_SHOP_SHIPPING;
    }
    else
    {
        ConvertIntToDecimalStringN(gStringVar3, info->price, STR_CONV_MODE_LEFT_ALIGN, 5);
        gSpecialVar_Result = IsEnoughMoney(&gSaveBlock1Ptr->money, info->price) ? HM_TOOL_SHOP_OK : HM_TOOL_SHOP_NO_MONEY;
    }
}

// Special. In: VAR_0x8004 = HM_TOOL_*.
void HMToolShop_Pay(void)
{
    RemoveMoney(&gSaveBlock1Ptr->money, sHMTools[gSpecialVar_0x8004].price);
}

// Special. Out: VAR_RESULT = whether there's anything the player hasn't bought.
void HMToolShop_AnythingLeft(void)
{
    gSpecialVar_Result = FALSE;
    for (u32 tool = 0; tool < HM_TOOL_COUNT; tool++)
    {
        if (!CheckBagHasItem(sHMTools[tool].item, 1))
            gSpecialVar_Result = TRUE;
    }
}
