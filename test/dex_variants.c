#include "global.h"
#include "dex_variants.h"
#include "event_data.h"
#include "pokedex.h"
#include "pokemon.h"
#include "test/overworld_script.h"
#include "test/test.h"

// Hack: shared Pokédex numbers (src/dex_variants.c). The battle tests are in test/battle/dex_variants.c.

static void ForgetLapras(void)
{
    u32 bit = NATIONAL_DEX_LAPRAS - 1;

    gSaveBlock1Ptr->dexSeen[bit / 8] &= ~(1 << (bit % 8));
    gSaveBlock1Ptr->dexCaught[bit / 8] &= ~(1 << (bit % 8));
    ResetDexVariants();
}

TEST("Shared Pokédex numbers: a regional variant and its original are seen and caught on their own")
{
    enum Species species, other;

    PARAMETRIZE { species = SPECIES_LAPRAS;       other = SPECIES_LAPRAS_HOENN; }
    PARAMETRIZE { species = SPECIES_LAPRAS_HOENN; other = SPECIES_LAPRAS; }

    ForgetLapras();
    EXPECT(!GetSetSpeciesPokedexFlag(species, FLAG_GET_SEEN));
    EXPECT(!GetSetSpeciesPokedexFlag(other, FLAG_GET_SEEN));

    GetSetSpeciesPokedexFlag(species, FLAG_SET_SEEN);
    EXPECT(GetSetSpeciesPokedexFlag(species, FLAG_GET_SEEN));
    EXPECT(!GetSetSpeciesPokedexFlag(species, FLAG_GET_CAUGHT));
    EXPECT(!GetSetSpeciesPokedexFlag(other, FLAG_GET_SEEN));
    EXPECT(GetSetPokedexFlag(NATIONAL_DEX_LAPRAS, FLAG_GET_SEEN));
    EXPECT(!GetSetPokedexFlag(NATIONAL_DEX_LAPRAS, FLAG_GET_CAUGHT));

    GetSetSpeciesPokedexFlag(species, FLAG_SET_CAUGHT);
    GetSetSpeciesPokedexFlag(other, FLAG_SET_SEEN);
    EXPECT(GetSetSpeciesPokedexFlag(species, FLAG_GET_CAUGHT));
    EXPECT(GetSetSpeciesPokedexFlag(other, FLAG_GET_SEEN));
    EXPECT(!GetSetSpeciesPokedexFlag(other, FLAG_GET_CAUGHT));
    EXPECT(GetSetPokedexFlag(NATIONAL_DEX_LAPRAS, FLAG_GET_CAUGHT));
    ForgetLapras();
}

TEST("Shared Pokédex numbers: catching both counts as one Pokémon")
{
    u32 before;

    ForgetLapras();
    before = GetNationalPokedexCount(FLAG_GET_CAUGHT);
    GetSetSpeciesPokedexFlag(SPECIES_LAPRAS_HOENN, FLAG_SET_CAUGHT);
    EXPECT_EQ(GetNationalPokedexCount(FLAG_GET_CAUGHT), before + 1);
    GetSetSpeciesPokedexFlag(SPECIES_LAPRAS, FLAG_SET_CAUGHT);
    EXPECT_EQ(GetNationalPokedexCount(FLAG_GET_CAUGHT), before + 1);
    ForgetLapras();
}

TEST("Shared Pokédex numbers: a number marked before variants had their own flags stands for the original")
{
    ForgetLapras();
    GetSetPokedexFlag(NATIONAL_DEX_LAPRAS, FLAG_SET_SEEN);
    GetSetPokedexFlag(NATIONAL_DEX_LAPRAS, FLAG_SET_CAUGHT);
    EXPECT(GetSetSpeciesPokedexFlag(SPECIES_LAPRAS, FLAG_GET_CAUGHT));
    EXPECT(!GetSetSpeciesPokedexFlag(SPECIES_LAPRAS_HOENN, FLAG_GET_SEEN));
    EXPECT_EQ(GetShownDexSpecies(NATIONAL_DEX_LAPRAS), SPECIES_LAPRAS);

    // And still does after the variant is seen.
    GetSetSpeciesPokedexFlag(SPECIES_LAPRAS_HOENN, FLAG_SET_SEEN);
    EXPECT(GetSetSpeciesPokedexFlag(SPECIES_LAPRAS, FLAG_GET_SEEN));
    EXPECT(GetSetSpeciesPokedexFlag(SPECIES_LAPRAS, FLAG_GET_CAUGHT));
    EXPECT(!GetSetSpeciesPokedexFlag(SPECIES_LAPRAS_HOENN, FLAG_GET_CAUGHT));
    GetSetSpeciesPokedexFlag(SPECIES_LAPRAS_HOENN, FLAG_SET_CAUGHT);
    EXPECT(GetSetSpeciesPokedexFlag(SPECIES_LAPRAS, FLAG_GET_CAUGHT));
    ForgetLapras();
}

