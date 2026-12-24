#include "global.h"
#include "daycare.h"
#include "event_data.h"
#include "incubator.h"
#include "item.h"
#include "ow_abilities.h"
#include "pokemon.h"
#include "pokemon_storage_system.h"
#include "test/overworld_script.h"
#include "test/test.h"
#include "constants/party_menu.h"

// Hack: the Incubator key item (src/incubator.c).

static struct BoxPokemon *GetEgg(void)
{
    return (struct BoxPokemon *)gSaveBlock3Ptr->incubatorEgg;
}

// Starts with an Egg in the Incubator (eggCycles left) and partyCount Wobbuffet in the party.
static void SetUpIncubator(u32 eggCycles, u32 partyCount, bool32 heater)
{
    ZeroPlayerPartyMons();
    ResetPokemonStorageSystem();
    ZeroBoxMonData(GetEgg());
    CreateEgg(&gParties[B_TRAINER_PLAYER][0], SPECIES_MAGIKARP, FALSE);
    SetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_FRIENDSHIP, &eggCycles);
    CalculatePlayerPartyCount();
    EXPECT_EQ(Incubator_CountPartyEggs(), 1);
    EXPECT(Incubator_PutEggIn());
    EXPECT(Incubator_HasEgg());
    EXPECT_EQ(CalculatePlayerPartyCount(), 0);

    for (u32 i = 0; i < partyCount; i++)
    {
        u32 level = i + 10;
        CreateMonWithIVs(&gParties[B_TRAINER_PLAYER][i], SPECIES_WOBBUFFET, level, 0, OTID_STRUCT_PLAYER_ID, 0);
    }
    CalculatePlayerPartyCount();
    if (heater)
        FlagSet(FLAG_INCUBATOR_HEATER);
    else
        FlagClear(FLAG_INCUBATOR_HEATER);
}

static u32 GetEggCycles(void)
{
    return GetBoxMonData(GetEgg(), MON_DATA_FRIENDSHIP);
}

// Walks until the Eggs lose an egg cycle. TRUE if one hatches.
static bool32 WalkOneEggCycle(void)
{
    gSaveBlock1Ptr->daycare.stepCounter = 0;
    for (u32 i = 0; i < 300; i++)
    {
        if (ShouldEggHatch())
            return TRUE;
        if (gSaveBlock1Ptr->daycare.stepCounter == 0)
            return FALSE;
    }
    EXPECT(FALSE);
    return FALSE;
}

TEST("Incubator: the Egg counts steps at normal speed, twice as fast with the heater")
{
    bool32 heater;
    PARAMETRIZE { heater = FALSE; }
    PARAMETRIZE { heater = TRUE; }

    SetUpIncubator(20, 1, heater);
    EXPECT(!WalkOneEggCycle());
    EXPECT_EQ(GetEggCycles(), heater ? 18 : 19);
    EXPECT(!WalkOneEggCycle());
    EXPECT_EQ(GetEggCycles(), heater ? 16 : 18);
}

TEST("Incubator: a party Pokémon's Flame Body speeds up party Eggs but not the Incubator's")
{
    u32 partyEggCycles = 20;

    SetUpIncubator(20, 0, FALSE);
    CreateMonWithIVs(&gParties[B_TRAINER_PLAYER][0], SPECIES_SLUGMA, 20, 0, OTID_STRUCT_PLAYER_ID, 0);
    CreateEgg(&gParties[B_TRAINER_PLAYER][1], SPECIES_MAGIKARP, FALSE);
    SetMonData(&gParties[B_TRAINER_PLAYER][1], MON_DATA_FRIENDSHIP, &partyEggCycles);
    CalculatePlayerPartyCount();
    ASSUME(DoesPartyHaveIncubatorMon());

    EXPECT(!WalkOneEggCycle());
    EXPECT_EQ(GetMonData(&gParties[B_TRAINER_PLAYER][1], MON_DATA_FRIENDSHIP), 18);
    EXPECT_EQ(GetEggCycles(), 19);
}

TEST("Incubator: an odd number of egg cycles doesn't wrap around with the heater")
{
    SetUpIncubator(1, 1, TRUE);
    EXPECT(!WalkOneEggCycle());
    EXPECT_EQ(GetEggCycles(), 0);
    EXPECT(WalkOneEggCycle());
    EXPECT(Incubator_IsEggHatching());
}

TEST("Incubator: the Egg hatches into the party when there's room")
{
    SetUpIncubator(0, 2, FALSE);
    EXPECT(WalkOneEggCycle());
    EXPECT(Incubator_IsEggHatching());
    RUN_OVERWORLD_SCRIPT(
        special Incubator_PrepareHatch;
        special ScriptHatchMon;
        specialvar VAR_RESULT, Incubator_FinishHatch;
    );
    EXPECT_EQ(gSpecialVar_Result, FALSE);
    EXPECT_EQ(CalculatePlayerPartyCount(), 3);
    EXPECT_EQ(GetMonData(&gParties[B_TRAINER_PLAYER][2], MON_DATA_SPECIES), SPECIES_MAGIKARP);
    EXPECT(!GetMonData(&gParties[B_TRAINER_PLAYER][2], MON_DATA_IS_EGG));
    EXPECT(!Incubator_HasEgg());
}

