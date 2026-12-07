#include "global.h"
#include "test/battle.h"

// Hack: matchups that follow the Pokémon Tracker's Gen III type chart instead of vanilla.

SINGLE_BATTLE_TEST("Type chart: tracker matchups are super effective")
{
    enum Move move;
    enum Species species;
    PARAMETRIZE { move = MOVE_THUNDER_SHOCK; species = SPECIES_REGISTEEL; } // Electric -> Steel
    PARAMETRIZE { move = MOVE_POISON_STING; species = SPECIES_LUVDISC; }    // Poison -> Water
    PARAMETRIZE { move = MOVE_CONFUSION; species = SPECIES_ZIGZAGOON; }     // Psychic -> Normal
    GIVEN {
        ASSUME(GetMoveType(MOVE_THUNDER_SHOCK) == TYPE_ELECTRIC);
        ASSUME(GetMoveType(MOVE_POISON_STING) == TYPE_POISON);
        ASSUME(GetMoveType(MOVE_CONFUSION) == TYPE_PSYCHIC);
        ASSUME(GetSpeciesType(SPECIES_REGISTEEL, 0) == TYPE_STEEL && GetSpeciesType(SPECIES_REGISTEEL, 1) == TYPE_STEEL);
        ASSUME(GetSpeciesType(SPECIES_LUVDISC, 0) == TYPE_WATER && GetSpeciesType(SPECIES_LUVDISC, 1) == TYPE_WATER);
        ASSUME(GetSpeciesType(SPECIES_ZIGZAGOON, 0) == TYPE_NORMAL && GetSpeciesType(SPECIES_ZIGZAGOON, 1) == TYPE_NORMAL);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(species);
    } WHEN {
        TURN { MOVE(player, move); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, player);
        MESSAGE("It's super effective!");
    }
}

SINGLE_BATTLE_TEST("Type chart: tracker matchups are not very effective")
{
    enum Move move;
    enum Species species;
    PARAMETRIZE { move = MOVE_WATER_GUN; species = SPECIES_SNORUNT; }       // Water -> Ice
    PARAMETRIZE { move = MOVE_THUNDER_SHOCK; species = SPECIES_NOSEPASS; }  // Electric -> Rock
    PARAMETRIZE { move = MOVE_ROCK_THROW; species = SPECIES_NOSEPASS; }     // Rock -> Rock
    PARAMETRIZE { move = MOVE_CONFUSION; species = SPECIES_NINCADA; }       // Psychic -> Bug (Nincada is Bug/Ground)
    PARAMETRIZE { move = MOVE_LICK; species = SPECIES_NINCADA; }            // Ghost -> Bug
    PARAMETRIZE { move = MOVE_BITE; species = SPECIES_NINCADA; }            // Dark -> Bug
    PARAMETRIZE { move = MOVE_BITE; species = SPECIES_REGISTEEL; }          // Dark -> Steel
    PARAMETRIZE { move = MOVE_FURY_CUTTER; species = SPECIES_NOSEPASS; }    // Bug -> Rock
    GIVEN {
        ASSUME(GetMoveType(MOVE_WATER_GUN) == TYPE_WATER);
        ASSUME(GetMoveType(MOVE_ROCK_THROW) == TYPE_ROCK);
        ASSUME(GetMoveType(MOVE_LICK) == TYPE_GHOST);
        ASSUME(GetMoveType(MOVE_BITE) == TYPE_DARK);
        ASSUME(GetMoveType(MOVE_FURY_CUTTER) == TYPE_BUG);
        ASSUME(GetSpeciesType(SPECIES_SNORUNT, 0) == TYPE_ICE && GetSpeciesType(SPECIES_SNORUNT, 1) == TYPE_ICE);
        ASSUME(GetSpeciesType(SPECIES_NOSEPASS, 0) == TYPE_ROCK && GetSpeciesType(SPECIES_NOSEPASS, 1) == TYPE_ROCK);
        ASSUME(GetSpeciesType(SPECIES_NINCADA, 0) == TYPE_BUG && GetSpeciesType(SPECIES_NINCADA, 1) == TYPE_GROUND);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(species);
    } WHEN {
        TURN { MOVE(player, move); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, player);
        MESSAGE("It's not very effective…");
    }
}

SINGLE_BATTLE_TEST("Type chart: Bug moves are neutral against Fairy")
{
    GIVEN {
        ASSUME(GetMoveType(MOVE_FURY_CUTTER) == TYPE_BUG);
        ASSUME(GetSpeciesType(SPECIES_CLEFAIRY, 0) == TYPE_FAIRY && GetSpeciesType(SPECIES_CLEFAIRY, 1) == TYPE_FAIRY);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_CLEFAIRY);
    } WHEN {
        TURN { MOVE(player, MOVE_FURY_CUTTER); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_FURY_CUTTER, player);
        NONE_OF {
            MESSAGE("It's not very effective…");
            MESSAGE("It's super effective!");
        }
    }
}
