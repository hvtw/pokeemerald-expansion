#include "global.h"
#include "event_data.h"
#include "mp.h"
#include "test/battle.h"

// MP system: Pokémon have one MP pool instead of per-move PP (see include/mp.h).

TEST("MP: Max MP is level x 20 fully evolved, x 15 with one evolution left, x 10 with two left")
{
    EXPECT_EQ(GetMaxMP(SPECIES_BULBASAUR, 10, 0), 100);
    EXPECT_EQ(GetMaxMP(SPECIES_IVYSAUR, 10, 0), 150);
    EXPECT_EQ(GetMaxMP(SPECIES_VENUSAUR, 10, 0), 200);
    EXPECT_EQ(GetMaxMP(SPECIES_EKANS, 10, 0), 150);
    EXPECT_EQ(GetMaxMP(SPECIES_ARBOK, 10, 0), 200);
    EXPECT_EQ(GetMaxMP(SPECIES_TAUROS, 10, 0), 200); // Never evolves.
    EXPECT_EQ(GetMaxMP(SPECIES_PICHU, 10, 0), 100);
}

TEST("MP: MP Ups raise max MP by 10% of the base each, up to 50%")
{
    EXPECT_EQ(GetMaxMP(SPECIES_VENUSAUR, 100, 0), 2000);
    EXPECT_EQ(GetMaxMP(SPECIES_VENUSAUR, 100, 1), 2200);
    EXPECT_EQ(GetMaxMP(SPECIES_VENUSAUR, 100, MAX_MP_UPS), 3000);
}

TEST("MP: A Pokémon can store more than 2047 MP")
{
    struct Pokemon mon;
    u32 mp = 3000;
    CreateMon(&mon, SPECIES_VENUSAUR, 100, 0, OTID_STRUCT_PLAYER_ID);
    SetMonData(&mon, MON_DATA_MP, &mp);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_MP), 3000);
}

TEST("MP: Gen I-III moves cost what the Pokémon Tracker sets")
{
    EXPECT_EQ(GetMoveBaseMPCost(MOVE_TACKLE), 1);
    EXPECT_EQ(GetMoveBaseMPCost(MOVE_SCRATCH), 1);
    EXPECT_EQ(GetMoveBaseMPCost(MOVE_FLAMETHROWER), 80);
    EXPECT_EQ(GetMoveBaseMPCost(MOVE_FIRE_BLAST), 100);
    EXPECT_EQ(GetMoveBaseMPCost(MOVE_HYPER_BEAM), 150);
    EXPECT_EQ(GetMoveBaseMPCost(MOVE_EXPLOSION), 200);
}

TEST("MP: Moves without a set cost cost 35 minus their original PP, minimum 1")
{
    ASSUME(gMovesInfo[MOVE_FLARE_BLITZ].mpCost == 0);
    ASSUME(GetMovePP(MOVE_FLARE_BLITZ) == 15);
    ASSUME(gMovesInfo[MOVE_BULLET_PUNCH].mpCost == 0);
    ASSUME(GetMovePP(MOVE_BULLET_PUNCH) == 30);
    EXPECT_EQ(GetMoveBaseMPCost(MOVE_FLARE_BLITZ), 20);
    EXPECT_EQ(GetMoveBaseMPCost(MOVE_BULLET_PUNCH), 5);
}

TEST("MP: Struggle costs no MP")
{
    EXPECT_EQ(GetMoveBaseMPCost(MOVE_STRUGGLE), 0);
}

TEST("MP: Each PP Down on a move cuts its MP cost by 10%, up to 50%")
{
    ASSUME(GetMoveBaseMPCost(MOVE_FLAMETHROWER) == 80);
    EXPECT_EQ(GetMoveMPCost(MOVE_FLAMETHROWER, 0), 80);
    EXPECT_EQ(GetMoveMPCost(MOVE_FLAMETHROWER, 1), 72);
    EXPECT_EQ(GetMoveMPCost(MOVE_FLAMETHROWER, 3), 56);
    EXPECT_EQ(GetMoveMPCost(MOVE_FLAMETHROWER, MAX_PP_DOWNS), 40);
    EXPECT_EQ(GetMoveMPCost(MOVE_FLAMETHROWER, MAX_PP_DOWNS + 2), 40);
    // Never cheaper than 1 MP.
    EXPECT_EQ(GetMoveMPCost(MOVE_TACKLE, MAX_PP_DOWNS), 1);
}

