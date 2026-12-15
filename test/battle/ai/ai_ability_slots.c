#include "global.h"
#include "test/battle.h"
#include "battle_ai_util.h"

// Ability slots: every ability in a Pokémon's slots (I-III) is active, and the
// AI knows all of them (they come from the species), without omniscience.
// These tests use species' real slot data, so they don't call Ability(...),
// which would give the Pokémon only that one ability.

AI_SINGLE_BATTLE_TEST("AI ability slots: AI won't lower stats an ability in slot II protects (Cubone's Hyper Cutter)")
{
    GIVEN {
        ASSUME(GetSpeciesAbility(SPECIES_CUBONE, 0) != ABILITY_HYPER_CUTTER);
        ASSUME(GetSpeciesAbility(SPECIES_CUBONE, 1) == ABILITY_HYPER_CUTTER);
        AI_FLAGS(AI_FLAG_CHECK_BAD_MOVE);
        PLAYER(SPECIES_CUBONE);
        OPPONENT(SPECIES_WOBBUFFET) { Moves(MOVE_TACKLE, MOVE_GROWL); }
    } WHEN {
        TURN { SCORE_LT_VAL(opponent, MOVE_GROWL, AI_SCORE_DEFAULT); }
    }
}

AI_SINGLE_BATTLE_TEST("AI ability slots: AI won't confuse a Pokémon with Own Tempo in slot III (Bellossom)")
{
    GIVEN {
        ASSUME(GetSpeciesAbility(SPECIES_BELLOSSOM, 0) != ABILITY_OWN_TEMPO);
        ASSUME(GetSpeciesAbility(SPECIES_BELLOSSOM, 2) == ABILITY_OWN_TEMPO);
        ASSUME(GetMoveEffect(MOVE_CONFUSE_RAY) == EFFECT_CONFUSE);
        AI_FLAGS(AI_FLAG_CHECK_BAD_MOVE);
        PLAYER(SPECIES_BELLOSSOM);
        OPPONENT(SPECIES_WOBBUFFET) { Moves(MOVE_TACKLE, MOVE_CONFUSE_RAY); }
    } WHEN {
        TURN { SCORE_LT_VAL(opponent, MOVE_CONFUSE_RAY, AI_SCORE_DEFAULT); }
    }
}

AI_SINGLE_BATTLE_TEST("AI ability slots: AI won't use moves an ability in slot II absorbs (Lanturn's Volt Absorb)")
{
    GIVEN {
        ASSUME(GetSpeciesAbility(SPECIES_LANTURN, 0) != ABILITY_VOLT_ABSORB);
        ASSUME(GetSpeciesAbility(SPECIES_LANTURN, 1) == ABILITY_VOLT_ABSORB);
        ASSUME(GetMoveType(MOVE_THUNDERBOLT) == TYPE_ELECTRIC);
        AI_FLAGS(AI_FLAG_CHECK_BAD_MOVE | AI_FLAG_CHECK_VIABILITY | AI_FLAG_TRY_TO_FAINT);
        PLAYER(SPECIES_LANTURN);
        OPPONENT(SPECIES_WOBBUFFET) { Moves(MOVE_THUNDERBOLT, MOVE_TACKLE); }
    } WHEN {
        TURN { EXPECT_MOVE(opponent, MOVE_TACKLE); }
    }
}

AI_SINGLE_BATTLE_TEST("AI ability slots: AI won't use sleep moves on a Pokémon with Insomnia in slot II (Hoothoot)")
{
    GIVEN {
        ASSUME(GetSpeciesAbility(SPECIES_HOOTHOOT, 0) != ABILITY_INSOMNIA);
        ASSUME(GetSpeciesAbility(SPECIES_HOOTHOOT, 1) == ABILITY_INSOMNIA);
        ASSUME(GetMoveNonVolatileStatus(MOVE_SPORE) == MOVE_EFFECT_SLEEP);
        AI_FLAGS(AI_FLAG_CHECK_BAD_MOVE);
        PLAYER(SPECIES_HOOTHOOT);
        OPPONENT(SPECIES_WOBBUFFET) { Moves(MOVE_TACKLE, MOVE_SPORE); }
    } WHEN {
        TURN { SCORE_LT_VAL(opponent, MOVE_SPORE, AI_SCORE_DEFAULT); }
    }
}

AI_SINGLE_BATTLE_TEST("AI ability slots: AI won't use Ground moves on a Pokémon with Levitate in slot III (Meditite)")
{
    GIVEN {
        ASSUME(GetSpeciesAbility(SPECIES_MEDITITE, 2) == ABILITY_LEVITATE);
        ASSUME(GetMoveType(MOVE_EARTHQUAKE) == TYPE_GROUND);
        AI_FLAGS(AI_FLAG_CHECK_BAD_MOVE | AI_FLAG_CHECK_VIABILITY | AI_FLAG_TRY_TO_FAINT);
        PLAYER(SPECIES_MEDITITE);
        OPPONENT(SPECIES_WOBBUFFET) { Moves(MOVE_EARTHQUAKE, MOVE_TACKLE); }
    } WHEN {
        TURN { EXPECT_MOVE(opponent, MOVE_TACKLE); }
    }
}

AI_SINGLE_BATTLE_TEST("AI ability slots: AI won't lower accuracy of a Pokémon with Keen Eye in slot II (Pidgey)")
{
    GIVEN {
        ASSUME(GetSpeciesAbility(SPECIES_PIDGEY, 0) != ABILITY_KEEN_EYE);
        ASSUME(GetSpeciesAbility(SPECIES_PIDGEY, 1) == ABILITY_KEEN_EYE);
        AI_FLAGS(AI_FLAG_CHECK_BAD_MOVE);
        PLAYER(SPECIES_PIDGEY);
        OPPONENT(SPECIES_WOBBUFFET) { Moves(MOVE_TACKLE, MOVE_SAND_ATTACK); }
    } WHEN {
        TURN { SCORE_LT_VAL(opponent, MOVE_SAND_ATTACK, AI_SCORE_DEFAULT); }
    }
}
