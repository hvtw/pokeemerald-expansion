#include "global.h"
#include "ability_slots.h"
#include "test/battle.h"

// Ability slots: every ability in a Pokémon's slots (I-III) is active at once.
// These tests use species' real slot data, so they don't call Ability(...),
// which would give the Pokémon only that one ability.

SINGLE_BATTLE_TEST("Ability slots: an ability in slot II absorbs moves (Lanturn's Volt Absorb)")
{
    GIVEN {
        ASSUME(GetSpeciesAbility(SPECIES_LANTURN, 0) != ABILITY_VOLT_ABSORB);
        ASSUME(GetSpeciesAbility(SPECIES_LANTURN, 1) == ABILITY_VOLT_ABSORB);
        ASSUME(GetMoveType(MOVE_THUNDER_SHOCK) == TYPE_ELECTRIC);
        PLAYER(SPECIES_LANTURN) { HP(1); MaxHP(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_THUNDER_SHOCK); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_VOLT_ABSORB);
        HP_BAR(player, damage: -25);
    }
}

SINGLE_BATTLE_TEST("Ability slots: an ability in slot III activates on switch-in (Torkoal's Drought)")
{
    GIVEN {
        ASSUME(GetSpeciesAbility(SPECIES_TORKOAL, 2) == ABILITY_DROUGHT);
        PLAYER(SPECIES_TORKOAL);
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN {}
    } SCENE {
        ABILITY_POPUP(player, ABILITY_DROUGHT);
    } THEN {
        EXPECT(gBattleWeather & B_WEATHER_SUN);
    }
}

SINGLE_BATTLE_TEST("Ability slots: slot I blocks Intimidate while slot III still activates (Torkoal)")
{
    GIVEN {
        ASSUME(GetSpeciesAbility(SPECIES_TORKOAL, 0) == ABILITY_WHITE_SMOKE);
        ASSUME(GetSpeciesAbility(SPECIES_TORKOAL, 2) == ABILITY_DROUGHT);
        PLAYER(SPECIES_TORKOAL);
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_INTIMIDATE); }
    } WHEN {
        TURN {}
    } SCENE {
        ABILITY_POPUP(player, ABILITY_WHITE_SMOKE);
    } THEN {
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
        EXPECT(gBattleWeather & B_WEATHER_SUN);
    }
}

