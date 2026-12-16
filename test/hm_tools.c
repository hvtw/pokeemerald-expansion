#include "global.h"
#include "event_data.h"
#include "field_player_avatar.h"
#include "hm_tools.h"
#include "item.h"
#include "money.h"
#include "field_screen_effect.h"
#include "overworld.h"
#include "pokemon.h"
#include "test/test.h"
#include "constants/items.h"

// Hack: HM replacement tools (src/hm_tools.c).

static void SetBadges(u32 count)
{
    for (u32 i = 0; i < NUM_BADGES; i++)
    {
        if (i < count)
            FlagSet(FLAG_BADGE01_GET + i);
        else
            FlagClear(FLAG_BADGE01_GET + i);
    }
}

TEST("HM tools: each tool is sold one badge after its HM can be used")
{
    EXPECT_EQ(HMTools_GetBadgesNeeded(HM_TOOL_CUTTERS), 2);
    EXPECT_EQ(HMTools_GetBadgesNeeded(HM_TOOL_FLASHLIGHT), 3);
    EXPECT_EQ(HMTools_GetBadgesNeeded(HM_TOOL_PICKAXE), 4);
    EXPECT_EQ(HMTools_GetBadgesNeeded(HM_TOOL_WAILMER_RAFT), 6);
}

TEST("HM tools: the outfitter's answer depends on badges, money and the Bag")
{
    u32 badges = 8, money = 999999, expected = HM_TOOL_SHOP_OK;
    bool32 owned = FALSE;
    PARAMETRIZE { badges = 1; expected = HM_TOOL_SHOP_SHIPPING; }
    PARAMETRIZE { badges = 2; expected = HM_TOOL_SHOP_OK; }
    PARAMETRIZE { money = HMTools_GetPrice(HM_TOOL_CUTTERS) - 1; expected = HM_TOOL_SHOP_NO_MONEY; }
    PARAMETRIZE { money = HMTools_GetPrice(HM_TOOL_CUTTERS); expected = HM_TOOL_SHOP_OK; }
    PARAMETRIZE { owned = TRUE; expected = HM_TOOL_SHOP_OWNED; }
    ClearBag();
    SetBadges(badges);
    SetMoney(&gSaveBlock1Ptr->money, money);
    if (owned)
        AddBagItem(ITEM_CUTTERS, 1);
    gSpecialVar_0x8004 = HM_TOOL_CUTTERS;
    HMToolShop_Prepare();
    EXPECT_EQ(gSpecialVar_Result, expected);
    EXPECT_EQ(gSpecialVar_0x8005, ITEM_CUTTERS);
}

TEST("HM tools: paying takes the price")
{
    SetMoney(&gSaveBlock1Ptr->money, 10000);
    gSpecialVar_0x8004 = HM_TOOL_PICKAXE;
    HMToolShop_Pay();
    EXPECT_EQ(GetMoney(&gSaveBlock1Ptr->money), 10000 - HMTools_GetPrice(HM_TOOL_PICKAXE));
}

TEST("HM tools: the outfitter is sold out once every tool is bought")
{
    ClearBag();
    for (u32 tool = 0; tool < HM_TOOL_COUNT; tool++)
    {
        HMToolShop_AnythingLeft();
        EXPECT_EQ(gSpecialVar_Result, TRUE);
        AddBagItem(HMTools_GetItem(tool), 1);
    }
    HMToolShop_AnythingLeft();
    EXPECT_EQ(gSpecialVar_Result, FALSE);
}

TEST("HM tools: the Flashlight lights dark caves like Flash")
{
    bool32 flashlight = FALSE, cave = FALSE;
    u32 expected = 0;
    PARAMETRIZE { flashlight = FALSE; cave = TRUE;  expected = gMaxFlashLevel - 1; }
    PARAMETRIZE { flashlight = TRUE;  cave = TRUE;  expected = 1; }
    PARAMETRIZE { flashlight = TRUE;  cave = FALSE; expected = 0; }
    ClearBag();
    FlagClear(FLAG_SYS_USE_FLASH);
    if (flashlight)
        AddBagItem(ITEM_FLASHLIGHT, 1);
    gMapHeader.cave = cave;
    SetDefaultFlashLevel();
    EXPECT_EQ(GetFlashLevel(), expected);
    EXPECT_EQ(FlagGet(FLAG_SYS_USE_FLASH), flashlight && cave);
}

TEST("HM tools: an HM can be forgotten once the player has its tool")
{
    enum Move move = MOVE_NONE;
    enum Item item = ITEM_NONE;
    PARAMETRIZE { move = MOVE_CUT;        item = ITEM_CUTTERS; }
    PARAMETRIZE { move = MOVE_FLASH;      item = ITEM_FLASHLIGHT; }
    PARAMETRIZE { move = MOVE_ROCK_SMASH; item = ITEM_PICKAXE; }
    PARAMETRIZE { move = MOVE_SURF;       item = ITEM_WAILMER_RAFT; }
    ASSUME(P_CAN_FORGET_HIDDEN_MOVE == FALSE);
    ASSUME(IsMoveHM(move));
    ClearBag();
    EXPECT(CannotForgetMove(move));
    AddBagItem(item, 1);
    EXPECT(!CannotForgetMove(move));
}

TEST("HM tools: HMs without a tool still can't be forgotten")
{
    ASSUME(P_CAN_FORGET_HIDDEN_MOVE == FALSE);
    ClearBag();
    for (u32 tool = 0; tool < HM_TOOL_COUNT; tool++)
        AddBagItem(HMTools_GetItem(tool), 1);
    EXPECT(CannotForgetMove(MOVE_STRENGTH));
    EXPECT(CannotForgetMove(MOVE_WATERFALL));
}

TEST("HM tools: the Wailmer Raft is offered on foot, not while already surfing")
{
    u8 flags = PLAYER_AVATAR_FLAG_ON_FOOT;
    bool32 raft = TRUE, expected = TRUE;
    PARAMETRIZE { }
    PARAMETRIZE { raft = FALSE; expected = FALSE; }
    PARAMETRIZE { flags = PLAYER_AVATAR_FLAG_SURFING; expected = FALSE; }
    ClearBag();
    if (raft)
        AddBagItem(ITEM_WAILMER_RAFT, 1);
    gPlayerAvatar.flags = flags;
    EXPECT_EQ(HMTools_CanUseWailmerRaft(), expected);
}

TEST("HM tools: surfing remembers whether it's on the Wailmer Raft or a Pokémon")
{
    HMTools_OnSurfStart(HM_TOOLS_NO_MON);
    EXPECT(HMTools_IsOnWailmerRaft());
    HMTools_OnSurfStart(0);
    EXPECT(!HMTools_IsOnWailmerRaft());
}
