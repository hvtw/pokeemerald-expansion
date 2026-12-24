#ifndef GUARD_MP_H
#define GUARD_MP_H

// MP system: Pokémon have a single MP pool instead of per-move PP.
// Every move costs MP to use; see src/mp.c for how costs are worked out.

#define MP_PER_LEVEL_FINAL           20 // Base max MP = level * this for fully evolved and single-stage Pokémon,
#define MP_PER_LEVEL_ONE_EVO_LEFT    15 // this for Pokémon with one evolution left,
#define MP_PER_LEVEL_TWO_EVOS_LEFT   10 // and this for Pokémon with two evolutions left.
#define MP_MAX_STORED              4095 // The most current MP a Pokémon can store (12 bits).
#define MAX_MP_UPS                    5 // MP Up can be used this many times per Pokémon.
#define MP_UP_PERCENT                10 // Each MP Up raises max MP by this % of the base max MP.
#define MAX_PP_DOWNS                  5 // PP Down (the old PP Up) can be used this many times per move.
#define PP_UP_COST_REDUCTION_PERCENT 10 // Each PP Down on a move cuts its MP cost by this % (PP Min = all 5).
#define ETHER_MP_RESTORE              100 // Ether restores this much MP (a fixed amount, like potions),
#define SUPER_ETHER_MP_RESTORE        300 // Super Ether this much,
#define HYPER_ETHER_MP_RESTORE        700 // and Hyper Ether this much; Max Ether restores all of it.
#define LEPPA_BERRY_MP_RESTORE        100 // A Leppa Berry restores as much as an Ether; a held one is eaten when MP is
#define LEPPA_BERRY_MP_PERCENT         50 // at or below this % of max MP.
#define MP_COST_FROM_PP_BASE         35 // MP cost = MP_COST_FROM_PP_BASE - the move's original PP (minimum 1).
#define STAB_MP_COST_PERCENT        50 // Moves that share a type with the user cost this % of their MP (rounded down).
#define TEST_DEFAULT_MP   MP_MAX_STORED // Tests: MP given to Pokémon whose MP isn't set with MP(n). The most MP can store.

u32 GetSpeciesEvolutionsLeft(enum Species species);
u32 GetMaxMP(enum Species species, u32 level, u32 mpUps);
void RaiseMPAfterEvolution(struct Pokemon *mon, u32 oldMaxMP);
u32 GetMonMaxMP(struct Pokemon *mon);
u32 GetBoxMonMaxMP(struct BoxPokemon *boxMon);
void BoxMonRestoreMP(struct BoxPokemon *boxMon);

u32 GetMoveBaseMPCost(enum Move move);
u32 GetMoveMPCost(enum Move move, u32 ppDowns);
u32 ApplyStabMPDiscount(u32 cost);
bool32 IsSpeciesStabMove(enum Species species, enum Move move);
u32 GetMonMoveMPCost(enum Species species, enum Move move, u32 ppDowns);
u32 GetBattlerMovePPDowns(enum BattlerId battler, u32 moveIndex);
u32 GetBattlerMoveMPCost(enum BattlerId battler, u32 moveIndex);
bool32 CanBattlerAffordMove(enum BattlerId battler, u32 moveIndex);
void SpendBattlerMP(enum BattlerId battler, u32 moveIndex);
void RestoreBattlerMP(enum BattlerId battler, u32 amount);

// PP Downs on a move (0 to MAX_PP_DOWNS). The count's low 2 bits are the move's slot in
// MON_DATA_PP_BONUSES (the old PP Up count); the 3rd bit is in MON_DATA_PP_DOWNS_HIGH.
u32 GetPPDowns(u32 ppBonuses, u32 ppDownsHigh, u32 moveIndex);
u32 GetBoxMonMovePPDowns(struct BoxPokemon *boxMon, u32 moveIndex);
void SetBoxMonMovePPDowns(struct BoxPokemon *boxMon, u32 moveIndex, u32 ppDowns);
// Keep the 3rd bit with its move when moves are swapped, forgotten or shifted.
void SwapBoxMonPPDownsHigh(struct BoxPokemon *boxMon, u32 moveIndex1, u32 moveIndex2);
void ClearBoxMonPPDownsHigh(struct BoxPokemon *boxMon, u32 moveIndex);
void ShiftBoxMonPPDownsHighDown(struct BoxPokemon *boxMon);

// MP items: Ether / Max Ether / Leppa Berry restore MP, MP Up / MP Max (the old Elixir / Max Elixir) raise
// max MP, PP Down / PP Min (the old PP Up / PP Max) lower one move's MP cost.
bool32 IsMPItem(enum Item item);
bool32 UseMPItem(struct Pokemon *mon, enum Item item, u32 moveIndex);
bool32 CanMPItemHaveEffect(struct Pokemon *mon, enum Item item, u32 moveIndex);
void GetMPItemMessage(struct Pokemon *mon, enum Item item, u32 moveIndex);

// Battle MP bar (src/battle_mp_bar.c).
void CreateBattlerMPBar(enum BattlerId battler, u8 healthboxSpriteId);

#endif // GUARD_MP_H