SINGLE_BATTLE_TEST("Ability slots: an ability in slot III reacts to stat drops (Blaziken's Defiant)")
{
    GIVEN {
        ASSUME(GetSpeciesAbility(SPECIES_BLAZIKEN, 0) != ABILITY_DEFIANT);
        ASSUME(GetSpeciesAbility(SPECIES_BLAZIKEN, 2) == ABILITY_DEFIANT);
        PLAYER(SPECIES_BLAZIKEN);
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_GROWL); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_GROWL, opponent);
        ABILITY_POPUP(player, ABILITY_DEFIANT);
    } THEN {
        // Growl lowers Attack by one stage and Defiant raises it by one.
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Ability slots: passive damage abilities apply from any slot (Feraligatr's Strong Jaw)", s16 damage)
{
    enum Ability ability = ABILITY_NONE;
    PARAMETRIZE { ability = ABILITY_NONE; }
    PARAMETRIZE { ability = ABILITY_STRONG_JAW; }
    GIVEN {
        ASSUME(GetSpeciesAbility(SPECIES_FERALIGATR, 1) == ABILITY_STRONG_JAW);
        ASSUME(IsBitingMove(MOVE_BITE));
        // Ability(X) with an ability the species doesn't have gives it only X; one it
        // already has would keep all of its slots, Strong Jaw included.
        if (ability == ABILITY_NONE)
            PLAYER(SPECIES_FERALIGATR) { Ability(ABILITY_TELEPATHY); }
        else
            PLAYER(SPECIES_FERALIGATR);
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(player, MOVE_BITE, WITH_RNG(RNG_SECONDARY_EFFECT, FALSE)); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(1.3), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Ability slots: the jumpifability script check sees every slot (Mawile's Hyper Cutter)")
{
    GIVEN {
        ASSUME(GetSpeciesAbility(SPECIES_MAWILE, 0) != ABILITY_HYPER_CUTTER);
        ASSUME(GetSpeciesAbility(SPECIES_MAWILE, 1) == ABILITY_HYPER_CUTTER);
        PLAYER(SPECIES_MAWILE);
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_GROWL); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_HYPER_CUTTER);
    } THEN {
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Ability slots: Trace in slot II names Trace in its pop-up and replaces only its own slot (Ralts)")
{
    GIVEN {
        ASSUME(GetSpeciesAbility(SPECIES_RALTS, 0) == ABILITY_TELEPATHY);
        ASSUME(GetSpeciesAbility(SPECIES_RALTS, 1) == ABILITY_TRACE);
        PLAYER(SPECIES_RALTS);
        OPPONENT(SPECIES_TORCHIC) { Ability(ABILITY_BLAZE); }
    } WHEN {
        TURN {}
    } SCENE {
        ABILITY_POPUP(player, ABILITY_TRACE);
        MESSAGE("It traced the opposing Torchic's Blaze!");
    } THEN {
        EXPECT_EQ(player->abilities[0], ABILITY_TELEPATHY);
        EXPECT_EQ(player->abilities[1], ABILITY_BLAZE);
    }
}

SINGLE_BATTLE_TEST("Ability slots: Trace copies a random one of the target's abilities")
{
    PASSES_RANDOMLY(1, 3, RNG_TRACE_ABILITY);
    GIVEN {
        ASSUME(GetSpeciesAbility(SPECIES_BLAZIKEN, 0) == ABILITY_BLAZE);
        ASSUME(GetSpeciesAbility(SPECIES_BLAZIKEN, 1) == ABILITY_IRON_LEGS);
        ASSUME(GetSpeciesAbility(SPECIES_BLAZIKEN, 2) == ABILITY_DEFIANT);
        PLAYER(SPECIES_RALTS) { Ability(ABILITY_TRACE); }
        OPPONENT(SPECIES_BLAZIKEN);
    } WHEN {
        TURN {}
    } SCENE {
        ABILITY_POPUP(player, ABILITY_TRACE);
        MESSAGE("It traced the opposing Blaziken's Defiant!");
    }
}

SINGLE_BATTLE_TEST("Ability slots: Trace doesn't copy an ability its user already has")
{
    GIVEN {
        ASSUME(GetSpeciesAbility(SPECIES_RALTS, 0) == ABILITY_TELEPATHY);
        ASSUME(GetSpeciesAbility(SPECIES_RALTS, 1) == ABILITY_TRACE);
        ASSUME(GetSpeciesAbility(SPECIES_WOBBUFFET, 0) == ABILITY_TELEPATHY);
        ASSUME(GetSpeciesAbility(SPECIES_WOBBUFFET, 1) == ABILITY_SHADOW_TAG);
        PLAYER(SPECIES_RALTS);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN {}
    } SCENE {
        ABILITY_POPUP(player, ABILITY_TRACE);
        MESSAGE("It traced the opposing Wobbuffet's Shadow Tag!");
    } THEN {
        EXPECT_EQ(player->abilities[0], ABILITY_TELEPATHY);
        EXPECT_EQ(player->abilities[1], ABILITY_SHADOW_TAG);
    }
}

// Role Play copies a random one of the target's abilities into the user's first
// empty slot, or, with all three slots full, replaces them in menu order.
// Skill Swap swaps a random ability of each, into the slot the other's left.

SINGLE_BATTLE_TEST("Ability slots: Role Play copies a random ability of the target into an empty slot")
{
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_ROLE_PLAY) == EFFECT_ROLE_PLAY);
        ASSUME(GetSpeciesAbility(SPECIES_TREECKO, 0) == ABILITY_OVERGROW);
        ASSUME(GetSpeciesAbility(SPECIES_TREECKO, 1) == ABILITY_NONE);
        ASSUME(GetSpeciesAbility(SPECIES_BLAZIKEN, 0) == ABILITY_BLAZE);
        ASSUME(GetSpeciesAbility(SPECIES_BLAZIKEN, 1) == ABILITY_IRON_LEGS);
        ASSUME(GetSpeciesAbility(SPECIES_BLAZIKEN, 2) == ABILITY_DEFIANT);
        PLAYER(SPECIES_TREECKO);
        OPPONENT(SPECIES_BLAZIKEN);
    } WHEN {
        TURN { MOVE(player, MOVE_ROLE_PLAY, WITH_RNG(RNG_ROLE_PLAY, 1)); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_ROLE_PLAY, player);
        ABILITY_POPUP(player, ABILITY_IRON_LEGS);
    } THEN {
        EXPECT_EQ(player->abilities[0], ABILITY_OVERGROW);
        EXPECT_EQ(player->abilities[1], ABILITY_IRON_LEGS);
        EXPECT_EQ(player->abilities[2], ABILITY_NONE);
        EXPECT_EQ(opponent->abilities[1], ABILITY_IRON_LEGS);
    }
}

SINGLE_BATTLE_TEST("Ability slots: Role Play with three abilities replaces slot I, then slot II")
{
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_ROLE_PLAY) == EFFECT_ROLE_PLAY);
        ASSUME(GetSpeciesAbility(SPECIES_SCEPTILE, 0) == ABILITY_OVERGROW);
        ASSUME(GetSpeciesAbility(SPECIES_SCEPTILE, 1) == ABILITY_RUN_AWAY);
        ASSUME(GetSpeciesAbility(SPECIES_SCEPTILE, 2) == ABILITY_SHARPNESS);
        ASSUME(GetSpeciesAbility(SPECIES_BLAZIKEN, 0) == ABILITY_BLAZE);
        ASSUME(GetSpeciesAbility(SPECIES_BLAZIKEN, 1) == ABILITY_IRON_LEGS);
        ASSUME(GetSpeciesAbility(SPECIES_BLAZIKEN, 2) == ABILITY_DEFIANT);
        PLAYER(SPECIES_SCEPTILE);
        OPPONENT(SPECIES_BLAZIKEN);
    } WHEN {
        // The second copy can't pick Blaze again, as the user already has it.
        TURN { MOVE(player, MOVE_ROLE_PLAY, WITH_RNG(RNG_ROLE_PLAY, 0)); }
        TURN { MOVE(player, MOVE_ROLE_PLAY, WITH_RNG(RNG_ROLE_PLAY, 0)); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_ROLE_PLAY, player);
        ABILITY_POPUP(player, ABILITY_OVERGROW);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_ROLE_PLAY, player);
        ABILITY_POPUP(player, ABILITY_RUN_AWAY);
    } THEN {
        EXPECT_EQ(player->abilities[0], ABILITY_BLAZE);
        EXPECT_EQ(player->abilities[1], ABILITY_IRON_LEGS);
        EXPECT_EQ(player->abilities[2], ABILITY_SHARPNESS);
    }
}

