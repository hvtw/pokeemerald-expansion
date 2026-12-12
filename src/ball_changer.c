#include "global.h"
#include "ball_changer.h"
#include "event_data.h"
#include "item.h"
#include "list_menu.h"
#include "malloc.h"
#include "pokeball.h"
#include "pokemon.h"
#include "script_menu.h"
#include "string_util.h"
#include "constants/items.h"
#include "constants/pokeball.h"

// Hack: the girl in Lilycove House 2 moves a party Pokémon into another Poké Ball
// from the player's Bag, using it up. Cherish Balls are special: a Pokémon in one
// stays in it, and no Pokémon can be put in one. Neither can Strange Balls. Only
// the player's own Pokémon can be moved, not ones from another trainer (traded or
// event Pokémon: a different Trainer ID or OT name).

static enum Item BallIdToItemId(enum PokeBall ball)
{
    if (ball >= POKEBALL_COUNT)
        ball = BALL_POKE;
    return gPokeBalls[ball].itemId;
}

static bool32 CanBeChangedTo(enum Item item)
{
    return item >= ITEM_POKE_BALL && item <= ITEM_BEAST_BALL;
}

// VAR_0x8004: the chosen party slot. VAR_RESULT: a BALL_CHANGER_* result.
// STR_VAR_1: the Pokémon's nickname; STR_VAR_2: its current Poké Ball.
void BallChanger_CheckChosenMon(void)
{
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][gSpecialVar_0x8004];
    enum PokeBall ball = GetMonData(mon, MON_DATA_POKEBALL);

    GetMonData(mon, MON_DATA_NICKNAME, gStringVar1);
    StringGet_Nickname(gStringVar1);
    CopyItemName(BallIdToItemId(ball), gStringVar2);
    if (GetMonData(mon, MON_DATA_IS_EGG))
        gSpecialVar_Result = BALL_CHANGER_EGG;
    else if (ball == BALL_CHERISH)
        gSpecialVar_Result = BALL_CHANGER_CHERISH;
    else if (IsTradedMon(mon))
        gSpecialVar_Result = BALL_CHANGER_NOT_OWN;
    else
        gSpecialVar_Result = BALL_CHANGER_OK;
}

// Lists the Poké Balls in the Bag the chosen Pokémon (VAR_0x8004) could move into,
// for dynmultistack (each option's id is the ball's item). VAR_RESULT: how many.
void BallChanger_PushBalls(void)
{
    enum Item current = BallIdToItemId(GetMonData(&gParties[B_TRAINER_PLAYER][gSpecialVar_0x8004], MON_DATA_POKEBALL));
    enum Item item;
    u32 count = 0;

    for (item = ITEM_POKE_BALL; item <= ITEM_BEAST_BALL; item++)
    {
        struct ListMenuItem option;
        u8 *name;

        if (item == current || !CanBeChangedTo(item) || !CheckBagHasItem(item, 1))
            continue;
        // The menu frees the names when it closes.
        name = Alloc(ITEM_NAME_LENGTH + 1);
        CopyItemName(item, name);
        option.name = name;
        option.id = item;
        MultichoiceDynamic_PushElement(option);
        count++;
    }
    gSpecialVar_Result = count;
}

// VAR_0x8004: the party slot; VAR_0x8005: the new ball's item, taken from the Bag.
// STR_VAR_2: the new ball's name.
void BallChanger_Apply(void)
{
    enum Item item = gSpecialVar_0x8005;
    enum PokeBall ball = ItemIdToBallId(item);

    if (!CanBeChangedTo(item) || !CheckBagHasItem(item, 1))
        return;
    SetMonData(&gParties[B_TRAINER_PLAYER][gSpecialVar_0x8004], MON_DATA_POKEBALL, &ball);
    RemoveBagItem(item, 1);
    CopyItemName(item, gStringVar2);
}
