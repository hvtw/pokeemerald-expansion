#include "global.h"
#include "test/test.h"
#include "data.h"
#include "ev_rules.h"
#include "pokemon.h"

// Hack: EV rules. A stat's EVs stop at EV_UNBRACED_CAP unless the Pokémon holds that
// stat's Power item, then MAX_PER_STAT_EVS (300); MAX_TOTAL_EVS (1000) in total.

TEST("EV rules: EVs past 255 are stored")
{
    struct Pokemon mon;
    u8 lowValue = 200;
    CreateMon(&mon, SPECIES_WOBBUFFET, 50, 0, OTID_STRUCT_PLAYER_ID);
    SetMonEV(&mon, STAT_ATK, MAX_PER_STAT_EVS);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_ATK_EV), MAX_PER_STAT_EVS);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_DEF_EV), 0);
    // Upstream callers write one byte; that clears the 9th bit.
    SetMonData(&mon, MON_DATA_ATK_EV, &lowValue);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_ATK_EV), 200);
}

TEST("EV rules: battle EVs stop at 100 in a stat without its Power item")
{
    struct Pokemon mon;
    enum Item item;
    u32 expected;
    PARAMETRIZE { item = ITEM_NONE;         expected = EV_UNBRACED_CAP; }
    PARAMETRIZE { item = ITEM_POWER_BELT;   expected = EV_UNBRACED_CAP; } // Defense, not Attack.
    PARAMETRIZE { item = ITEM_POWER_BRACER; expected = MAX_PER_STAT_EVS; }
    CreateMon(&mon, SPECIES_WOBBUFFET, 50, 0, OTID_STRUCT_PLAYER_ID);
    SetMonData(&mon, MON_DATA_HELD_ITEM, &item);
    for (u32 i = 0; i < 200; i++)
        MonGainEVs(&mon, SPECIES_MACHOP); // Machop gives Attack EVs.
    EXPECT_EQ(GetMonData(&mon, MON_DATA_ATK_EV), expected);
}

TEST("EV rules: EVs above the unbraced cap stay when the Power item is removed")
{
    struct Pokemon mon;
    CreateMon(&mon, SPECIES_WOBBUFFET, 50, 0, OTID_STRUCT_PLAYER_ID);
    SetMonEV(&mon, STAT_ATK, 250);
    MonGainEVs(&mon, SPECIES_MACHOP);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_ATK_EV), 250);
}

TEST("EV rules: total EVs stop at 1000")
{
    struct Pokemon mon;
    u32 total = 0;
    CreateMon(&mon, SPECIES_WOBBUFFET, 50, 0, OTID_STRUCT_PLAYER_ID);
    for (u32 i = 0; i < NUM_STATS; i++)
        SetMonEV(&mon, i, 160);
    SetMonEV(&mon, STAT_HP, 40); // 40 + 5 * 160 = 840.
    for (u32 i = 0; i < 200; i++)
        MonGainEVs(&mon, SPECIES_CHANSEY); // Chansey gives HP EVs; HP stops at 100 without the Power Weight.
    EXPECT_EQ(GetMonData(&mon, MON_DATA_HP_EV), EV_UNBRACED_CAP);
    {
        enum Item item = ITEM_POWER_WEIGHT;
        SetMonData(&mon, MON_DATA_HELD_ITEM, &item);
    }
    for (u32 i = 0; i < 200; i++)
        MonGainEVs(&mon, SPECIES_CHANSEY);
    for (u32 i = 0; i < NUM_STATS; i++)
        total += GetMonData(&mon, MON_DATA_HP_EV + i);
    EXPECT_EQ(total, MAX_TOTAL_EVS);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_HP_EV), MAX_TOTAL_EVS - 5 * 160);
}