TEST("Shared Pokédex numbers: the entry only shows Pokémon that were seen")
{
    ForgetLapras();
    EXPECT(!ShowNextDexVariant(NATIONAL_DEX_LAPRAS));

    GetSetSpeciesPokedexFlag(SPECIES_LAPRAS_HOENN, FLAG_SET_SEEN);
    EXPECT_EQ(GetShownDexSpecies(NATIONAL_DEX_LAPRAS), SPECIES_LAPRAS_HOENN);
    EXPECT(!ShowNextDexVariant(NATIONAL_DEX_LAPRAS));
    EXPECT_EQ(GetShownDexSpecies(NATIONAL_DEX_LAPRAS), SPECIES_LAPRAS_HOENN);

    GetSetSpeciesPokedexFlag(SPECIES_LAPRAS, FLAG_SET_SEEN);
    ShowDexVariant(SPECIES_LAPRAS);
    EXPECT_EQ(GetShownDexSpecies(NATIONAL_DEX_LAPRAS), SPECIES_LAPRAS);
    EXPECT(ShowNextDexVariant(NATIONAL_DEX_LAPRAS));
    EXPECT_EQ(GetShownDexSpecies(NATIONAL_DEX_LAPRAS), SPECIES_LAPRAS_HOENN);
    EXPECT(ShowNextDexVariant(NATIONAL_DEX_LAPRAS));
    EXPECT_EQ(GetShownDexSpecies(NATIONAL_DEX_LAPRAS), SPECIES_LAPRAS);
    ForgetLapras();
}

TEST("Shared Pokédex numbers: the original's label only appears once a variant was seen")
{
    ForgetLapras();
    GetSetSpeciesPokedexFlag(SPECIES_LAPRAS, FLAG_SET_CAUGHT);
    EXPECT(GetDexVariantLabel(SPECIES_LAPRAS) == NULL);
    GetSetSpeciesPokedexFlag(SPECIES_LAPRAS_HOENN, FLAG_SET_SEEN);
    EXPECT(GetDexVariantLabel(SPECIES_LAPRAS) != NULL);
    EXPECT(GetDexVariantLabel(SPECIES_LAPRAS_HOENN) != NULL);
    EXPECT(GetDexVariantLabel(SPECIES_WOBBUFFET) == NULL);
    ForgetLapras();
}

TEST("Shared Pokédex numbers: every variant's original is listed and has the same number")
{
    u32 variants = 0;

    ForgetLapras();
    SetAllDexVariantFlags();
    for (enum Species species = SPECIES_NONE + 1; species < NUM_SPECIES; species++)
    {
        enum Species original;

        if (!IsSpeciesEnabled(species))
            continue;
        original = GET_BASE_SPECIES_ID(species);
        if (species == original || GetDexVariantLabel(species) == NULL)
            continue;
        variants++;
        EXPECT(GetDexVariantLabel(original) != NULL);
        EXPECT_EQ(SpeciesToNationalPokedexNum(species), SpeciesToNationalPokedexNum(original));
        EXPECT(HasSeenSeveralDexVariants(SpeciesToNationalPokedexNum(species)));
    }
    EXPECT_GT(variants, 0);
    ForgetLapras();
}

TEST("Shared Pokédex numbers: a variant received from a script is caught, and its original isn't")
{
    ForgetLapras();
    ZeroPlayerPartyMons();
    RUN_OVERWORLD_SCRIPT(givemon SPECIES_LAPRAS_HOENN, 10);
    EXPECT(GetSetSpeciesPokedexFlag(SPECIES_LAPRAS_HOENN, FLAG_GET_CAUGHT));
    EXPECT(!GetSetSpeciesPokedexFlag(SPECIES_LAPRAS, FLAG_GET_SEEN));
    RUN_OVERWORLD_SCRIPT(getcaughtmon SPECIES_LAPRAS);
    EXPECT_EQ(gSpecialVar_Result, FALSE);
    RUN_OVERWORLD_SCRIPT(getcaughtmon SPECIES_LAPRAS_HOENN);
    EXPECT_EQ(gSpecialVar_Result, TRUE);
    ZeroPlayerPartyMons();
    ForgetLapras();
}

TEST("Shared Pokédex numbers: other Pokémon go by their number as before")
{
    u32 bit = NATIONAL_DEX_WOBBUFFET - 1;
    u8 seen = gSaveBlock1Ptr->dexSeen[bit / 8];

    gSaveBlock1Ptr->dexSeen[bit / 8] = 0;
    EXPECT(!GetSetSpeciesPokedexFlag(SPECIES_WOBBUFFET, FLAG_GET_SEEN));
    GetSetSpeciesPokedexFlag(SPECIES_WOBBUFFET, FLAG_SET_SEEN);
    EXPECT(GetSetSpeciesPokedexFlag(SPECIES_WOBBUFFET, FLAG_GET_SEEN));
    EXPECT(GetSetPokedexFlag(NATIONAL_DEX_WOBBUFFET, FLAG_GET_SEEN));
    EXPECT_EQ(GetShownDexSpecies(NATIONAL_DEX_WOBBUFFET), SPECIES_WOBBUFFET);
    EXPECT_EQ(GetShownDexSpecies(NATIONAL_DEX_NONE), SPECIES_NONE);
    gSaveBlock1Ptr->dexSeen[bit / 8] = seen;
}

TEST("Shared Pokédex numbers: the save's Pokédex block keeps its size")
{
    EXPECT_EQ(sizeof(struct Pokedex), 0x78);
}
