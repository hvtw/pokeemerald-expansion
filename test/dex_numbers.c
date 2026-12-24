#include "global.h"
#include "dex_numbers.h"
#include "event_data.h"
#include "pokemon.h"
#include "string_util.h"
#include "strings.h"
#include "test/test.h"
#include "constants/species.h"

// The numbers are the Pokémon Tracker's (src/data/pokemon/dex_numbers.h).

TEST("Pokedex numbers: every Pokémon is in the National list once, in order, those without a number last")
{
    u8 listed[ROUND_BITS_TO_BYTES(NATIONAL_DEX_COUNT + 1)] = {0};
    u32 last = 0;
    bool32 reachedUnnumbered = FALSE;

    for (u32 i = 0; i < NATIONAL_DEX_COUNT; i++)
    {
        enum NationalDexOrder dexNum = GetDexNumberOrder(i);
        u32 number = GetDexNumber(dexNum);

        EXPECT_NE(dexNum, NATIONAL_DEX_NONE);
        EXPECT_LE(dexNum, NATIONAL_DEX_COUNT);
        EXPECT(!(listed[dexNum / 8] & (1 << (dexNum % 8))));
        listed[dexNum / 8] |= 1 << (dexNum % 8);

        if (number == 0)
        {
            reachedUnnumbered = TRUE;
            continue;
        }
        EXPECT(!reachedUnnumbered);
        EXPECT_GE(number, last);
        EXPECT_LE(number, 999);
        last = number;
    }
    EXPECT_EQ(GetDexNumberOrder(NATIONAL_DEX_COUNT), NATIONAL_DEX_NONE);
}

TEST("Pokedex numbers: a Pokémon shows the tracker's number")
{
    enum Species species = SPECIES_NONE;
    u32 number = 0;

    PARAMETRIZE { species = SPECIES_BULBASAUR; number = 1; }
    PARAMETRIZE { species = SPECIES_PIKACHU; number = 23; }
    PARAMETRIZE { species = SPECIES_NIDORAN_F; number = 29; }
    PARAMETRIZE { species = SPECIES_NIDORAN_M; number = 29; }
    PARAMETRIZE { species = SPECIES_GOLDUCK; number = 53; } // The yellow duck.
    PARAMETRIZE { species = SPECIES_PSYDUCK; number = 54; }
    PARAMETRIZE { species = SPECIES_MR_MIME; number = 124; }
    PARAMETRIZE { species = SPECIES_LAPRAS; number = 128; }
    PARAMETRIZE { species = SPECIES_LAPRAS_HOENN; number = 128; }
    PARAMETRIZE { species = SPECIES_MALLARKEE; number = 187; }
    PARAMETRIZE { species = SPECIES_TREECKO; number = 252; }
    PARAMETRIZE { species = SPECIES_DEOXYS_NORMAL; number = 391; }

    EnableNationalPokedex();
    EXPECT_EQ(SpeciesToPokedexNum(species), number);
}

TEST("Pokedex numbers: a Pokémon the tracker doesn't have shows ???")
{
    u8 text[8];

    EnableNationalPokedex();
    EXPECT_EQ(GetDexNumber(NATIONAL_DEX_GROUDON), 0);
    EXPECT_EQ(SpeciesToPokedexNum(SPECIES_GROUDON), 0xFFFF);
    CopyDexNumberText(text, GetDexNumber(NATIONAL_DEX_GROUDON));
    EXPECT_EQ(StringCompare(text, gText_ThreeQuestionMarks), 0);
    CopyDexNumberText(text, GetDexNumber(NATIONAL_DEX_BULBASAUR));
    EXPECT_EQ(StringCompare(text, COMPOUND_STRING("001")), 0);
}

TEST("Pokedex numbers: a Pokémon's place in the save's records hasn't moved")
{
    // Changing these would mix up what existing saves have seen and caught.
    EXPECT_EQ(NATIONAL_DEX_LAPRAS, 131);
    EXPECT_EQ(NATIONAL_DEX_TREECKO, 252);
    EXPECT_EQ(NATIONAL_DEX_SLYCER, 1032);
}
