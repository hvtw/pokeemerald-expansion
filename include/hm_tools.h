#ifndef GUARD_HM_TOOLS_H
#define GUARD_HM_TOOLS_H

#include "constants/hm_tools.h"

// Hack: key items that replace HMs (see src/hm_tools.c).
bool32 HMTools_FlashlightLightsCave(void);
bool32 HMTools_CanUseWailmerRaft(void);
void HMTools_OnSurfStart(u32 monId);
bool32 HMTools_IsOnWailmerRaft(void);
bool32 HMTools_HasRaftDiveKit(void);
void HMTools_OnDiveStart(u32 monId);
bool32 HMTools_IsDivingOnRaft(void);
bool32 HMTools_CanTryDive(bool32 fieldMoveUnlocked);
bool32 HMTools_CanTrySurface(bool32 fieldMoveUnlocked);
u16 HMTools_GetUnderwaterGraphicsId(u16 graphicsId);
bool32 HMTools_PlayerHasToolForMove(enum Move move);
u32 HMTools_GetBadgesNeeded(u32 tool);
enum Item HMTools_GetItem(u32 tool);
u32 HMToolShop_GetStockedCount(u32 badges);
void HMToolShop_CountStocked(void);
bool32 HMToolShop_CanFitDiveKit(u32 badges);
void HMToolShop_CheckDiveKit(void);

#endif // GUARD_HM_TOOLS_H
