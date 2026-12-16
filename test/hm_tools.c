#include "global.h"
#include "event_data.h"
#include "field_player_avatar.h"
#include "hm_tools.h"
#include "item.h"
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

TEST("HM tools: the outfitter stocks each tool once the player has its badges")
{
    EXPECT_EQ(HMToolShop_GetStockedCount(0), 0);
    EXPECT_EQ(HMToolShop_GetStockedCount(1), 0);
    EXPECT_EQ(HMToolShop_GetStockedCount(2), 1);
    EXPECT_EQ(HMToolShop_GetStockedCount(3), 2);
    EXPECT_EQ(HMToolShop_GetStockedCount(5), 3);
    EXPECT_EQ(HMToolShop_GetStockedCount(6), 4);
    EXPECT_EQ(HMToolShop_GetStockedCount(8), HM_TOOL_COUNT);
}

TEST("HM tools: the outfitter says how many badges the next tool needs")
{
    SetBadges(3);
    HMToolShop_CountStocked();
    EXPECT_EQ(gSpecialVar_Result, 2);
    EXPECT_EQ(gSpecialVar_0x8004, 4);
}

TEST("HM tools: every tool has a price and can't be sold back")
{
    for (u32 tool = 0; tool < HM_TOOL_COUNT; tool++)
    {
        EXPECT_GT(GetItemPrice(HMTools_GetItem(tool)), 0);
        EXPECT(GetItemImportance(HMTools_GetItem(tool)));
    }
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
