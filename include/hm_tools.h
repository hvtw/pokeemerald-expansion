#ifndef GUARD_HM_TOOLS_H
#define GUARD_HM_TOOLS_H

#include "constants/hm_tools.h"

// Hack: key items that replace HMs (see src/hm_tools.c).
bool32 HMTools_FlashlightLightsCave(void);
bool32 HMTools_CanUseWailmerRaft(void);
void HMTools_OnSurfStart(u32 monId);
bool32 HMTools_IsOnWailmerRaft(void);
bool32 HMTools_PlayerHasToolForMove(enum Move move);
u32 HMTools_GetPrice(u32 tool);
u32 HMTools_GetBadgesNeeded(u32 tool);
enum Item HMTools_GetItem(u32 tool);
void HMToolShop_Prepare(void);
void HMToolShop_Pay(void);
void HMToolShop_AnythingLeft(void);

#endif // GUARD_HM_TOOLS_H