TEST("MP: PP Down counts up to 5 are stored per move and follow their move")
{
    struct Pokemon mon;
    CreateMon(&mon, SPECIES_WOBBUFFET, 50, 0, OTID_STRUCT_PLAYER_ID);
    SetBoxMonMovePPDowns(&mon.box, 0, 5);
    SetBoxMonMovePPDowns(&mon.box, 1, 2);
    SetBoxMonMovePPDowns(&mon.box, 3, 4);
    EXPECT_EQ(GetBoxMonMovePPDowns(&mon.box, 0), 5);
    EXPECT_EQ(GetBoxMonMovePPDowns(&mon.box, 1), 2);
    EXPECT_EQ(GetBoxMonMovePPDowns(&mon.box, 2), 0);
    EXPECT_EQ(GetBoxMonMovePPDowns(&mon.box, 3), 4);
    // Forgetting a move clears its PP Downs.
    RemoveMonPPBonus(&mon, 0);
    EXPECT_EQ(GetBoxMonMovePPDowns(&mon.box, 0), 0);
    EXPECT_EQ(GetBoxMonMovePPDowns(&mon.box, 3), 4);
    // When the first move is deleted the others move up a slot, PP Downs included.
    DeleteFirstMoveAndGiveMoveToMon(&mon, MOVE_TACKLE);
    EXPECT_EQ(GetBoxMonMovePPDowns(&mon.box, 0), 2);
    EXPECT_EQ(GetBoxMonMovePPDowns(&mon.box, 2), 4);
    EXPECT_EQ(GetBoxMonMovePPDowns(&mon.box, 3), 0);
}

TEST("MP: Ether restores 25% of max MP and Max Ether restores all of it")
{
    struct Pokemon mon;
    const enum Item items[] = {ITEM_ETHER, ITEM_MAX_ETHER};
    const u32 expected[] = {100 + 125, 500};
    for (u32 j = 0; j < ARRAY_COUNT(items); j++)
    {
        u32 mp = 100;
        CreateMon(&mon, SPECIES_BULBASAUR, 50, 0, OTID_STRUCT_PLAYER_ID);
        ASSUME(GetMonMaxMP(&mon) == 500);
        SetMonData(&mon, MON_DATA_MP, &mp);
        EXPECT_EQ(ExecuteTableBasedItemEffect(&mon, items[j], 0, 0), FALSE); // FALSE = the item was used.
        EXPECT_EQ(GetMonData(&mon, MON_DATA_MP), expected[j]);
        // Does nothing at full MP.
        if (expected[j] == 500)
            EXPECT_EQ(ExecuteTableBasedItemEffect(&mon, items[j], 0, 0), TRUE);
    }
}

TEST("MP: Ether doesn't restore more than max MP")
{
    struct Pokemon mon;
    u32 mp = 490;
    CreateMon(&mon, SPECIES_BULBASAUR, 50, 0, OTID_STRUCT_PLAYER_ID);
    SetMonData(&mon, MON_DATA_MP, &mp);
    EXPECT_EQ(ExecuteTableBasedItemEffect(&mon, ITEM_ETHER, 0, 0), FALSE);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_MP), 500);
}