TEST("Incubator: with a full party the hatched Pokémon goes to the PC and the party is unchanged")
{
    struct Pokemon before[PARTY_SIZE];
    struct BoxPokemon *hatched;
    u32 hp = 7;

    SetUpIncubator(0, PARTY_SIZE, FALSE);
    SetMonData(&gParties[B_TRAINER_PLAYER][PARTY_SIZE - 1], MON_DATA_HP, &hp);
    memcpy(before, gParties[B_TRAINER_PLAYER], sizeof(before));
    EXPECT(WalkOneEggCycle());
    RUN_OVERWORLD_SCRIPT(
        special Incubator_PrepareHatch;
        special ScriptHatchMon;
        specialvar VAR_RESULT, Incubator_FinishHatch;
    );
    EXPECT_EQ(gSpecialVar_Result, TRUE);
    EXPECT_EQ(CalculatePlayerPartyCount(), PARTY_SIZE);
    EXPECT(memcmp(before, gParties[B_TRAINER_PLAYER], sizeof(before)) == 0);
    hatched = GetBoxedMonPtr(gSpecialVar_MonBoxId, gSpecialVar_MonBoxPos);
    EXPECT_EQ(GetBoxMonData(hatched, MON_DATA_SPECIES), SPECIES_MAGIKARP);
    EXPECT(!GetBoxMonData(hatched, MON_DATA_IS_EGG));
    EXPECT(!Incubator_HasEgg());
    ResetPokemonStorageSystem();
}

TEST("Incubator: with no room in the party or the PC the Egg waits")
{
    SetUpIncubator(0, PARTY_SIZE, FALSE);
    for (u32 box = 0; box < TOTAL_BOXES_COUNT; box++)
    {
        for (u32 pos = 0; pos < IN_BOX_COUNT; pos++)
            *GetBoxedMonPtr(box, pos) = gParties[B_TRAINER_PLAYER][0].box;
    }
    EXPECT(!WalkOneEggCycle());
    EXPECT(Incubator_HasEgg());

    ZeroBoxMonData(GetBoxedMonPtr(3, 4));
    EXPECT(WalkOneEggCycle());
    ResetPokemonStorageSystem();
}

TEST("Incubator: only Eggs go in, one at a time, and they come back out as they were")
{
    u32 personality;

    SetUpIncubator(20, 3, FALSE);
    personality = GetBoxMonData(GetEgg(), MON_DATA_PERSONALITY);

    CreateEgg(&gParties[B_TRAINER_PLAYER][3], SPECIES_PICHU, FALSE);
    CalculatePlayerPartyCount();
    gSpecialVar_0x8004 = 3;
    EXPECT(!Incubator_PutEggIn()); // Already holds one.
    ZeroMonData(&gParties[B_TRAINER_PLAYER][3]);

    EXPECT(Incubator_TakeEggOut());
    EXPECT_EQ(gSpecialVar_0x8004, 3);
    EXPECT(!Incubator_HasEgg());
    EXPECT(GetMonData(&gParties[B_TRAINER_PLAYER][3], MON_DATA_IS_EGG));
    EXPECT_EQ(GetMonData(&gParties[B_TRAINER_PLAYER][3], MON_DATA_FRIENDSHIP), 20);
    EXPECT_EQ(GetMonData(&gParties[B_TRAINER_PLAYER][3], MON_DATA_PERSONALITY), personality);

    gSpecialVar_0x8004 = 0;
    EXPECT(!Incubator_PutEggIn()); // Wobbuffet.
    gSpecialVar_0x8004 = PARTY_NOTHING_CHOSEN;
    EXPECT(!Incubator_PutEggIn());
}

TEST("Incubator: the Egg can't be taken out into a full party")
{
    SetUpIncubator(20, PARTY_SIZE, FALSE);
    EXPECT(!Incubator_TakeEggOut());
    EXPECT(Incubator_HasEgg());
}

TEST("Incubator: it's empty in a save from before it existed")
{
    ZeroPlayerPartyMons();
    // Older saves have zeros where the Egg is now.
    memset(gSaveBlock3Ptr->incubatorEgg, 0, sizeof(gSaveBlock3Ptr->incubatorEgg));
    EXPECT(!Incubator_HasEgg());
    EXPECT(!Incubator_CountEggCycle());
    EXPECT(!Incubator_TakeEggOut());
    EXPECT_EQ(CalculatePlayerPartyCount(), 0);
}
