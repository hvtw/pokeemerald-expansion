#include "global.h"
#include "test/battle.h"

// Hack: Drowsy is a new major status. A drowsy Pokémon has a 25% chance to
// nod off and lose its turn, and critical hits against it are one stage more likely.

SINGLE_BATTLE_TEST("Drowsy: Hypnosis makes the target drowsy instead of putting it to sleep")
{
    GIVEN {
        ASSUME(GetMoveNonVolatileStatus(MOVE_HYPNOSIS) == MOVE_EFFECT_DROWSY);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(player, MOVE_HYPNOSIS, hit: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_HYPNOSIS, player);
        MESSAGE("The opposing Wobbuffet became drowsy!");
    } THEN {
        EXPECT(opponent->status1 & STATUS1_DROWSY);
        EXPECT(!(opponent->status1 & STATUS1_SLEEP));
    }
}

SINGLE_BATTLE_TEST("Drowsy: a drowsy Pokémon nods off and can't move 25% of the time")
{
    PASSES_RANDOMLY(25, 100, RNG_DROWSY);
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Status1(STATUS1_DROWSY); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
    } SCENE {
        MESSAGE("Wobbuffet nodded off and couldn't move!");
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
    }
}

SINGLE_BATTLE_TEST("Drowsy: Insomnia prevents drowsiness")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_INSOMNIA); }
    } WHEN {
        TURN { MOVE(player, MOVE_HYPNOSIS, hit: TRUE); }
    } SCENE {
        ABILITY_POPUP(opponent, ABILITY_INSOMNIA);
    } THEN {
        EXPECT(!(opponent->status1 & STATUS1_DROWSY));
    }
}

SINGLE_BATTLE_TEST("Drowsy: a Chesto Berry cures drowsiness")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); Item(ITEM_CHESTO_BERRY); }
    } WHEN {
        TURN { MOVE(player, MOVE_HYPNOSIS, hit: TRUE); }
    } SCENE {
        MESSAGE("The opposing Wobbuffet became drowsy!");
        MESSAGE("The opposing Wobbuffet's Chesto Berry cured its drowsiness!");
    } THEN {
        EXPECT(!(opponent->status1 & STATUS1_DROWSY));
    }
}

SINGLE_BATTLE_TEST("Frostbite: Ice Beam causes frostbite instead of freezing")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(player, MOVE_ICE_BEAM, WITH_RNG(RNG_SECONDARY_EFFECT, TRUE)); }
    } SCENE {
        MESSAGE("The opposing Wobbuffet got frostbite!");
    } THEN {
        EXPECT(opponent->status1 & STATUS1_FROSTBITE);
    }
}

SINGLE_BATTLE_TEST("Frostbite: harsh sunlight prevents frostbite")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); Speed(1); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); Speed(100); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SUNNY_DAY); MOVE(player, MOVE_ICE_BEAM, WITH_RNG(RNG_SECONDARY_EFFECT, TRUE)); }
    } THEN {
        EXPECT(!(opponent->status1 & STATUS1_FROSTBITE));
    }
}
