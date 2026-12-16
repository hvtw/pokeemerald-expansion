#ifndef GUARD_CONSTANTS_FLY_TAXI_H
#define GUARD_CONSTANTS_FLY_TAXI_H

// Hack: the Fly Taxi (src/fly_taxi.c). Stand IDs, one per city.
#define FLY_TAXI_RUSTBORO    0
#define FLY_TAXI_SLATEPORT   1
#define FLY_TAXI_MAUVILLE    2
#define FLY_TAXI_FORTREE     3
#define FLY_TAXI_LILYCOVE    4
#define FLY_TAXI_MOSSDEEP    5
#define FLY_TAXI_SOOTOPOLIS  6
#define FLY_TAXI_EVER_GRANDE 7
#define FLY_TAXI_PETALBURG   8
#define FLY_TAXI_COUNT       9
#define FLY_TAXI_NONE        0xFF

#define FLY_TAXI_BADGES          1     // Open from the first badge.
#define FLY_TAXI_ANYWHERE_BADGES 8     // From then on, stands in unvisited cities too.
#define FLY_TAXI_FARE            1000
#define FLY_TAXI_PASS_FARE       500   // After FLY_TAXI_PASS_RIDES rides.
#define FLY_TAXI_PASS_RIDES      10

#endif // GUARD_CONSTANTS_FLY_TAXI_H
