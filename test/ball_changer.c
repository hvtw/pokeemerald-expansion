#include "global.h"
#include "ball_changer.h"
#include "event_data.h"
#include "item.h"
#include "list_menu.h"
#include "malloc.h"
#include "new_game.h"
#include "script_menu.h"
#include "test/test.h"
#include "constants/items.h"
#include "constants/pokeball.h"

static void GiveMonInBall(enum PokeBall ball)
{
    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 20, 0, OTID_STRUCT_PLAYER_ID);
    SetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_POKEBALL, &ball);
    gSpecialVar_0x8004 = 0;
}

static void ClearOptions(void)
{
    while (!MultichoiceDynamic_StackEmpty())
        Free((void *)MultichoiceDynamic_PopElement()->name);
    MultichoiceDynamic_DestroyStack();
}

TEST("Ball changer: moves the Pokémon into the chosen ball and uses it up")
{
    ClearBag();
    AddBagItem(ITEM_ULTRA_BALL, 2);
    GiveMonInBall(BALL_POKE);
    BallChanger_CheckChosenMon();
    EXPECT_EQ(gSpecialVar_Result, BALL_CHANGER_OK);
    gSpecialVar_0x8005 = ITEM_ULTRA_BALL;
    BallChanger_Apply();
    EXPECT_EQ(GetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_POKEBALL), BALL_ULTRA);
    EXPECT_EQ(CountTotalItemQuantityInBag(ITEM_ULTRA_BALL), 1);
}

TEST("Ball changer: offers only the balls in the Bag, not its current one or a Cherish Ball")
{
    u32 i;
    bool32 hasGreat = FALSE;

    ClearBag();
    AddBagItem(ITEM_POKE_BALL, 5);
    AddBagItem(ITEM_GREAT_BALL, 1);
    AddBagItem(ITEM_CHERISH_BALL, 1);
    GiveMonInBall(BALL_POKE);
    BallChanger_PushBalls();
    EXPECT_EQ(gSpecialVar_Result, 1);
    for (i = 0; i < MultichoiceDynamic_StackSize(); i++)
    {
        u32 id = MultichoiceDynamic_PeekElementAt(i)->id;
        EXPECT_NE(id, ITEM_POKE_BALL);
        EXPECT_NE(id, ITEM_CHERISH_BALL);
        if (id == ITEM_GREAT_BALL)
            hasGreat = TRUE;
    }
    EXPECT(hasGreat);
    ClearOptions();
}

TEST("Ball changer: a Pokémon in a Cherish Ball stays in it")
{
    ClearBag();
    AddBagItem(ITEM_ULTRA_BALL, 1);
    GiveMonInBall(BALL_CHERISH);
    BallChanger_CheckChosenMon();
    EXPECT_EQ(gSpecialVar_Result, BALL_CHANGER_CHERISH);
}

TEST("Ball changer: can't put a Pokémon in a Cherish Ball, or use a ball the player doesn't have")
{
    ClearBag();
    AddBagItem(ITEM_CHERISH_BALL, 1);
    GiveMonInBall(BALL_POKE);
    gSpecialVar_0x8005 = ITEM_CHERISH_BALL;
    BallChanger_Apply();
    EXPECT_EQ(GetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_POKEBALL), BALL_POKE);
    gSpecialVar_0x8005 = ITEM_ULTRA_BALL;
    BallChanger_Apply();
    EXPECT_EQ(GetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_POKEBALL), BALL_POKE);
    EXPECT_EQ(CountTotalItemQuantityInBag(ITEM_CHERISH_BALL), 1);
}

TEST("Ball changer: won't move another trainer's Pokémon")
{
    enum PokeBall ball = BALL_POKE;
    u32 otherId = GetTrainerId(gSaveBlock2Ptr->playerTrainerId) + 1;

    ClearBag();
    AddBagItem(ITEM_ULTRA_BALL, 1);
    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 20, 0, OTID_STRUCT_PRESET(otherId));
    SetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_POKEBALL, &ball);
    gSpecialVar_0x8004 = 0;
    BallChanger_CheckChosenMon();
    EXPECT_EQ(gSpecialVar_Result, BALL_CHANGER_NOT_OWN);
}
