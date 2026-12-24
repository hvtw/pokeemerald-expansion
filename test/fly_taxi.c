#include "global.h"
#include "event_data.h"
#include "fly_taxi.h"
#include "region_map.h"
#include "string_util.h"
#include "test/test.h"
#include "constants/region_map_sections.h"

// Hack: the Fly Taxi (src/fly_taxi.c).

TEST("Fly Taxi: the fare drops to the pass fare from the 10th ride")
{
    VarSet(VAR_FLY_TAXI_RIDES, 0);
    EXPECT_EQ(FlyTaxi_GetFare(), FLY_TAXI_FARE);
    VarSet(VAR_FLY_TAXI_RIDES, FLY_TAXI_PASS_RIDES - 1);
    EXPECT_EQ(FlyTaxi_GetFare(), FLY_TAXI_FARE);
    VarSet(VAR_FLY_TAXI_RIDES, FLY_TAXI_PASS_RIDES);
    EXPECT_EQ(FlyTaxi_GetFare(), FLY_TAXI_PASS_FARE);
}

TEST("Fly Taxi: a ride is counted and its stand recorded; the 10th earns the pass")
{
    VarSet(VAR_FLY_TAXI_RIDES, FLY_TAXI_PASS_RIDES - 2);
    VarSet(VAR_FLY_TAXI_STANDS_RIDDEN, 0);
    EXPECT(!FlyTaxi_RecordRide(FLY_TAXI_MOSSDEEP));
    EXPECT(FlyTaxi_RecordRide(FLY_TAXI_RUSTBORO));
    EXPECT(!FlyTaxi_RecordRide(FLY_TAXI_RUSTBORO));
    EXPECT_EQ(VarGet(VAR_FLY_TAXI_RIDES), FLY_TAXI_PASS_RIDES + 1);
    EXPECT_EQ(VarGet(VAR_FLY_TAXI_STANDS_RIDDEN), (1 << FLY_TAXI_MOSSDEEP) | (1 << FLY_TAXI_RUSTBORO));
}

TEST("Fly Taxi: it flies to visited cities' stands, and to all of them from 8 badges")
{
    FlagClear(FLAG_VISITED_SLATEPORT_CITY);
    FlagSet(FLAG_VISITED_MAUVILLE_CITY);
    EXPECT(!FlyTaxi_IsDestination(FLY_TAXI_SLATEPORT, FLY_TAXI_RUSTBORO, 3));
    EXPECT(FlyTaxi_IsDestination(FLY_TAXI_MAUVILLE, FLY_TAXI_RUSTBORO, 3));
    EXPECT(FlyTaxi_IsDestination(FLY_TAXI_SLATEPORT, FLY_TAXI_RUSTBORO, FLY_TAXI_ANYWHERE_BADGES));
    EXPECT(!FlyTaxi_IsDestination(FLY_TAXI_MAUVILLE, FLY_TAXI_MAUVILLE, FLY_TAXI_ANYWHERE_BADGES));
    EXPECT(!FlyTaxi_IsDestination(FLY_TAXI_NONE, FLY_TAXI_RUSTBORO, FLY_TAXI_ANYWHERE_BADGES));
}

TEST("Fly Taxi: the attendant names their bird, not the player's money")
{
    extern const u8 FlyTaxi_Text_Welcome[];

    VarSet(VAR_FLY_TAXI_RIDES, 0);
    gSpecialVar_0x8004 = FLY_TAXI_FORTREE;
    FlyTaxi_GetStandInfo();
    StringCopy(gStringVar1, COMPOUND_STRING("3000")); // As the money box does before the text is shown.
    StringExpandPlaceholders(gStringVar4, FlyTaxi_Text_Welcome);
    EXPECT_EQ(StringCompare(gStringVar4, COMPOUND_STRING("Welcome to the Fly Taxi!\pMy Tropius can fly you to any\nof our stands for ¥1000.\pWould you like a ride?")), 0);
}

TEST("Fly Taxi: every stand is found by its city")
{
    EXPECT_EQ(FlyTaxi_GetStandAtMapsec(MAPSEC_RUSTBORO_CITY), FLY_TAXI_RUSTBORO);
    EXPECT_EQ(FlyTaxi_GetStandAtMapsec(MAPSEC_EVER_GRANDE_CITY), FLY_TAXI_EVER_GRANDE);
    EXPECT_EQ(FlyTaxi_GetStandAtMapsec(MAPSEC_PETALBURG_CITY), FLY_TAXI_PETALBURG);
    EXPECT_EQ(FlyTaxi_GetStandAtMapsec(MAPSEC_DEWFORD_TOWN), FLY_TAXI_NONE);
}

TEST("Fly Taxi: the region map is unchanged when not choosing a taxi destination")
{
    EXPECT(!FlyTaxi_IsChoosing());
    EXPECT_EQ(FlyTaxi_FilterMapsecType(MAPSEC_PETALBURG_CITY, MAPSECTYPE_CITY_CANFLY), MAPSECTYPE_CITY_CANFLY);
}