TEST("MP: MP Up raises max MP by 10% up to 5 times, and current MP with it")
{
    struct Pokemon mon;
    u32 mp = 200;
    CreateMon(&mon, SPECIES_BULBASAUR, 50, 0, OTID_STRUCT_PLAYER_ID);
    SetMonData(&mon, MON_DATA_MP, &mp);
    EXPECT_EQ(ExecuteTableBasedItemEffect(&mon, ITEM_ELIXIR, 0, 0), FALSE);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_MP_UPS), 1);
    EXPECT_EQ(GetMonMaxMP(&mon), 550);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_MP), 250);
    for (u32 i = 1; i < MAX_MP_UPS; i++)
        EXPECT_EQ(ExecuteTableBasedItemEffect(&mon, ITEM_ELIXIR, 0, 0), FALSE);
    EXPECT_EQ(GetMonMaxMP(&mon), 750);
    EXPECT_EQ(ExecuteTableBasedItemEffect(&mon, ITEM_ELIXIR, 0, 0), TRUE);
    EXPECT_EQ(GetMonMaxMP(&mon), 750);
}

TEST("MP: MP Max raises max MP by the full 50% at once")
{
    struct Pokemon mon;
    u32 mpUps = 2;
    CreateMon(&mon, SPECIES_BULBASAUR, 50, 0, OTID_STRUCT_PLAYER_ID);
    SetMonData(&mon, MON_DATA_MP_UPS, &mpUps);
    EXPECT_EQ(ExecuteTableBasedItemEffect(&mon, ITEM_MAX_ELIXIR, 0, 0), FALSE);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_MP_UPS), MAX_MP_UPS);
    EXPECT_EQ(GetMonMaxMP(&mon), 750);
    EXPECT_EQ(ExecuteTableBasedItemEffect(&mon, ITEM_MAX_ELIXIR, 0, 0), TRUE);
}

TEST("MP: PP Down lowers one move's cost by 10% up to 5 times; PP Min goes straight to 50%")
{
    struct Pokemon mon;
    enum Move moves[MAX_MON_MOVES] = {MOVE_FLAMETHROWER, MOVE_FIRE_BLAST, MOVE_TACKLE, MOVE_NONE};
    ASSUME(GetMoveBaseMPCost(MOVE_FLAMETHROWER) == 80);
    ASSUME(GetMoveBaseMPCost(MOVE_TACKLE) == 1);
    CreateMon(&mon, SPECIES_WOBBUFFET, 50, 0, OTID_STRUCT_PLAYER_ID);
    for (u32 i = 0; i < MAX_MON_MOVES; i++)
        SetMonData(&mon, MON_DATA_MOVE1 + i, &moves[i]);

    for (u32 i = 0; i < MAX_PP_DOWNS; i++)
        EXPECT_EQ(ExecuteTableBasedItemEffect(&mon, ITEM_PP_UP, 0, 0), FALSE);
    EXPECT_EQ(GetBoxMonMovePPDowns(&mon.box, 0), MAX_PP_DOWNS);
    EXPECT_EQ(GetMoveMPCost(MOVE_FLAMETHROWER, GetBoxMonMovePPDowns(&mon.box, 0)), 40);
    EXPECT_EQ(ExecuteTableBasedItemEffect(&mon, ITEM_PP_UP, 0, 0), TRUE);
    EXPECT_EQ(GetBoxMonMovePPDowns(&mon.box, 1), 0);

    EXPECT_EQ(ExecuteTableBasedItemEffect(&mon, ITEM_PP_MAX, 0, 1), FALSE);
    EXPECT_EQ(GetBoxMonMovePPDowns(&mon.box, 1), MAX_PP_DOWNS);
    EXPECT_EQ(ExecuteTableBasedItemEffect(&mon, ITEM_PP_MAX, 0, 1), TRUE);

    // A move that costs 1 MP can't get cheaper, and an empty slot can't be lowered.
    EXPECT_EQ(ExecuteTableBasedItemEffect(&mon, ITEM_PP_UP, 0, 2), TRUE);
    EXPECT_EQ(ExecuteTableBasedItemEffect(&mon, ITEM_PP_MAX, 0, 3), TRUE);
}

