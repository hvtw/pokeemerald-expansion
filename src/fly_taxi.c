// Hack: the Fly Taxi, which replaces Fly (user's design). A stand in each of
// nine cities (a kiosk beside the Pokémon Center, its attendant and their
// bird) flies the player to another stand for a fare: ¥1000, or ¥500 after the
// tenth ride. It opens with the first badge; until the eighth, it only goes to
// cities the player has visited. The destination is picked on Fly's region
// map, limited to the taxi stands, and the player lands at the destination's
// Pokémon Center, where Fly lands. Fly's animation is used, without a party
// Pokémon coming out. Stands ridden to are recorded for a future reward.
#include "global.h"
#include "event_data.h"
#include "field_effect.h"
#include "fly_taxi.h"
#include "main.h"
#include "money.h"
#include "overworld.h"
#include "palette.h"
#include "pokemon.h"
#include "random_battle.h"
#include "region_map.h"
#include "script.h"
#include "string_util.h"
#include "task.h"
#include "constants/flags.h"
#include "constants/region_map_sections.h"
#include "constants/species.h"

struct FlyTaxiStand
{
    u16 mapSec;
    u16 visitedFlag;
    u16 species; // The stand's bird.
    const u8 *birdCall; // What it says when talked to.
    u8 mapGroup;
    u8 mapNum;
    u8 x, y;     // Where the player lands: in front of the Pokémon Center, Fly's spot.
};

static const struct FlyTaxiStand sFlyTaxiStands[FLY_TAXI_COUNT] =
{
    [FLY_TAXI_RUSTBORO]    = { MAPSEC_RUSTBORO_CITY,    FLAG_VISITED_RUSTBORO_CITY,    SPECIES_SKARMORY, COMPOUND_STRING("Skaaarr!"), MAP_GROUP(MAP_RUSTBORO_CITY),    MAP_NUM(MAP_RUSTBORO_CITY), 16, 39 },
    [FLY_TAXI_SLATEPORT]   = { MAPSEC_SLATEPORT_CITY,   FLAG_VISITED_SLATEPORT_CITY,   SPECIES_PELIPPER, COMPOUND_STRING("Peli-peliii!"), MAP_GROUP(MAP_SLATEPORT_CITY),   MAP_NUM(MAP_SLATEPORT_CITY), 19, 20 },
    [FLY_TAXI_MAUVILLE]    = { MAPSEC_MAUVILLE_CITY,    FLAG_VISITED_MAUVILLE_CITY,    SPECIES_SKARMORY, COMPOUND_STRING("Skaaarr!"), MAP_GROUP(MAP_MAUVILLE_CITY),    MAP_NUM(MAP_MAUVILLE_CITY), 22,  6 },
    [FLY_TAXI_FORTREE]     = { MAPSEC_FORTREE_CITY,     FLAG_VISITED_FORTREE_CITY,     SPECIES_TROPIUS, COMPOUND_STRING("Troooo…"), MAP_GROUP(MAP_FORTREE_CITY),     MAP_NUM(MAP_FORTREE_CITY),  5,  7 },
    [FLY_TAXI_LILYCOVE]    = { MAPSEC_LILYCOVE_CITY,    FLAG_VISITED_LILYCOVE_CITY,    SPECIES_ALTARIA, COMPOUND_STRING("Altaa~ria~!"), MAP_GROUP(MAP_LILYCOVE_CITY),    MAP_NUM(MAP_LILYCOVE_CITY), 24, 15 },
    [FLY_TAXI_MOSSDEEP]    = { MAPSEC_MOSSDEEP_CITY,    FLAG_VISITED_MOSSDEEP_CITY,    SPECIES_XATU, COMPOUND_STRING("…Xa…tu."), MAP_GROUP(MAP_MOSSDEEP_CITY),    MAP_NUM(MAP_MOSSDEEP_CITY), 28, 17 },
    [FLY_TAXI_SOOTOPOLIS]  = { MAPSEC_SOOTOPOLIS_CITY,  FLAG_VISITED_SOOTOPOLIS_CITY,  SPECIES_PELIPPER, COMPOUND_STRING("Peli-peliii!"), MAP_GROUP(MAP_SOOTOPOLIS_CITY),  MAP_NUM(MAP_SOOTOPOLIS_CITY), 43, 32 },
    [FLY_TAXI_PETALBURG]   = { MAPSEC_PETALBURG_CITY,   FLAG_VISITED_PETALBURG_CITY,   SPECIES_SWELLOW, COMPOUND_STRING("Swelloo!"), MAP_GROUP(MAP_PETALBURG_CITY),   MAP_NUM(MAP_PETALBURG_CITY), 20, 17 },
    [FLY_TAXI_EVER_GRANDE] = { MAPSEC_EVER_GRANDE_CITY, FLAG_VISITED_EVER_GRANDE_CITY, SPECIES_SWELLOW, COMPOUND_STRING("Swelloo!"), MAP_GROUP(MAP_EVER_GRANDE_CITY), MAP_NUM(MAP_EVER_GRANDE_CITY), 27, 49 },
};

