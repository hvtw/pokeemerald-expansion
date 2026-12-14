#include "global.h"
#include "battle.h"
#include "battle_util.h"
#include "tracker_weather.h"
#include "constants/battle.h"
#include "constants/moves.h"

// Hack: tracker weathers. See include/tracker_weather.h.

uq4_12_t GetTrackerWeatherDefenseModifier(enum BattlerId battlerDef, bool32 usesDefStat, u32 weather)
{
    if (!IS_BATTLER_OF_TYPE(battlerDef, TYPE_GRASS))
        return UQ_4_12(1.0);
    if (usesDefStat && (weather & B_WEATHER_RAIN))
        return UQ_4_12(1.25);
    if (!usesDefStat && (weather & B_WEATHER_SUN))
        return UQ_4_12(1.25);
    return UQ_4_12(1.0);
}

uq4_12_t GetTrackerWeatherPowerModifier(enum Type moveType, u32 weather)
{
    if ((weather & B_WEATHER_THUNDERSTORM) && moveType == TYPE_ELECTRIC)
        return UQ_4_12(1.5);
    return UQ_4_12(1.0);
}

bool32 DoesTrackerWeatherMakeMoveHit(enum BattlerId battlerDef, enum Move move, u32 weather)
{
    if (!(weather & B_WEATHER_THUNDERSTORM))
        return FALSE;
    if (move == MOVE_THUNDER || move == MOVE_THUNDERBOLT)
        return TRUE;
    return GetBattleMoveType(move) == TYPE_ELECTRIC && IS_BATTLER_OF_TYPE(battlerDef, TYPE_STEEL);
}
