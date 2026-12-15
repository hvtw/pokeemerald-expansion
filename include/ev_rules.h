#ifndef GUARD_EV_RULES_H
#define GUARD_EV_RULES_H

// Hack: EV rules (see CLAUDE.md). A stat's EVs can't go past EV_UNBRACED_CAP unless the
// Pokémon holds that stat's Power item ("brace"); with it they go up to MAX_PER_STAT_EVS.
// MAX_PER_STAT_EVS and MAX_TOTAL_EVS live in include/constants/pokemon.h.
#define EV_UNBRACED_CAP 100

// EVs are 9 bits: the low 8 in PokemonSubstruct2 and the 9th in PokemonSubstruct1.
// SetMonData(MON_DATA_*_EV) only writes the low 8 bits (and clears the 9th), so
// upstream callers that pass u8 values keep working; use these for larger values.
void SetMonEV(struct Pokemon *mon, enum Stat stat, u32 value);
void SetBoxMonEV(struct BoxPokemon *boxMon, enum Stat stat, u32 value);
// Sets all six EVs from trainer data, which is in Showdown order (HP, Atk, Def, SpA, SpD, Spe).
void SetMonEVsFromTrainerData(struct Pokemon *mon, const u16 *ev);
u32 GetMonEVCap(struct Pokemon *mon, enum Stat stat);
enum Item GetMonPowerItemForStat(struct Pokemon *mon, enum Stat stat);
u32 GetEVCapForHeldItem(enum Item heldItem, enum Stat stat);

// Wild Pokémon have 0 to WILD_MON_EVS_PER_LEVEL × level EVs in each stat, at most
// WILD_MON_MAX_RANDOM_EVS (reached at Lv. 50), so low-level Pokémon have few. A species whose
// evolution needed a maxed stat (IF_MAX_EV, e.g. Machamp's Attack) has that stat at
// MAX_PER_STAT_EVS, as it must have had them to evolve.
#define WILD_MON_MAX_RANDOM_EVS 100
#define WILD_MON_EVS_PER_LEVEL 2
u32 GetWildMonMaxRandomEVs(u32 level);
void GiveWildMonEVs(struct Pokemon *mon);
u32 GetEvolutionMaxedEVStats(enum Species species);

#endif // GUARD_EV_RULES_H
