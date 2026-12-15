#ifndef GUARD_DELAY_H
#define GUARD_DELAY_H

// Hack: the Delay ability (Slowpoke line, per the Pokémon Tracker). All damage a Pokémon with Delay
// takes during the turn is held back and taken all at once at the end of the turn. HP the Pokémon
// pays itself (Substitute, Belly Drum, Curse, Pain Split...) isn't held back, and damage during the
// end-of-turn effects (poison, weather...) is taken at once. If the Pokémon leaves the field or the
// battle ends before the end of the turn, the held-back damage is taken then (by the party Pokémon).
// Engine code calls into these with small "Hack: Delay" hooks.

bool32 ShouldDelayDamage(enum BattlerId battler, s32 damage);
void StoreDelayedDamage(enum BattlerId battler, s32 damage);
bool32 ShouldAnnounceDelay(enum BattlerId battler);
bool32 TryTakeDelayedDamage(enum BattlerId battler);
void EndDelayEndOfTurn(void);
void TakeDelayedDamageOffField(enum BattlerId battler);

#endif // GUARD_DELAY_H
