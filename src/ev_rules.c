#include "global.h"
#include "ev_rules.h"
#include "item.h"
#include "pokemon.h"
#include "constants/hold_effects.h"

// Hack: EV rules. Each stat's EVs stop at EV_UNBRACED_CAP unless the Pokémon holds the
// Power item for that stat (Power Weight = HP, Bracer = Attack, Belt = Defense,
// Lens = Sp. Atk, Band = Sp. Def, Anklet = Speed); then they go up to MAX_PER_STAT_EVS.

u32 GetEVCapForHeldItem(enum Item heldItem, enum Stat stat)
{
    if (GetItemHoldEffect(heldItem) == HOLD_EFFECT_POWER_ITEM && GetItemSecondaryId(heldItem) == stat)
        return MAX_PER_STAT_EVS;
    return EV_UNBRACED_CAP;
}

u32 GetMonEVCap(struct Pokemon *mon, enum Stat stat)
{
    return GetEVCapForHeldItem(GetMonData(mon, MON_DATA_HELD_ITEM), stat);
}

void SetBoxMonEV(struct BoxPokemon *boxMon, enum Stat stat, u32 value)
{
    u8 low;
    u32 high;

    if (value > MAX_PER_STAT_EVS)
        value = MAX_PER_STAT_EVS;
    low = value & 0xFF;
    high = value >> 8;
    SetBoxMonData(boxMon, MON_DATA_HP_EV + stat, &low); // Also clears the 9th bit.
    SetBoxMonData(boxMon, MON_DATA_HP_EV_HIGH_BIT + stat, &high);
}

void SetMonEV(struct Pokemon *mon, enum Stat stat, u32 value)
{
    SetBoxMonEV(&mon->box, stat, value);
}

void SetMonEVsFromTrainerData(struct Pokemon *mon, const u16 *ev)
{
    SetMonEV(mon, STAT_HP, ev[0]);
    SetMonEV(mon, STAT_ATK, ev[1]);
    SetMonEV(mon, STAT_DEF, ev[2]);
    SetMonEV(mon, STAT_SPATK, ev[3]);
    SetMonEV(mon, STAT_SPDEF, ev[4]);
    SetMonEV(mon, STAT_SPEED, ev[5]);
}
