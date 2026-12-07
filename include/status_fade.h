#ifndef GUARD_STATUS_FADE_H
#define GUARD_STATUS_FADE_H

// Hack: every STATUS_FADE_STEPS steps, each party Pokémon's major status
// (poison, burn, paralysis, sleep, freeze, frostbite, drowsy) has a
// STATUS_FADE_CHANCE percent chance to wear off.
#define STATUS_FADE_STEPS  100
#define STATUS_FADE_CHANCE 20

void TryFadePartyStatusesOnStep(void);
bool32 HasPendingStatusFadeMessage(void);
void BufferNextStatusFadeMessage(void);

#endif // GUARD_STATUS_FADE_H
