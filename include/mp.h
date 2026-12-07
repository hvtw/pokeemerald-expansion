#ifndef GUARD_MP_H
#define GUARD_MP_H

// MP system: Pokémon have a single MP pool instead of per-move PP.
// Every move costs MP to use; see src/mp.c for how costs are worked out.

#define MP_PER_LEVEL                 10 // Base max MP = level * MP_PER_LEVEL.
#define MAX_MP_UPS                    5 // MP Up can be used this many times per Pokémon.
#define MP_UP_PERCENT                10 // Each MP Up raises max MP by this % of the base max MP.
#define PP_UP_COST_REDUCTION_PERCENT 10 // Each PP Up on a move cuts its MP cost by this %.
#define MP_COST_FROM_PP_BASE         35 // MP cost = MP_COST_FROM_PP_BASE - the move's original PP (minimum 1).
#define MP_STEP_REGEN_STEPS          10 // Party MP is restored once every this many steps.
#define MP_STEP_REGEN                 1 // MP each party Pokémon regains each time.
#define MP_STEP_REGEN_LEAD            2 // MP the lead Pokémon regains instead.
#define STAB_MP_COST_PERCENT        50 // Moves that share a type with the user cost this % of their MP (rounded down).
#define TEST_DEFAULT_MP            2047 // Tests: MP given to Pokémon whose MP isn't set with MP(n). The most MP can store.

u32 GetMaxMP(u32 level, u32 mpUps);
u32 GetMonMaxMP(struct Pokemon *mon);
u32 GetBoxMonMaxMP(struct BoxPokemon *boxMon);
void BoxMonRestoreMP(struct BoxPokemon *boxMon);
void RestorePartyMPOnStep(void);

u32 GetMoveBaseMPCost(enum Move move);
u32 GetMoveMPCost(enum Move move, u8 ppBonuses, u32 moveIndex);
u32 ApplyStabMPDiscount(u32 cost);
bool32 IsSpeciesStabMove(enum Species species, enum Move move);
u32 GetMonMoveMPCost(enum Species species, enum Move move, u8 ppBonuses, u32 moveIndex);
u32 GetBattlerMoveMPCost(enum BattlerId battler, u32 moveIndex);
bool32 CanBattlerAffordMove(enum BattlerId battler, u32 moveIndex);
void SpendBattlerMP(enum BattlerId battler, u32 moveIndex);

// Battle MP bar (src/battle_mp_bar.c).
void CreateBattlerMPBar(enum BattlerId battler, u8 healthboxSpriteId);

#endif // GUARD_MP_H