TEST("EV rules: vitamins stop at 100 without the stat's Power item")
{
    struct Pokemon mon;
    enum Item item;
    u32 expected;
    PARAMETRIZE { item = ITEM_NONE;         expected = EV_UNBRACED_CAP; }
    PARAMETRIZE { item = ITEM_POWER_BRACER; expected = 110; }
    CreateMon(&mon, SPECIES_WOBBUFFET, 50, 0, OTID_STRUCT_PLAYER_ID);
    SetMonData(&mon, MON_DATA_HELD_ITEM, &item);
    SetMonEV(&mon, STAT_ATK, 100);
    PokemonUseItemEffects(&mon, ITEM_PROTEIN, 0, 0, FALSE);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_ATK_EV), expected);
}

TEST("EV rules: trainer Pokémon can have up to 300 EVs in a stat")
{
    struct Pokemon mon;
    // TRAINER_PARTY_EVS takes (HP, Atk, Def, Speed, SpAtk, SpDef), like the generated trainer data.
    const u16 *evs = TRAINER_PARTY_EVS(300, 0, 4, 252, 0, 256);
    CreateMon(&mon, SPECIES_WOBBUFFET, 50, 0, OTID_STRUCT_PLAYER_ID);
    SetMonEVsFromTrainerData(&mon, evs);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_HP_EV), 300);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_ATK_EV), 0);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_DEF_EV), 4);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_SPEED_EV), 252);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_SPATK_EV), 0);
    EXPECT_EQ(GetMonData(&mon, MON_DATA_SPDEF_EV), 256);
}

TEST("EV rules: wild Pokémon have up to 2 EVs per level in each stat, at most 100")
{
    struct Pokemon mon;
    u32 level, cap;
    PARAMETRIZE { level = 5;   cap = 10; }
    PARAMETRIZE { level = 25;  cap = 50; }
    PARAMETRIZE { level = 50;  cap = 100; }
    PARAMETRIZE { level = 100; cap = 100; }
    EXPECT_EQ(GetWildMonMaxRandomEVs(level), cap);
    for (u32 n = 0; n < 50; n++)
    {
        CreateMon(&mon, SPECIES_WOBBUFFET, level, 0, OTID_STRUCT_PLAYER_ID);
        GiveWildMonEVs(&mon);
        for (enum Stat stat = STAT_HP; stat < NUM_STATS; stat++)
            EXPECT_LE(GetMonData(&mon, MON_DATA_HP_EV + stat), cap);
    }
}

TEST("EV rules: wild Pokémon that evolved by maxing a stat have it maxed")
{
    struct Pokemon mon;
    enum Species species;
    enum Stat maxed;
    PARAMETRIZE { species = SPECIES_MACHAMP;  maxed = STAT_ATK; }
    PARAMETRIZE { species = SPECIES_ALAKAZAM; maxed = STAT_SPATK; }
    PARAMETRIZE { species = SPECIES_AGGRON;   maxed = STAT_DEF; }
    ASSUME(GetEvolutionMaxedEVStats(species) == (1u << maxed));
    CreateMon(&mon, species, 50, 0, OTID_STRUCT_PLAYER_ID);
    GiveWildMonEVs(&mon);
    for (enum Stat stat = STAT_HP; stat < NUM_STATS; stat++)
    {
        if (stat == maxed)
            EXPECT_EQ(GetMonData(&mon, MON_DATA_HP_EV + stat), MAX_PER_STAT_EVS);
        else
            EXPECT_LE(GetMonData(&mon, MON_DATA_HP_EV + stat), WILD_MON_MAX_RANDOM_EVS);
    }
}

TEST("EV rules: wild Pokémon before a max-EV evolution don't have the stat maxed")
{
    EXPECT_EQ(GetEvolutionMaxedEVStats(SPECIES_MACHOKE), 0);
    EXPECT_EQ(GetEvolutionMaxedEVStats(SPECIES_KADABRA), 0);
    EXPECT_EQ(GetEvolutionMaxedEVStats(SPECIES_LAIRON), 0);
}