// The stand the player is choosing a destination from, while the region map
// is open for the taxi.
static EWRAM_DATA bool8 sChoosing = FALSE;
static EWRAM_DATA u8 sFrom = 0;

u32 FlyTaxi_GetFare(void)
{
    return VarGet(VAR_FLY_TAXI_RIDES) >= FLY_TAXI_PASS_RIDES ? FLY_TAXI_PASS_FARE : FLY_TAXI_FARE;
}

// Whether the taxi at stand `from` flies to `stand`: not to itself, and only to
// visited cities until the player has FLY_TAXI_ANYWHERE_BADGES badges.
bool32 FlyTaxi_IsDestination(u32 stand, u32 from, u32 badges)
{
    if (stand >= FLY_TAXI_COUNT || stand == from)
        return FALSE;
    return badges >= FLY_TAXI_ANYWHERE_BADGES || FlagGet(sFlyTaxiStands[stand].visitedFlag);
}

u32 FlyTaxi_GetStandAtMapsec(u32 mapSec)
{
    for (u32 i = 0; i < FLY_TAXI_COUNT; i++)
    {
        if (sFlyTaxiStands[i].mapSec == mapSec)
            return i;
    }
    return FLY_TAXI_NONE;
}

bool32 FlyTaxi_IsChoosing(void)
{
    return sChoosing;
}

static bool32 IsDestinationMapsec(u32 mapSec)
{
    return FlyTaxi_IsDestination(FlyTaxi_GetStandAtMapsec(mapSec), sFrom, GetPlayerBadgeCount());
}

// The region map while choosing a taxi destination: only taxi stands can be
// picked.
u8 FlyTaxi_FilterMapsecType(u32 mapSec, u8 type)
{
    if (!sChoosing)
        return type;
    if (FlyTaxi_GetStandAtMapsec(mapSec) != FLY_TAXI_NONE)
        return IsDestinationMapsec(mapSec) ? MAPSECTYPE_CITY_CANFLY : MAPSECTYPE_CITY_CANTFLY;
    if (type == MAPSECTYPE_CITY_CANFLY)
        return MAPSECTYPE_CITY_CANTFLY;
    if (type == MAPSECTYPE_BATTLE_FRONTIER)
        return MAPSECTYPE_ROUTE;
    return type;
}

// While choosing a taxi destination, a city's fly icon is lit (pink) only if
// the taxi flies there; every other city is greyed out.
bool32 FlyTaxi_CanFlyToMapsec(u32 mapSec)
{
    return IsDestinationMapsec(mapSec);
}

// Called when the region map closes: back to the stand's script with
// VAR_RESULT = the chosen stand, or FLY_TAXI_NONE.
void FlyTaxi_EndChoosing(u32 mapSec, bool32 chose)
{
    gSpecialVar_Result = chose ? FlyTaxi_GetStandAtMapsec(mapSec) : FLY_TAXI_NONE;
    sChoosing = FALSE;
    SetMainCallback2(CB2_ReturnToFieldContinueScriptPlayMapMusic);
}

