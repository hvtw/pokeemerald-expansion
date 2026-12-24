#ifndef GUARD_INCUBATOR_H
#define GUARD_INCUBATOR_H

// Hack: the Incubator key item (see src/incubator.c).
bool32 Incubator_HasEgg(void);
bool32 Incubator_CountEggCycle(void);
bool32 Incubator_TryStartHatch(void);
bool32 Incubator_IsEggHatching(void);
u32 Incubator_CountPartyEggs(void);
bool32 Incubator_PutEggIn(void);
bool32 Incubator_TakeEggOut(void);
void Incubator_BufferEggState(void);
void Incubator_PrepareHatch(void);
bool32 Incubator_FinishHatch(void);

#endif // GUARD_INCUBATOR_H