TEST("MP: PP Downs stack with the STAB discount")
{
    ASSUME(GetMoveBaseMPCost(MOVE_FLAMETHROWER) == 80);
    EXPECT_EQ(GetMonMoveMPCost(SPECIES_CHARMANDER, MOVE_FLAMETHROWER, MAX_PP_DOWNS), 20);
    EXPECT_EQ(GetMonMoveMPCost(SPECIES_WOBBUFFET, MOVE_FLAMETHROWER, MAX_PP_DOWNS), 40);
}

SINGLE_BATTLE_TEST("MP: Ether can be used in battle and restores MP")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Level(50); MP(100); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { USE_ITEM(player, ITEM_ETHER, partyIndex: 0); }
    } SCENE {
        MESSAGE("Wobbuffet's MP was restored!");
    } THEN {
        EXPECT_EQ(player->mp, 100 + 250); // 25% of 1000 (level 50, fully evolved).
    }
}

SINGLE_BATTLE_TEST("MP: Using a move spends its MP cost")
{
    GIVEN {
        ASSUME(GetMoveBaseMPCost(MOVE_FLAMETHROWER) == 80);
        PLAYER(SPECIES_WOBBUFFET) { Level(50); MP(100); Moves(MOVE_FLAMETHROWER); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_FLAMETHROWER); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_FLAMETHROWER, player);
    } THEN {
        EXPECT_EQ(player->mp, 20);
    }
}

SINGLE_BATTLE_TEST("MP: Spent MP stays spent after the battle")
{
    GIVEN {
        ASSUME(GetMoveBaseMPCost(MOVE_FLAMETHROWER) == 80);
        PLAYER(SPECIES_WOBBUFFET) { Level(50); MP(100); Moves(MOVE_FLAMETHROWER); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_FLAMETHROWER); }
    } THEN {
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_MP), 20);
    }
}

SINGLE_BATTLE_TEST("MP: A Pokémon without enough MP for any of its moves uses Struggle")
{
    GIVEN {
        ASSUME(GetMoveBaseMPCost(MOVE_FLAMETHROWER) == 80);
        PLAYER(SPECIES_WOBBUFFET) { Level(50); MP(79); Moves(MOVE_FLAMETHROWER); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_FLAMETHROWER); }
    } SCENE {
        MESSAGE("Wobbuffet has no moves left that it can use!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_STRUGGLE, player);
    } THEN {
        EXPECT_EQ(player->mp, 79);
    }
}

SINGLE_BATTLE_TEST("MP: A Pokémon can still use the moves it can afford")
{
    GIVEN {
        ASSUME(GetMoveBaseMPCost(MOVE_FLAMETHROWER) == 80);
        ASSUME(GetMoveBaseMPCost(MOVE_TACKLE) == 1);
        PLAYER(SPECIES_WOBBUFFET) { Level(50); MP(5); Moves(MOVE_FLAMETHROWER, MOVE_TACKLE); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
    } THEN {
        EXPECT_EQ(player->mp, 4);
    }
}

SINGLE_BATTLE_TEST("MP: A move called by another move only costs the calling move's MP")
{
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_METRONOME) == EFFECT_METRONOME);
        PLAYER(SPECIES_WOBBUFFET) { Level(50); MP(100); Moves(MOVE_METRONOME); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_METRONOME, WITH_RNG(RNG_METRONOME, MOVE_FLAMETHROWER)); }
    } THEN {
        EXPECT_EQ(player->mp, 100 - GetMoveBaseMPCost(MOVE_METRONOME));
    }
}

TEST("MP: Restoring PP refills MP")
{
    struct Pokemon mon;
    u32 mp = 0;

    CreateMon(&mon, SPECIES_WOBBUFFET, 20, 0, OTID_STRUCT_PLAYER_ID);
    SetMonData(&mon, MON_DATA_MP, &mp);
    MonRestorePP(&mon);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_MP), 400); // Level 20, fully evolved.
}

TEST("MP: New Pokémon start with full MP")
{
    struct Pokemon mon;

    CreateMon(&mon, SPECIES_WOBBUFFET, 37, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_MP), 740); // Level 37, fully evolved.
}