// Counts a ride to `stand`. Returns whether it earned the cheaper fare.
bool32 FlyTaxi_RecordRide(u32 stand)
{
    u32 rides = VarGet(VAR_FLY_TAXI_RIDES);

    if (stand < FLY_TAXI_COUNT)
        VarSet(VAR_FLY_TAXI_STANDS_RIDDEN, VarGet(VAR_FLY_TAXI_STANDS_RIDDEN) | (1 << stand));
    if (rides < 0xFFFF)
        VarSet(VAR_FLY_TAXI_RIDES, rides + 1);
    return rides + 1 == FLY_TAXI_PASS_RIDES;
}

// Special, VAR_0x8004 = the stand. STR_VAR_1 = its bird, STR_VAR_2 = the fare,
// VAR_RESULT = whether the taxi is open.
void FlyTaxi_GetStandInfo(void)
{
    StringCopy(gStringVar1, GetSpeciesName(sFlyTaxiStands[gSpecialVar_0x8004].species));
    ConvertIntToDecimalStringN(gStringVar2, FlyTaxi_GetFare(), STR_CONV_MODE_LEFT_ALIGN, 6);
    gSpecialVar_Result = GetPlayerBadgeCount() >= FLY_TAXI_BADGES;
}

// Special, VAR_0x8004 = the stand. Its bird: VAR_0x8005 = the species,
// STR_VAR_1 = its name, STR_VAR_2 = what it says.
void FlyTaxi_GetBirdInfo(void)
{
    const struct FlyTaxiStand *stand = &sFlyTaxiStands[gSpecialVar_0x8004];

    gSpecialVar_0x8005 = stand->species;
    StringCopy(gStringVar1, GetSpeciesName(stand->species));
    StringCopy(gStringVar2, stand->birdCall);
}

// Special, VAR_0x8004 = the stand. VAR_RESULT = whether it flies anywhere yet.
void FlyTaxi_HasDestination(void)
{
    u32 badges = GetPlayerBadgeCount();

    gSpecialVar_Result = FALSE;
    for (u32 i = 0; i < FLY_TAXI_COUNT; i++)
    {
        if (FlyTaxi_IsDestination(i, gSpecialVar_0x8004, badges))
            gSpecialVar_Result = TRUE;
    }
}

void FlyTaxi_CanAfford(void)
{
    gSpecialVar_Result = IsEnoughMoney(&gSaveBlock1Ptr->money, FlyTaxi_GetFare());
}

static void Task_OpenFlyMap(u8 taskId)
{
    if (!gPaletteFade.active)
    {
        CleanupOverworldWindowsAndTilemaps();
        SetMainCallback2(CB2_OpenFlyMap);
        DestroyTask(taskId);
    }
}

// Special, VAR_0x8004 = the stand; the script fades out first and waits.
void FlyTaxi_ChooseDestination(void)
{
    sChoosing = TRUE;
    sFrom = gSpecialVar_0x8004;
    CreateTask(Task_OpenFlyMap, 0);
}

// Special, VAR_0x8005 = the destination. Pays the fare and counts the ride;
// VAR_RESULT = whether that earned the cheaper fare.
void FlyTaxi_PayAndRecordRide(void)
{
    RemoveMoney(&gSaveBlock1Ptr->money, FlyTaxi_GetFare());
    gSpecialVar_Result = FlyTaxi_RecordRide(gSpecialVar_0x8005);
}

// Special, VAR_0x8005 = the destination. Flies there with Fly's animation.
void FlyTaxi_StartFlight(void)
{
    const struct FlyTaxiStand *stand = &sFlyTaxiStands[gSpecialVar_0x8005];

    SetWarpDestination(stand->mapGroup, stand->mapNum, WARP_ID_NONE, stand->x, stand->y);
    StartFlyWithoutMon();
}
