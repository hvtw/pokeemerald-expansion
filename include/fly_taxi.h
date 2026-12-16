#ifndef GUARD_FLY_TAXI_H
#define GUARD_FLY_TAXI_H

#include "constants/fly_taxi.h"

// Hack: the Fly Taxi (see src/fly_taxi.c).
u32 FlyTaxi_GetFare(void);
bool32 FlyTaxi_IsDestination(u32 stand, u32 from, u32 badges);
u32 FlyTaxi_GetStandAtMapsec(u32 mapSec);
bool32 FlyTaxi_IsChoosing(void);
u8 FlyTaxi_FilterMapsecType(u32 mapSec, u8 type);
bool32 FlyTaxi_CanFlyToMapsec(u32 mapSec);
void FlyTaxi_EndChoosing(u32 mapSec, bool32 chose);
bool32 FlyTaxi_RecordRide(u32 stand);
void FlyTaxi_GetStandInfo(void);
void FlyTaxi_GetBirdInfo(void);
void FlyTaxi_HasDestination(void);
void FlyTaxi_CanAfford(void);
void FlyTaxi_ChooseDestination(void);
void FlyTaxi_PayAndRecordRide(void);
void FlyTaxi_StartFlight(void);

#endif // GUARD_FLY_TAXI_H
