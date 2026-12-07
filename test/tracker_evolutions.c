#include "global.h"
#include "test/test.h"
#include "pokemon.h"

// Hack: evolution methods that follow the Pokémon Tracker.

static enum Species EvoTarget(struct Pokemon *mon, enum EvolutionMode mode, enum Item item)
{
    return GetEvolutionTargetSpecies(mon, mode, item, NULL, NULL, CHECK_EVO);
}

TEST("Tracker evolutions: item evolutions can need a minimum level")
{
    u32 level;
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    PARAMETRIZE { level = 19; }
    PARAMETRIZE { level = 20; }
    ZeroPlayerPartyMons();
    CreateMon(mon, SPECIES_PIKACHU, level, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(EvoTarget(mon, EVO_MODE_ITEM_USE, ITEM_THUNDER_STONE), level >= 20 ? SPECIES_RAICHU : SPECIES_NONE);
}

TEST("Tracker evolutions: Machoke evolves with maxed Attack EVs")
{
    u32 evs;
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    PARAMETRIZE { evs = MAX_PER_STAT_EVS - 1; }
    PARAMETRIZE { evs = MAX_PER_STAT_EVS; }
    ZeroPlayerPartyMons();
    CreateMon(mon, SPECIES_MACHOKE, 40, 0, OTID_STRUCT_PLAYER_ID);
    SetMonData(mon, MON_DATA_ATK_EV, &evs);
    EXPECT_EQ(EvoTarget(mon, EVO_MODE_NORMAL, ITEM_NONE), evs >= MAX_PER_STAT_EVS ? SPECIES_MACHAMP : SPECIES_NONE);
}

TEST("Tracker evolutions: Slowpoke becomes Slowbro or Slowking depending on Shellder's party slot")
{
    enum Species expected;
    u32 slowpokeSlot, shellderSlot;
    PARAMETRIZE { slowpokeSlot = 0; shellderSlot = 1; expected = SPECIES_SLOWBRO; }
    PARAMETRIZE { slowpokeSlot = 1; shellderSlot = 0; expected = SPECIES_SLOWKING; }
    PARAMETRIZE { slowpokeSlot = 0; shellderSlot = 2; expected = SPECIES_NONE; }
    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][slowpokeSlot], SPECIES_SLOWPOKE, 30, 0, OTID_STRUCT_PLAYER_ID);
    CreateMon(&gParties[B_TRAINER_PLAYER][shellderSlot], SPECIES_SHELLDER, 30, 0, OTID_STRUCT_PLAYER_ID);
    if (shellderSlot == 2)
        CreateMon(&gParties[B_TRAINER_PLAYER][1], SPECIES_WOBBUFFET, 30, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(EvoTarget(&gParties[B_TRAINER_PLAYER][slowpokeSlot], EVO_MODE_NORMAL, ITEM_NONE), expected);
}

TEST("Tracker evolutions: Kirlia becomes Gardevoir or Gallade by comparing Sp. Atk and Attack")
{
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    u32 atkEvs, spAtkEvs;
    enum Species expected;
    PARAMETRIZE { atkEvs = 0; spAtkEvs = 252; expected = SPECIES_GARDEVOIR; }
    PARAMETRIZE { atkEvs = 252; spAtkEvs = 0; expected = SPECIES_GALLADE; }
    ZeroPlayerPartyMons();
    CreateMon(mon, SPECIES_KIRLIA, 34, 0, OTID_STRUCT_PLAYER_ID);
    SetMonData(mon, MON_DATA_ATK_EV, &atkEvs);
    SetMonData(mon, MON_DATA_SPATK_EV, &spAtkEvs);
    CalculateMonStats(mon);
    EXPECT_EQ(EvoTarget(mon, EVO_MODE_NORMAL, ITEM_NONE), expected);
}

TEST("Tracker evolutions: Magikarp evolves after learning Waterfall")
{
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    bool32 knowsWaterfall;
    enum Move move = MOVE_WATERFALL;
    PARAMETRIZE { knowsWaterfall = FALSE; }
    PARAMETRIZE { knowsWaterfall = TRUE; }
    ZeroPlayerPartyMons();
    CreateMon(mon, SPECIES_MAGIKARP, 30, 0, OTID_STRUCT_PLAYER_ID);
    if (knowsWaterfall)
        SetMonData(mon, MON_DATA_MOVE1, &move);
    EXPECT_EQ(EvoTarget(mon, EVO_MODE_NORMAL, ITEM_NONE), knowsWaterfall ? SPECIES_GYARADOS : SPECIES_NONE);
}

TEST("Tracker evolutions: Gloom no longer evolves with a Sun Stone, Oddish does")
{
    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_GLOOM, 30, 0, OTID_STRUCT_PLAYER_ID);
    CreateMon(&gParties[B_TRAINER_PLAYER][1], SPECIES_ODDISH, 10, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(EvoTarget(&gParties[B_TRAINER_PLAYER][0], EVO_MODE_ITEM_USE, ITEM_SUN_STONE), SPECIES_NONE);
    EXPECT_EQ(EvoTarget(&gParties[B_TRAINER_PLAYER][1], EVO_MODE_ITEM_USE, ITEM_SUN_STONE), SPECIES_BELLOSSOM);
}
