#include "global.h"
#include "ev_rules.h"
#include "item.h"
#include "pokemon.h"
#include "random.h"
#include "constants/hold_effects.h"
#include "tail_bundle.h"

// Hack: EV rules. Each stat's EVs stop at EV_UNBRACED_CAP unless the Pokémon holds the
// Power item for that stat (Power Weight = HP, Bracer = Attack, Belt = Defense,
// Lens = Sp. Atk, Band = Sp. Def, Anklet = Speed); then they go up to MAX_PER_STAT_EVS.

u32 GetEVCapForHeldItem(enum Item heldItem, enum Stat stat)
{
    if (GetItemHoldEffect(heldItem) == HOLD_EFFECT_POWER_ITEM && GetItemSecondaryId(heldItem) == stat)
        return MAX_PER_STAT_EVS;
    return EV_UNBRACED_CAP;
}

// Hack: Tail Bundle. The Pokémon's Power item for this stat in any held item slot,
// or its slot I item if it has none.
enum Item GetMonPowerItemForStat(struct Pokemon *mon, enum Stat stat)
{
    for (u32 slot = 0; slot < MAX_HELD_ITEMS; slot++)
    {
        enum Item item = GetMonHeldItemInSlot(mon, slot);
        if (GetItemHoldEffect(item) == HOLD_EFFECT_POWER_ITEM && GetItemSecondaryId(item) == stat)
            return item;
    }
    return GetMonData(mon, MON_DATA_HELD_ITEM);
}

u32 GetMonEVCap(struct Pokemon *mon, enum Stat stat)
{
    return GetEVCapForHeldItem(GetMonPowerItemForStat(mon, stat), stat);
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

// Returns a bit per stat (1 << STAT_*) for every stat some evolution on the way to
// this species required to be maxed (IF_MAX_EV), counting every earlier stage.
u32 GetEvolutionMaxedEVStats(enum Species species)
{
    u32 stats = 0;
    u32 steps;

    // The step limit guards against evolution loops in the data.
    for (steps = 0; steps < 4; steps++)
    {
        enum Species preEvo = GetSpeciesPreEvolution(species);
        const struct Evolution *evolutions;
        u32 i, j;

        if (preEvo == SPECIES_NONE)
            break;
        evolutions = GetSpeciesEvolutions(preEvo);
        for (i = 0; evolutions != NULL && evolutions[i].method != EVOLUTIONS_END; i++)
        {
            const struct EvolutionParam *params = evolutions[i].params;

            if (SanitizeSpeciesId(evolutions[i].targetSpecies) != species)
                continue;
            for (j = 0; params != NULL && params[j].condition != CONDITIONS_END; j++)
            {
                if (params[j].condition == IF_MAX_EV)
                    stats |= 1u << params[j].arg1;
            }
        }
        species = preEvo;
    }
    return stats;
}

u32 GetWildMonMaxRandomEVs(u32 level)
{
    return min(level * WILD_MON_EVS_PER_LEVEL, WILD_MON_MAX_RANDOM_EVS);
}

void GiveWildMonEVs(struct Pokemon *mon)
{
    u32 maxedStats = GetEvolutionMaxedEVStats(GetMonData(mon, MON_DATA_SPECIES));
    u32 maxRandom = GetWildMonMaxRandomEVs(GetMonData(mon, MON_DATA_LEVEL));
    enum Stat stat;

    for (stat = STAT_HP; stat < NUM_STATS; stat++)
    {
        if (maxedStats & (1u << stat))
            SetMonEV(mon, stat, MAX_PER_STAT_EVS);
        else
            SetMonEV(mon, stat, Random() % (maxRandom + 1));
    }
    CalculateMonStats(mon);
}
