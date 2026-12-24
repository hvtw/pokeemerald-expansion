#include "global.h"
#include "mp.h"
#include "test/battle.h"

// MP system: the Leppa Berry restores MP instead of a move's PP.

ASSUMPTIONS
{
    ASSUME(gItemsInfo[ITEM_LEPPA_BERRY].holdEffect == HOLD_EFFECT_RESTORE_PP);
}

SINGLE_BATTLE_TEST("Leppa Berry is eaten on switch-in if MP is at half or lower")
{
    u32 mp;
    PARAMETRIZE { mp = 500; } // Level 50, fully evolved: 1000 max MP.
    PARAMETRIZE { mp = 600; }

    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Level(50); MP(mp); Item(ITEM_LEPPA_BERRY); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { }
    } SCENE {
        if (mp == 500) {
            ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_BERRY, player);
            MESSAGE("Wobbuffet restored its MP using its Leppa Berry!");
        } else {
            NOT ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_HELD_ITEM_BERRY, player);
        }
    } THEN {
        EXPECT_EQ(player->item, mp == 500 ? ITEM_NONE : ITEM_LEPPA_BERRY);
        EXPECT_EQ(player->mp, (mp == 500 ? 500 + LEPPA_BERRY_MP_RESTORE : 600) - GetMoveBaseMPCost(MOVE_CELEBRATE));
    }
}

SINGLE_BATTLE_TEST("Leppa Berry is eaten right after a move brings MP to half or lower")
{
    GIVEN {
        ASSUME(GetMoveBaseMPCost(MOVE_FLAMETHROWER) == 55);
        PLAYER(SPECIES_WOBBUFFET) { Level(50); MP(540); Item(ITEM_LEPPA_BERRY); Moves(MOVE_FLAMETHROWER); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_FLAMETHROWER); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_FLAMETHROWER, player);
        MESSAGE("Wobbuffet restored its MP using its Leppa Berry!");
    } THEN {
        EXPECT_EQ(player->item, ITEM_NONE);
        EXPECT_EQ(player->mp, 540 - 55 + LEPPA_BERRY_MP_RESTORE);
        EXPECT_EQ(GetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_MP), player->mp);
    }
}

SINGLE_BATTLE_TEST("Leppa Berry doesn't restore more than max MP")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Level(5); MP(50); Item(ITEM_LEPPA_BERRY); Moves(MOVE_CELEBRATE); } // 100 max MP.
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_CELEBRATE); MOVE(player, MOVE_CELEBRATE); }
    } SCENE {
        MESSAGE("Wobbuffet restored its MP using its Leppa Berry!");
    } THEN {
        EXPECT_EQ(player->mp, 100 - GetMoveBaseMPCost(MOVE_CELEBRATE));
    }
}

SINGLE_BATTLE_TEST("Leppa Berry thrown with Fling restores the target's MP above half too")
{
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_FLING) == EFFECT_FLING);
        PLAYER(SPECIES_WOBBUFFET) { Item(ITEM_LEPPA_BERRY); Moves(MOVE_FLING); }
        OPPONENT(SPECIES_WOBBUFFET) { Level(50); MP(800); Moves(MOVE_CELEBRATE); }
    } WHEN {
        TURN { MOVE(player, MOVE_FLING); MOVE(opponent, MOVE_CELEBRATE); }
    } SCENE {
        MESSAGE("The opposing Wobbuffet restored its MP using its Leppa Berry!");
    } THEN {
        EXPECT_EQ(opponent->mp, 800 + LEPPA_BERRY_MP_RESTORE - GetMoveBaseMPCost(MOVE_CELEBRATE));
    }
}

SINGLE_BATTLE_TEST("Leppa Berry can be used from the Bag in battle and restores MP")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Level(50); MP(100); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { USE_ITEM(player, ITEM_LEPPA_BERRY, partyIndex: 0); }
    } SCENE {
        MESSAGE("Wobbuffet's MP was restored!");
    } THEN {
        EXPECT_EQ(player->mp, 100 + LEPPA_BERRY_MP_RESTORE);
    }
}

TEST("Leppa Berry used outside battle restores MP, up to the Pokémon's max")
{
    struct Pokemon mon;
    u32 mp = 10;

    CreateMon(&mon, SPECIES_WOBBUFFET, 10, 0, OTID_STRUCT_PLAYER_ID); // 200 max MP.
    SetMonData(&mon, MON_DATA_MP, &mp);
    EXPECT_EQ(ExecuteTableBasedItemEffect(&mon, ITEM_LEPPA_BERRY, 0, 0), FALSE); // FALSE = it worked.
    EXPECT_EQ(GetMonData(&mon, MON_DATA_MP), 10 + LEPPA_BERRY_MP_RESTORE);
    EXPECT_EQ(ExecuteTableBasedItemEffect(&mon, ITEM_LEPPA_BERRY, 0, 0), FALSE);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_MP), 200);
    EXPECT_EQ(ExecuteTableBasedItemEffect(&mon, ITEM_LEPPA_BERRY, 0, 0), TRUE); // Already full.
}
