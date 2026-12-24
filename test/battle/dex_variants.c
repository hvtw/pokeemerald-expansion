#include "global.h"
#include "dex_variants.h"
#include "pokedex.h"
#include "test/battle.h"

// Hack: shared Pokédex numbers (src/dex_variants.c).

static void ForgetLapras(void)
{
    u32 bit = NATIONAL_DEX_LAPRAS - 1;

    gSaveBlock1Ptr->dexSeen[bit / 8] &= ~(1 << (bit % 8));
    gSaveBlock1Ptr->dexCaught[bit / 8] &= ~(1 << (bit % 8));
    ResetDexVariants();
}

WILD_BATTLE_TEST("Shared Pokédex numbers: a Repeat Ball only works better on the variant that was caught")
{
    enum Species caught;
    u32 repeatBall;

    PARAMETRIZE { caught = SPECIES_LAPRAS; }
    PARAMETRIZE { caught = SPECIES_LAPRAS_HOENN; }

    GIVEN {
        ForgetLapras();
        GetSetSpeciesPokedexFlag(caught, FLAG_SET_CAUGHT);
        WITH_CONFIG(B_MISSING_BADGE_CATCH_MALUS, GEN_7);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_LAPRAS_HOENN);
    } WHEN {
        TURN { USE_ITEM(player, ITEM_REPEAT_BALL, WITH_RNG(RNG_BALLTHROW_SHAKE, MAX_u16)); }
    } SCENE {
        CATCHING_CHANCE(&repeatBall);
    } THEN {
        // Catch rate 45 at full HP: a third of it, times the Ball.
        if (caught == SPECIES_LAPRAS_HOENN)
            EXPECT_GT(repeatBall, 45 / 3);
        else
            EXPECT_EQ(repeatBall, 45 / 3);
        ForgetLapras();
    }
}
