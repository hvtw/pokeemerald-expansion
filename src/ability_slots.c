#include "global.h"
#include "ability_slots.h"
#include "pokemon.h"
#include "constants/abilities.h"

// Ability slots.
//
// Instead of having one ability picked from its species' list, a Pokémon has
// every ability its species lists, one per slot (I-III), and all of them are
// active at once. A species may leave slots empty (ABILITY_NONE); for example
// Treecko only has Overgrow, while Sceptile has Overgrow, Run Away and
// Sharpness. Slot data comes from the Pokémon Tracker (tools/tracker_import).

bool32 SpeciesHasAbility(enum Species species, enum Ability ability)
{
    if (ability == ABILITY_NONE)
        return FALSE;

    for (u32 i = 0; i < NUM_ABILITY_SLOTS; i++)
    {
        if (GetSpeciesAbility(species, i) == ability)
            return TRUE;
    }
    return FALSE;
}

bool32 MonHasAbility(struct Pokemon *mon, enum Ability ability)
{
    return SpeciesHasAbility(GetMonData(mon, MON_DATA_SPECIES), ability);
}

bool32 BoxMonHasAbility(struct BoxPokemon *boxMon, enum Ability ability)
{
    return SpeciesHasAbility(GetBoxMonData(boxMon, MON_DATA_SPECIES), ability);
}

// abilities is a list ending in ABILITY_NONE.
bool32 MonHasAnyAbility(struct Pokemon *mon, const enum Ability *abilities)
{
    for (u32 i = 0; abilities[i] != ABILITY_NONE; i++)
    {
        if (MonHasAbility(mon, abilities[i]))
            return TRUE;
    }
    return FALSE;
}
