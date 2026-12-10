#include "global.h"
#include "event_data.h"
#include "ev_rules.h"
#include "ev_training.h"
#include "money.h"
#include "party_menu.h"
#include "pokemon.h"
#include "string_util.h"
#include "constants/opponents.h"
#include "constants/pokemon.h"

// Hack: Trainer Hill training room. The player picks a Pokémon (VAR_0x8004), a stat
// (VAR_0x8005) and an amount (VAR_0x8006), and pays per EV. Paid training doesn't need
// the stat's Power item; it goes up to the per-stat and total EV caps (300 / 1000) and
// is gated by level: up to 100 EVs at any level, 101-199 from Lv. 20 and 200+ from Lv. 40.

u32 GetEVTrainingLevelCap(u32 level)
{
    if (level >= EV_TRAINING_LEVEL_HIGH)
        return MAX_PER_STAT_EVS;
    if (level >= EV_TRAINING_LEVEL_MID)
        return EV_TRAINING_HIGH_EVS - 1;
    return EV_TRAINING_LOW_EVS;
}

static u32 GetMonEVTotal(struct Pokemon *mon)
{
    u32 total = 0;
    for (enum Stat stat = 0; stat < NUM_STATS; stat++)
        total += GetMonData(mon, MON_DATA_HP_EV + stat);
    return total;
}

u32 GetEVTrainingAmount(struct Pokemon *mon, enum Stat stat, u32 requested, u32 money, u32 *result)
{
    u32 current = GetMonData(mon, MON_DATA_HP_EV + stat);
    u32 levelCap = GetEVTrainingLevelCap(GetMonData(mon, MON_DATA_LEVEL));
    u32 total = GetMonEVTotal(mon);
    u32 amount = requested;

    *result = EV_TRAINING_OK;
    if (GetMonData(mon, MON_DATA_IS_EGG))
    {
        *result = EV_TRAINING_EGG;
        return 0;
    }
    // Check the blocking reasons in the order the player can fix them.
    if (current >= levelCap)
        *result = EV_TRAINING_LEVEL_TOO_LOW;
    else if (total >= MAX_TOTAL_EVS)
        *result = EV_TRAINING_TOTAL_FULL;
    else if (money < EV_TRAINING_COST_PER_EV)
        *result = EV_TRAINING_NO_MONEY;
    if (*result != EV_TRAINING_OK)
        return 0;

    amount = min(amount, levelCap - current);
    amount = min(amount, MAX_TOTAL_EVS - total);
    amount = min(amount, money / EV_TRAINING_COST_PER_EV);
    return amount;
}

// Sets VAR_RESULT to an EV_TRAINING_* code and VAR_0x8006 to the EVs that will be bought.
// Buffers: STR_VAR_1 nickname, STR_VAR_2 amount (or the level needed), STR_VAR_3 cost.
void EVTraining_Prepare(void)
{
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][gSpecialVar_0x8004];
    u32 result;
    u32 amount = GetEVTrainingAmount(mon, gSpecialVar_0x8005, gSpecialVar_0x8006,
                                     GetMoney(&gSaveBlock1Ptr->money), &result);

    GetMonNickname(mon, gStringVar1);
    gSpecialVar_0x8006 = amount;
    if (result == EV_TRAINING_LEVEL_TOO_LOW)
    {
        u32 neededLevel = GetMonData(mon, MON_DATA_HP_EV + gSpecialVar_0x8005) < EV_TRAINING_HIGH_EVS - 1
                        ? EV_TRAINING_LEVEL_MID : EV_TRAINING_LEVEL_HIGH;
        ConvertIntToDecimalStringN(gStringVar2, neededLevel, STR_CONV_MODE_LEFT_ALIGN, 3);
    }
    else
    {
        ConvertIntToDecimalStringN(gStringVar2, amount, STR_CONV_MODE_LEFT_ALIGN, 3);
    }
    ConvertIntToDecimalStringN(gStringVar3, amount * EV_TRAINING_COST_PER_EV, STR_CONV_MODE_LEFT_ALIGN, 7);
    gSpecialVar_Result = result;
}

void EVTraining_Apply(void)
{
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][gSpecialVar_0x8004];
    enum Stat stat = gSpecialVar_0x8005;

    RemoveMoney(&gSaveBlock1Ptr->money, gSpecialVar_0x8006 * EV_TRAINING_COST_PER_EV);
    SetMonEV(mon, stat, GetMonData(mon, MON_DATA_HP_EV + stat) + gSpecialVar_0x8006);
    CalculateMonStats(mon);
}

bool32 IsEVSparringTrainer(u32 trainerId)
{
    return trainerId >= TRAINER_EV_HP && trainerId <= TRAINER_EV_SPEED;
}
