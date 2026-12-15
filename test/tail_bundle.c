#include "global.h"
#include "test/test.h"
#include "ability_slots.h"
#include "pokemon.h"
#include "tail_bundle.h"
#include "constants/pokeball.h"

// Hack: Tail Bundle. A Pokémon with it can hold up to three items at once.

TEST("Tail Bundle: Delibird has it")
{
    EXPECT(SpeciesHasAbility(SPECIES_DELIBIRD, ABILITY_TAIL_BUNDLE));
}

TEST("Tail Bundle: the 2nd and 3rd items are stored without changing other data")
{
    struct Pokemon mon;
    enum Item item2, item3;
    u32 mp = 0xABC, ball = BALL_ULTRA, exp, ppDownsHigh = 0xA;
    enum Move move3 = MOVE_THUNDERBOLT, move4 = MOVE_ICE_BEAM;

    PARAMETRIZE { item2 = ITEM_LEFTOVERS;   item3 = ITEM_QUICK_CLAW; }
    PARAMETRIZE { item2 = ITEMS_COUNT - 1;  item3 = ITEMS_COUNT - 1; }
    PARAMETRIZE { item2 = ITEM_NONE;        item3 = ITEM_SITRUS_BERRY; }

    CreateMon(&mon, SPECIES_DELIBIRD, 50, 0, OTID_STRUCT_PLAYER_ID);
    SetMonData(&mon, MON_DATA_MP, &mp);
    SetMonData(&mon, MON_DATA_POKEBALL, &ball);
    SetMonData(&mon, MON_DATA_MOVE3, &move3);
    SetMonData(&mon, MON_DATA_MOVE4, &move4);
    SetMonData(&mon, MON_DATA_PP_DOWNS_HIGH, &ppDownsHigh);
    exp = GetMonData(&mon, MON_DATA_EXP);

    SetMonHeldItemInSlot(&mon, 1, item2);
    SetMonHeldItemInSlot(&mon, 2, item3);
    EXPECT_EQ(GetMonHeldItemInSlot(&mon, 0), ITEM_NONE);
    EXPECT_EQ(GetMonHeldItemInSlot(&mon, 1), item2);
    EXPECT_EQ(GetMonHeldItemInSlot(&mon, 2), item3);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_MP), mp);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_POKEBALL), ball);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_MOVE3), move3);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_MOVE4), move4);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_PP_DOWNS_HIGH), ppDownsHigh);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_EXP), exp);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_SPECIES), SPECIES_DELIBIRD);
}

TEST("Tail Bundle: a Pokémon with it can hold three items, others one")
{
    struct Pokemon mon;
    CreateMon(&mon, SPECIES_DELIBIRD, 50, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(GetMonHeldItemCapacity(&mon), 3);
    CreateMon(&mon, SPECIES_WOBBUFFET, 50, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(GetMonHeldItemCapacity(&mon), 1);
}

TEST("Tail Bundle: compacting moves the items into the first slots")
{
    struct Pokemon mon;
    CreateMon(&mon, SPECIES_DELIBIRD, 50, 0, OTID_STRUCT_PLAYER_ID);
    SetMonHeldItemInSlot(&mon, 2, ITEM_LEFTOVERS);
    EXPECT_EQ(GetMonFirstFreeHeldItemSlot(&mon), 0);
    CompactMonHeldItems(&mon);
    EXPECT_EQ(GetMonHeldItemInSlot(&mon, 0), ITEM_LEFTOVERS);
    EXPECT_EQ(GetMonHeldItemInSlot(&mon, 1), ITEM_NONE);
    EXPECT_EQ(GetMonHeldItemInSlot(&mon, 2), ITEM_NONE);
    EXPECT_EQ(GetMonFirstFreeHeldItemSlot(&mon), 1);
    EXPECT_EQ(GetMonHeldItemCount(&mon), 1);
}
