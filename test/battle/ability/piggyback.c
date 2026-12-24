#include "global.h"
#include "test/battle.h"

DOUBLE_BATTLE_TEST("Piggyback protects the Pokémon's ally from Ground-type moves, but not the foes")
{
    GIVEN {
        ASSUME(GetMoveType(MOVE_EARTHQUAKE) == TYPE_GROUND);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_PIGGYBACK); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT) { Ability(ABILITY_SHADOW_TAG); } // Without Telepathy, which would keep its ally's Earthquake from hitting it.
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_EARTHQUAKE); }
    } SCENE {
        ABILITY_POPUP(playerLeft, ABILITY_PIGGYBACK);
        MESSAGE("It doesn't affect Wynaut…");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_EARTHQUAKE, opponentLeft);
        HP_BAR(playerLeft);
        NOT HP_BAR(playerRight);
    } THEN {
        EXPECT_LT(playerLeft->hp, playerLeft->maxHP);
        EXPECT_EQ(playerRight->hp, playerRight->maxHP);
        EXPECT_LT(opponentRight->hp, opponentRight->maxHP);
    }
}

DOUBLE_BATTLE_TEST("Piggyback keeps the Pokémon's ally from being slowed by Watery Terrain")
{
    enum Ability ability;
    PARAMETRIZE { ability = ABILITY_PIGGYBACK; }
    PARAMETRIZE { ability = ABILITY_TELEPATHY; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ability); Speed(5); }
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_MAGIKARP) { Ability(ABILITY_RATTLED); Speed(60); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(1); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_WATERY_TERRAIN); }
        TURN { MOVE(playerRight, MOVE_CELEBRATE); MOVE(opponentLeft, MOVE_SPLASH); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_WATERY_TERRAIN, playerLeft);
        if (ability == ABILITY_PIGGYBACK)
        {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_CELEBRATE, playerRight);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_SPLASH, opponentLeft);
        }
        else
        {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_SPLASH, opponentLeft);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_CELEBRATE, playerRight);
        }
    }
}

DOUBLE_BATTLE_TEST("Piggyback keeps an ally that switches in from being hurt by Spikes")
{
    enum Ability ability;
    PARAMETRIZE { ability = ABILITY_PIGGYBACK; }
    PARAMETRIZE { ability = ABILITY_TELEPATHY; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ability); }
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_SPIKES); }
        TURN { SWITCH(playerRight, 2); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SPIKES, opponentLeft);
        if (ability == ABILITY_PIGGYBACK)
            NOT HP_BAR(playerRight);
        else
            HP_BAR(playerRight);
    }
}

DOUBLE_BATTLE_TEST("Piggyback stops working when the Pokémon faints")
{
    GIVEN {
        ASSUME(GetMoveType(MOVE_MUD_SLAP) == TYPE_GROUND);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_PIGGYBACK); HP(1); Speed(2); }
        PLAYER(SPECIES_WYNAUT) { Speed(1); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(20); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(10); }
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_SCRATCH, target: playerLeft); MOVE(opponentRight, MOVE_MUD_SLAP, target: playerRight); }
    } SCENE {
        MESSAGE("Wobbuffet fainted!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_MUD_SLAP, opponentRight);
        HP_BAR(playerRight);
    }
}

DOUBLE_BATTLE_TEST("Piggyback is ignored by Mold Breaker")
{
    GIVEN {
        ASSUME(GetMoveType(MOVE_MUD_SLAP) == TYPE_GROUND);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_PIGGYBACK); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_MOLD_BREAKER); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_MUD_SLAP, target: playerRight); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_MUD_SLAP, opponentLeft);
        HP_BAR(playerRight);
    }
}

DOUBLE_BATTLE_TEST("Piggyback doesn't lift an ally that holds an Iron Ball")
{
    GIVEN {
        ASSUME(GetMoveType(MOVE_MUD_SLAP) == TYPE_GROUND);
        ASSUME(GetItemHoldEffect(ITEM_IRON_BALL) == HOLD_EFFECT_IRON_BALL);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_PIGGYBACK); }
        PLAYER(SPECIES_WYNAUT) { Item(ITEM_IRON_BALL); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_MUD_SLAP, target: playerRight); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_MUD_SLAP, opponentLeft);
        HP_BAR(playerRight);
    }
}
