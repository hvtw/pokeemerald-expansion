#include "global.h"
#include "test/test.h"
#include "event_data.h"
#include "status_fade.h"
#include "string_util.h"

// Hack: statuses can wear off while walking (include/status_fade.h).

TEST("Status fade: nothing happens before STATUS_FADE_STEPS steps")
{
    u32 status = STATUS1_POISON;
    ZeroPlayerPartyMons();
    VarSet(VAR_STATUS_FADE_STEP_COUNTER, 0);
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 50, 0, OTID_STRUCT_PLAYER_ID);
    SetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_STATUS, &status);
    for (u32 i = 0; i < STATUS_FADE_STEPS - 1; i++)
        TryFadePartyStatusesOnStep();
    EXPECT_EQ(GetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_STATUS), STATUS1_POISON);
}

TEST("Status fade: about 20% of statuses wear off every STATUS_FADE_STEPS steps")
{
    u32 cured = 0;
    ZeroPlayerPartyMons();
    VarSet(VAR_STATUS_FADE_STEP_COUNTER, 0);
    for (u32 i = 0; i < PARTY_SIZE; i++)
        CreateMon(&gParties[B_TRAINER_PLAYER][i], SPECIES_WOBBUFFET, 50, 0, OTID_STRUCT_PLAYER_ID);
    // 6 Pokémon x 50 checks = 300 trials.
    for (u32 round = 0; round < 50; round++)
    {
        for (u32 i = 0; i < PARTY_SIZE; i++)
        {
            u32 status = STATUS1_BURN;
            SetMonData(&gParties[B_TRAINER_PLAYER][i], MON_DATA_STATUS, &status);
        }
        for (u32 step = 0; step < STATUS_FADE_STEPS; step++)
            TryFadePartyStatusesOnStep();
        for (u32 i = 0; i < PARTY_SIZE; i++)
        {
            if (GetMonData(&gParties[B_TRAINER_PLAYER][i], MON_DATA_STATUS) == STATUS1_NONE)
                cured++;
        }
    }
    EXPECT_GT(cured, 30);  // Expected 60.
    EXPECT_LT(cured, 100);
}

TEST("Status fade: a message names the Pokémon and its status")
{
    u32 status = STATUS1_BURN;
    bool32 cured = FALSE;
    ZeroPlayerPartyMons();
    while (HasPendingStatusFadeMessage())
        BufferNextStatusFadeMessage(); // Clear messages left by other tests.
    VarSet(VAR_STATUS_FADE_STEP_COUNTER, 0);
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_WOBBUFFET, 50, 0, OTID_STRUCT_PLAYER_ID);
    for (u32 round = 0; round < 200 && !cured; round++)
    {
        SetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_STATUS, &status);
        for (u32 step = 0; step < STATUS_FADE_STEPS; step++)
            TryFadePartyStatusesOnStep();
        cured = HasPendingStatusFadeMessage();
    }
    EXPECT(cured);
    BufferNextStatusFadeMessage();
    EXPECT_EQ(gSpecialVar_Result, TRUE);
    EXPECT_EQ(StringCompare(gStringVar4, COMPOUND_STRING("Wobbuffet's burn healed!")), 0);
    BufferNextStatusFadeMessage();
    EXPECT_EQ(gSpecialVar_Result, FALSE);
    EXPECT(!HasPendingStatusFadeMessage());
}
