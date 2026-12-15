#ifndef GUARD_TRACKER_MOVES_H
#define GUARD_TRACKER_MOVES_H

// Hack: move mechanics that follow the Pokémon Tracker's Gen III move effects.
// Engine code calls into these with small hooks marked "Hack: tracker moves".

struct DamageContext;

#define TRACKER_MULTI_HIT_MIN        3 // Multi-hit moves hit 3-5 times.
#define TRACKER_MULTI_HIT_MAX        5
#define TRACKER_RAPID_PUNCH_MIN      6 // Rapid Punches hits 6-10 times.
#define TRACKER_RAPID_PUNCH_MAX     10
#define TRACKER_WRAP_TURNS_MIN       3 // Binding moves last 3-5 turns.

void GetMultiHitRange(enum Move move, u32 *minHits, u32 *maxHits);
u32 TrackerMoveBasePower(struct DamageContext *ctx, u32 basePower);
bool32 TrackerTwinPulseDoubled(enum BattlerId battlerAtk);
bool32 TrackerMoveAlwaysHits(enum BattlerId battlerAtk, enum BattlerId battlerDef, enum Move move, u32 weather);
u32 GetBindingDamageDivisor(enum Move wrappedMove, bool32 bindingBand, bool32 inTerrain);
bool32 TrackerRoarFails(enum BattlerId battlerAtk, enum BattlerId battlerDef);
void TrackerOnHitByAttack(enum BattlerId battlerDef);

#define TRACKER_SMELLING_SALTS_TURNS 5
#define TRACKER_SHARPEN_MAX          3

// gTrackerStatusStringIds.
enum TrackerStatusMessage
{
    B_MSG_TRACKER_WITHDREW,
    B_MSG_TRACKER_SHARPENED,
    B_MSG_TRACKER_STATS_RESET,
    B_MSG_TRACKER_CHARGING,
    B_MSG_TRACKER_THORNS,
    B_MSG_TRACKER_BANANA_PEEL,
    B_MSG_TRACKER_FUTURE_GUARD,
    B_MSG_TRACKER_STATUS_COUNT,
};

bool32 TrackerStatusMove(enum BattlerId battlerAtk, enum BattlerId battlerDef, enum Move move, const u8 **jumpTo);
bool32 TrackerSmellingSalts(enum BattlerId battlerDef);
bool32 TrackerCureParalysis(enum BattlerId battler);
void TrackerHazeExtras(void);
enum Stat TrackerRedirectAttackingStatDrop(enum Move move, enum BattlerId battlerDef, enum Stat stat);
bool32 TrackerGrowthBoosted(enum BattlerId battler, bool32 sunny);
uq4_12_t TrackerDefenderDamageModifier(enum BattlerId battlerDef);
u32 TrackerSharpenDamage(enum BattlerId battlerDef, enum BattlerId battlerAtk);
void TrackerOnEscapePrevented(enum BattlerId battler, enum Move move);
u32 TrackerBideTurns(void);
enum BattlerId TrackerCelebrateBoost(enum BattlerId battlerAtk);

#define TRACKER_MUDDY_WATER_TURNS    5
#define TRACKER_FUTURE_GUARD_DELAY   2 // Future Guard protects two turns after it's used.

bool32 TrackerBeatUpAttack(enum BattlerId battlerAtk, u32 *atkStat, u8 *atkStage);
void TrackerRollPresent(void);
u32 TrackerPresentHealAmount(enum BattlerId battlerDef);
u32 TrackerUproarTurns(void);
bool32 TrackerMoveFailsOnTarget(enum BattlerId battlerDef, enum Move move);
uq4_12_t TrackerAttackerPowerModifier(enum BattlerId battlerAtk, enum Type moveType);
bool32 TrackerTwoTurnMoveSkipsCharge(enum BattlerId battlerAtk, enum Move move);
void TrackerRolloutEnded(enum BattlerId battler);
enum BattlerId TrackerGobbleUpAttacker(enum BattlerId battler);
void TrackerFutureGuardTurnStart(enum BattlerId battler);
void TrackerFutureGuardProtectPenalty(enum BattlerId battler);
s32 TrackerFutureGuardTurnsLeft(enum BattlerId battler);
u32 TrackerBananaPeelDamage(enum BattlerId battler, enum Ability ability, enum HoldEffect holdEffect);
bool32 TrackerMuddyWaterEndTurn(enum BattlerId battler);
bool32 TrackerSmellingSaltsEndTurn(enum BattlerId battler);

#endif // GUARD_TRACKER_MOVES_H
