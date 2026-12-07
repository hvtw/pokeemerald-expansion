#include "global.h"
#include "event_data.h"
#include "pokemon.h"
#include "random.h"
#include "status_fade.h"
#include "string_util.h"
#include "constants/battle.h"
#include "constants/vars.h"

// Hack: statuses wear off over time while walking (see include/status_fade.h).

// The status each party slot was cured of, waiting for its message.
static EWRAM_DATA u32 sFadedStatus[PARTY_SIZE] = {0};

static const u8 sText_WokeUp[] = _("{STR_VAR_1} woke up!");
static const u8 sText_ThawedOut[] = _("{STR_VAR_1} thawed out!");
static const u8 sText_PoisonWoreOff[] = _("{STR_VAR_1}'s poison wore off!");
static const u8 sText_BurnHealed[] = _("{STR_VAR_1}'s burn healed!");
static const u8 sText_ParalysisWoreOff[] = _("{STR_VAR_1}'s paralysis wore off!");
static const u8 sText_FrostbiteHealed[] = _("{STR_VAR_1}'s frostbite healed!");
static const u8 sText_NoLongerDrowsy[] = _("{STR_VAR_1} is no longer drowsy!");

void TryFadePartyStatusesOnStep(void)
{
    u16 *steps = GetVarPointer(VAR_STATUS_FADE_STEP_COUNTER);

    if (++(*steps) < STATUS_FADE_STEPS)
        return;
    *steps = 0;

    for (u32 i = 0; i < PARTY_SIZE; i++)
    {
        struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][i];
        u32 status = GetMonData(mon, MON_DATA_STATUS);

        if (GetMonData(mon, MON_DATA_SPECIES) == SPECIES_NONE || GetMonData(mon, MON_DATA_IS_EGG))
            continue;
        if (status == STATUS1_NONE)
            continue;
        if (Random() % 100 < STATUS_FADE_CHANCE)
        {
            sFadedStatus[i] = status;
            status = STATUS1_NONE;
            SetMonData(mon, MON_DATA_STATUS, &status);
        }
    }
}

bool32 HasPendingStatusFadeMessage(void)
{
    for (u32 i = 0; i < PARTY_SIZE; i++)
    {
        if (sFadedStatus[i] != STATUS1_NONE)
            return TRUE;
    }
    return FALSE;
}

// Special: puts the next "status wore off" message in gStringVar4.
// VAR_RESULT is FALSE when there are no more messages.
void BufferNextStatusFadeMessage(void)
{
    gSpecialVar_Result = FALSE;
    for (u32 i = 0; i < PARTY_SIZE; i++)
    {
        const u8 *text;
        u32 status = sFadedStatus[i];

        if (status == STATUS1_NONE)
            continue;
        sFadedStatus[i] = STATUS1_NONE;

        if (status & STATUS1_SLEEP)
            text = sText_WokeUp;
        else if (status & STATUS1_FREEZE)
            text = sText_ThawedOut;
        else if (status & STATUS1_PSN_ANY)
            text = sText_PoisonWoreOff;
        else if (status & STATUS1_BURN)
            text = sText_BurnHealed;
        else if (status & STATUS1_PARALYSIS)
            text = sText_ParalysisWoreOff;
        else if (status & STATUS1_FROSTBITE)
            text = sText_FrostbiteHealed;
        else
            text = sText_NoLongerDrowsy;

        GetMonData(&gParties[B_TRAINER_PLAYER][i], MON_DATA_NICKNAME, gStringVar1);
        StringGet_Nickname(gStringVar1);
        StringExpandPlaceholders(gStringVar4, text);
        gSpecialVar_Result = TRUE;
        return;
    }
}
