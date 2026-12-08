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
bool32 TrackerMoveAlwaysHits(enum BattlerId battlerAtk, enum BattlerId battlerDef, enum Move move, u32 weather);
u32 GetBindingDamageDivisor(enum Move wrappedMove, bool32 bindingBand);
bool32 TrackerRoarFails(enum BattlerId battlerAtk, enum BattlerId battlerDef);
void TrackerOnHitByAttack(enum BattlerId battlerDef);

#endif // GUARD_TRACKER_MOVES_H
