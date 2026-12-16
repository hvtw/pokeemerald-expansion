#include "global.h"
#include "event_data.h"
#include "field_player_avatar.h"
#include "hm_tools.h"
#include "item.h"
#include "field_screen_effect.h"
#include "overworld.h"
#include "pokemon.h"
#include "test/test.h"
#include "constants/event_objects.h"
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

TEST("HM tools: Dive can be forgotten once the Wailmer Raft has its dive kit")
{
    ASSUME(P_CAN_FORGET_HIDDEN_MOVE == FALSE);
    ASSUME(IsMoveHM(MOVE_DIVE));
    ClearBag();
    AddBagItem(ITEM_WAILMER_RAFT, 1);
    FlagClear(FLAG_RAFT_DIVE_KIT);
    EXPECT(CannotForgetMove(MOVE_DIVE));
    FlagSet(FLAG_RAFT_DIVE_KIT);
    EXPECT(!CannotForgetMove(MOVE_DIVE));
}

TEST("HM tools: the outfitter offers the dive kit from 8 badges to a raft without one")
{
    u32 badges = HM_TOOLS_DIVE_KIT_BADGES;
    bool32 raft = TRUE, kit = FALSE, expected = TRUE;
    PARAMETRIZE { }
    PARAMETRIZE { badges = HM_TOOLS_DIVE_KIT_BADGES - 1; expected = FALSE; }
    PARAMETRIZE { raft = FALSE; expected = FALSE; }
    PARAMETRIZE { kit = TRUE; expected = FALSE; }
    ClearBag();
    if (raft)
        AddBagItem(ITEM_WAILMER_RAFT, 1);
    if (kit)
        FlagSet(FLAG_RAFT_DIVE_KIT);
    else
        FlagClear(FLAG_RAFT_DIVE_KIT);
    EXPECT_EQ(HMToolShop_CanFitDiveKit(badges), expected);
}

TEST("HM tools: diving or surfacing is offered with the Mind Badge or the raft's dive kit")
{
    bool32 unlocked = FALSE, kit = FALSE;
    PARAMETRIZE { unlocked = FALSE; kit = FALSE; }
    PARAMETRIZE { unlocked = TRUE;  kit = FALSE; }
    PARAMETRIZE { unlocked = FALSE; kit = TRUE; }
    ClearBag();
    AddBagItem(ITEM_WAILMER_RAFT, 1);
    if (kit)
        FlagSet(FLAG_RAFT_DIVE_KIT);
    else
        FlagClear(FLAG_RAFT_DIVE_KIT);
    EXPECT_EQ(HMTools_CanTryDive(unlocked), unlocked || kit);
}

TEST("HM tools: a player who dove on the Wailmer Raft can always surface on it")
{
    ClearBag();
    FlagClear(FLAG_RAFT_DIVE_KIT);
    HMTools_OnDiveStart(0);
    EXPECT(!HMTools_CanTrySurface(FALSE));
    HMTools_OnDiveStart(HM_TOOLS_NO_MON);
    EXPECT(HMTools_CanTrySurface(FALSE));
}

TEST("HM tools: diving on the Wailmer Raft draws the player on it underwater")
{
    HMTools_OnDiveStart(HM_TOOLS_NO_MON);
    EXPECT(HMTools_IsDivingOnRaft());
    EXPECT_EQ(GetPlayerAvatarGraphicsIdByStateIdAndGender(PLAYER_AVATAR_STATE_UNDERWATER, MALE), OBJ_EVENT_GFX_BRENDAN_UNDERWATER_RAFT);
    EXPECT_EQ(GetPlayerAvatarGraphicsIdByStateIdAndGender(PLAYER_AVATAR_STATE_UNDERWATER, FEMALE), OBJ_EVENT_GFX_MAY_UNDERWATER_RAFT);
    EXPECT_EQ(GetPlayerAvatarGraphicsIdByStateIdAndGender(PLAYER_AVATAR_STATE_SURFING, MALE), OBJ_EVENT_GFX_BRENDAN_SURFING);
    EXPECT_EQ(GetPlayerAvatarGenderByGraphicsId(OBJ_EVENT_GFX_MAY_UNDERWATER_RAFT), FEMALE);
    HMTools_OnDiveStart(0);
    EXPECT(!HMTools_IsDivingOnRaft());
    EXPECT_EQ(GetPlayerAvatarGraphicsIdByStateIdAndGender(PLAYER_AVATAR_STATE_UNDERWATER, MALE), OBJ_EVENT_GFX_BRENDAN_UNDERWATER);
}

TEST("HM tools: items that no longer exist are thrown out of the bag")
{
    struct BagPocket *pocket = &gBagPockets[POCKET_KEY_ITEMS];
    ClearBag();
    AddBagItem(ITEM_WAILMER_RAFT, 1);
    BagPocket_SetSlotItemIdAndCount(pocket, 1, ITEMS_COUNT, 1);
    AddBagItem(ITEM_PICKAXE, 1);
    RemoveInvalidBagItems();
    EXPECT_EQ(BagPocket_GetSlotData(pocket, 0).itemId, ITEM_WAILMER_RAFT);
    EXPECT_EQ(BagPocket_GetSlotData(pocket, 1).itemId, ITEM_PICKAXE);
    EXPECT_EQ(BagPocket_GetSlotData(pocket, 2).itemId, ITEM_NONE);
}
