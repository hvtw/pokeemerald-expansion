#include "global.h"
#include "mp.h"
#include "test/battle.h"

// MP system: Pokémon have one MP pool instead of per-move PP (see include/mp.h).

TEST("MP: Max MP is level x 10, plus 10% per MP Up")
{
    EXPECT_EQ(GetMaxMP(5, 0), 50);
    EXPECT_EQ(GetMaxMP(100, 0), 1000);
    EXPECT_EQ(GetMaxMP(100, 1), 1100);
    EXPECT_EQ(GetMaxMP(100, MAX_MP_UPS), 1500);
}

TEST("MP: Move costs are 35 minus the move's original PP, minimum 1")
{
    ASSUME(GetMovePP(MOVE_TACKLE) == 35);
    ASSUME(GetMovePP(MOVE_FLAMETHROWER) == 15);
    ASSUME(GetMovePP(MOVE_FIRE_BLAST) == 5);
    ASSUME(GetMovePP(MOVE_SCRATCH) == 35);
    EXPECT_EQ(GetMoveBaseMPCost(MOVE_TACKLE), 1);
    EXPECT_EQ(GetMoveBaseMPCost(MOVE_FLAMETHROWER), 20);
    EXPECT_EQ(GetMoveBaseMPCost(MOVE_FIRE_BLAST), 30);
    EXPECT_EQ(GetMoveBaseMPCost(MOVE_SCRATCH), 1);
}

TEST("MP: Very powerful moves have hand-set costs")
{
    EXPECT_EQ(GetMoveBaseMPCost(MOVE_HYPER_BEAM), 100);
    EXPECT_EQ(GetMoveBaseMPCost(MOVE_EXPLOSION), 100);
    EXPECT_EQ(GetMoveBaseMPCost(MOVE_SKY_ATTACK), 60);
}

TEST("MP: Struggle costs no MP")
{
    EXPECT_EQ(GetMoveBaseMPCost(MOVE_STRUGGLE), 0);
}

TEST("MP: Each PP Up on a move cuts its MP cost by 10%")
{
    ASSUME(GetMoveBaseMPCost(MOVE_FLAMETHROWER) == 20);
    EXPECT_EQ(GetMoveMPCost(MOVE_FLAMETHROWER, 0, 0), 20);
    EXPECT_EQ(GetMoveMPCost(MOVE_FLAMETHROWER, 1, 0), 18);
    EXPECT_EQ(GetMoveMPCost(MOVE_FLAMETHROWER, 3, 0), 14);
    // PP Ups on another slot don't affect this one.
    EXPECT_EQ(GetMoveMPCost(MOVE_FLAMETHROWER, 3 << 2, 0), 20);
    // Never cheaper than 1 MP.
    EXPECT_EQ(GetMoveMPCost(MOVE_TACKLE, 3, 0), 1);
}

SINGLE_BATTLE_TEST("MP: Using a move spends its MP cost")
{
    GIVEN {
        ASSUME(GetMoveBaseMPCost(MOVE_FLAMETHROWER) == 20);
        PLAYER(SPECIES_WOBBUFFET) { Level(50); MP(100); Moves(MOVE_FLAMETHROWER); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_FLAMETHROWER); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_FLAMETHROWER, player);
    } THEN {
        EXPECT_EQ(player->mp, 80);
    }
}

SINGLE_BATTLE_TEST("MP: Spent MP stays spent after the battle")
{
    GIVEN {
        ASSUME(GetMoveBaseMPCost(MOVE_FLAMETHROWER) == 20);
        PLAYER(SPECIES_WOBBUFFET) { Level(50); MP(100); Moves(MOVE_FLAMETHROWER); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_FLAMETHROWER); }
    } THEN {
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_MP), 80);
    }
}

SINGLE_BATTLE_TEST("MP: A Pokémon without enough MP for any of its moves uses Struggle")
{
    GIVEN {
        ASSUME(GetMoveBaseMPCost(MOVE_FLAMETHROWER) == 20);
        PLAYER(SPECIES_WOBBUFFET) { Level(50); MP(19); Moves(MOVE_FLAMETHROWER); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_FLAMETHROWER); }
    } SCENE {
        MESSAGE("Wobbuffet has no moves left that it can use!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_STRUGGLE, player);
    } THEN {
        EXPECT_EQ(player->mp, 19);
    }
}

SINGLE_BATTLE_TEST("MP: A Pokémon can still use the moves it can afford")
{
    GIVEN {
        ASSUME(GetMoveBaseMPCost(MOVE_FLAMETHROWER) == 20);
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
    EXPECT_EQ(GetMonData(&mon, MON_DATA_MP), 200);
}

TEST("MP: New Pokémon start with full MP")
{
    struct Pokemon mon;

    CreateMon(&mon, SPECIES_WOBBUFFET, 37, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_MP), 370);
}

SINGLE_BATTLE_TEST("MP: Moves that share a type with the user cost half MP, rounded down")
{
    enum Species species = SPECIES_NONE;
    enum Move move = MOVE_NONE;
    u32 cost = 0;
    PARAMETRIZE { species = SPECIES_WOBBUFFET; move = MOVE_FLAMETHROWER; cost = 20; } // Not STAB.
    PARAMETRIZE { species = SPECIES_CHARMANDER; move = MOVE_FLAMETHROWER; cost = 10; }
    PARAMETRIZE { species = SPECIES_WOBBUFFET; move = MOVE_PSYCHIC; cost = 12; }     // 25 / 2.
    PARAMETRIZE { species = SPECIES_WOBBUFFET; move = MOVE_TACKLE; cost = 1; }
    PARAMETRIZE { species = SPECIES_ZIGZAGOON; move = MOVE_TACKLE; cost = 0; }      // 1 / 2.
    GIVEN {
        ASSUME(GetMoveBaseMPCost(MOVE_FLAMETHROWER) == 20);
        ASSUME(GetMoveBaseMPCost(MOVE_PSYCHIC) == 25);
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

TEST("MP: The summary screen's MP cost includes the STAB discount")
{
    EXPECT_EQ(GetMonMoveMPCost(SPECIES_CHARMANDER, MOVE_FLAMETHROWER, 0, 0), 10);
    EXPECT_EQ(GetMonMoveMPCost(SPECIES_WOBBUFFET, MOVE_FLAMETHROWER, 0, 0), 20);
}
