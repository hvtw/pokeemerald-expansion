#include "global.h"
#include "event_data.h"
#include "pokemon.h"
#include "random.h"
#include "status_fade.h"
#include "constants/vars.h"

// Hack: statuses wear off over time while walking (see include/status_fade.h).
void TryFadePartyStatusesOnStep(void)
{
    u16 *steps = GetVarPointer(VAR_STATUS_FADE_STEP_COUNTER);

    if (++(*steps) < STATUS_FADE_STEPS)
        return;
    *steps = 0;

    for (u32 i = 0; i < PARTY_SIZE; i++)
    {
        struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][i];
        u32 status = STATUS1_NONE;

        if (GetMonData(mon, MON_DATA_SPECIES) == SPECIES_NONE || GetMonData(mon, MON_DATA_IS_EGG))
            continue;
        if (GetMonData(mon, MON_DATA_STATUS) == STATUS1_NONE)
            continue;
        if (Random() % 100 < STATUS_FADE_CHANCE)
            SetMonData(mon, MON_DATA_STATUS, &status);
    }
}