SINGLE_BATTLE_TEST("Ability slots: Role Play fails if the user already has all of the target's abilities")
{
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_ROLE_PLAY) == EFFECT_ROLE_PLAY);
        ASSUME(GetSpeciesAbility(SPECIES_SCEPTILE, 0) == ABILITY_OVERGROW);
        ASSUME(GetSpeciesAbility(SPECIES_TREECKO, 0) == ABILITY_OVERGROW);
        ASSUME(GetSpeciesAbility(SPECIES_TREECKO, 1) == ABILITY_NONE);
        PLAYER(SPECIES_SCEPTILE);
        OPPONENT(SPECIES_TREECKO);
    } WHEN {
        TURN { MOVE(player, MOVE_ROLE_PLAY); }
    } SCENE {
        NOT ANIMATION(ANIM_TYPE_MOVE, MOVE_ROLE_PLAY, player);
        MESSAGE("But it failed!");
    } THEN {
        EXPECT_EQ(player->abilities[0], ABILITY_OVERGROW);
    }
}

SINGLE_BATTLE_TEST("Ability slots: Skill Swap swaps a random ability of the user")
{
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_SKILL_SWAP) == EFFECT_SKILL_SWAP);
        ASSUME(GetSpeciesAbility(SPECIES_SCEPTILE, 0) == ABILITY_OVERGROW);
        ASSUME(GetSpeciesAbility(SPECIES_SCEPTILE, 1) == ABILITY_RUN_AWAY);
        ASSUME(GetSpeciesAbility(SPECIES_SCEPTILE, 2) == ABILITY_SHARPNESS);
        PLAYER(SPECIES_SCEPTILE);
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(player, MOVE_SKILL_SWAP, WITH_RNG(RNG_SKILL_SWAP_USER, 2)); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SKILL_SWAP, player);
        ABILITY_POPUP(player, ABILITY_SHARPNESS);
        ABILITY_POPUP(opponent, ABILITY_TELEPATHY);
    } THEN {
        EXPECT_EQ(player->abilities[0], ABILITY_OVERGROW);
        EXPECT_EQ(player->abilities[1], ABILITY_RUN_AWAY);
        EXPECT_EQ(player->abilities[2], ABILITY_TELEPATHY);
        EXPECT_EQ(opponent->abilities[0], ABILITY_SHARPNESS);
    }
}

SINGLE_BATTLE_TEST("Ability slots: Skill Swap swaps a random ability of the target")
{
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_SKILL_SWAP) == EFFECT_SKILL_SWAP);
        ASSUME(GetSpeciesAbility(SPECIES_BLAZIKEN, 0) == ABILITY_BLAZE);
        ASSUME(GetSpeciesAbility(SPECIES_BLAZIKEN, 1) == ABILITY_IRON_LEGS);
        ASSUME(GetSpeciesAbility(SPECIES_BLAZIKEN, 2) == ABILITY_DEFIANT);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
        OPPONENT(SPECIES_BLAZIKEN);
    } WHEN {
        TURN { MOVE(player, MOVE_SKILL_SWAP, WITH_RNG(RNG_SKILL_SWAP_TARGET, 2)); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SKILL_SWAP, player);
        ABILITY_POPUP(player, ABILITY_TELEPATHY);
        ABILITY_POPUP(opponent, ABILITY_DEFIANT);
    } THEN {
        EXPECT_EQ(player->abilities[0], ABILITY_DEFIANT);
        EXPECT_EQ(opponent->abilities[0], ABILITY_BLAZE);
        EXPECT_EQ(opponent->abilities[1], ABILITY_IRON_LEGS);
        EXPECT_EQ(opponent->abilities[2], ABILITY_TELEPATHY);
    }
}