SINGLE_BATTLE_TEST("MP: Moves that share a type with the user cost half MP, rounded down")
{
    enum Species species = SPECIES_NONE;
    enum Move move = MOVE_NONE;
    u32 cost = 0;
    PARAMETRIZE { species = SPECIES_WOBBUFFET; move = MOVE_FLAMETHROWER; cost = 80; } // Not STAB.
    PARAMETRIZE { species = SPECIES_CHARMANDER; move = MOVE_FLAMETHROWER; cost = 40; }
    PARAMETRIZE { species = SPECIES_WOBBUFFET; move = MOVE_PSYCHIC; cost = 40; }
    PARAMETRIZE { species = SPECIES_WOBBUFFET; move = MOVE_TACKLE; cost = 1; }
    PARAMETRIZE { species = SPECIES_ZIGZAGOON; move = MOVE_TACKLE; cost = 0; }      // 1 / 2.
    GIVEN {
        ASSUME(GetMoveBaseMPCost(MOVE_FLAMETHROWER) == 80);
        ASSUME(GetMoveBaseMPCost(MOVE_PSYCHIC) == 80);
        ASSUME(GetMoveBaseMPCost(MOVE_TACKLE) == 1);
        ASSUME(GetSpeciesType(SPECIES_WOBBUFFET, 0) == TYPE_PSYCHIC && GetSpeciesType(SPECIES_WOBBUFFET, 1) == TYPE_PSYCHIC);
        ASSUME(GetSpeciesType(SPECIES_CHARMANDER, 0) == TYPE_FIRE);
        ASSUME(GetSpeciesType(SPECIES_ZIGZAGOON, 0) == TYPE_NORMAL);
        PLAYER(species) { Level(50); MP(100); Moves(move); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, move); }
    } THEN {
        EXPECT_EQ(player->mp, 100 - cost);
    }
}

TEST("MP: GetMonMoveMPCost includes the STAB discount")
{
    EXPECT_EQ(GetMonMoveMPCost(SPECIES_CHARMANDER, MOVE_FLAMETHROWER, 0), 40);
    EXPECT_EQ(GetMonMoveMPCost(SPECIES_WOBBUFFET, MOVE_FLAMETHROWER, 0), 80);
}

TEST("MP: Evolving raises max MP and current MP by the same amount")
{
    struct Pokemon mon;
    u32 mp = 50, oldMaxMP;
    enum Species species = SPECIES_IVYSAUR;
    CreateMon(&mon, SPECIES_BULBASAUR, 20, 0, OTID_STRUCT_PLAYER_ID);
    SetMonData(&mon, MON_DATA_MP, &mp);
    oldMaxMP = GetMonMaxMP(&mon);
    EXPECT_EQ(oldMaxMP, 200);
    SetMonData(&mon, MON_DATA_SPECIES, &species);
    CalculateMonStats(&mon);
    RaiseMPAfterEvolution(&mon, oldMaxMP);
    EXPECT_EQ(GetMonMaxMP(&mon), 300);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_MP), 150);
}

TEST("MP: Walking only restores MP up to half of max MP")
{
    // Below half: regains MP up to half. At half: no more. Above half (after a Pokémon Center): stays.
    const u32 starts[] = {98, 100, 150};
    for (u32 j = 0; j < ARRAY_COUNT(starts); j++)
    {
        u32 mp = starts[j];
        ZeroPlayerPartyMons();
        CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_BULBASAUR, 20, 0, OTID_STRUCT_PLAYER_ID);
        ASSUME(GetMonMaxMP(&gParties[B_TRAINER_PLAYER][0]) == 200);
        SetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_MP, &mp);
        VarSet(VAR_MP_STEP_COUNTER, 0);
        for (u32 k = 0; k < MP_STEP_REGEN_STEPS * 5; k++)
            RestorePartyMPOnStep();
        mp = GetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_MP);
        EXPECT_EQ(mp, starts[j] < 100 ? 100 : starts[j]);
    }
}
