#include "global.h"
#include "battle.h"
#include "battle_util.h"
#include "tracker_weather.h"
#include "constants/battle.h"
#include "constants/battle_move_effects.h"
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

// Mist lasts 8 turns in a Snowstorm instead of 5.
u32 GetMistDuration(void)
{
    return (GetWeather() & B_WEATHER_ICY_ANY) ? 8 : 5;
}

// Moonlight heals 1/8 of max HP in Harsh Sunlight; Morning Sun and Synthesis heal 2/3 in Harsh Sunlight and 1/8 in
// Heavy Rain. Otherwise, in any other weather too, they heal 1/2.
u32 GetWeatherHealAmount(enum BattleMoveEffects effect, u32 maxHP, u32 weather)
{
    if (effect == EFFECT_MOONLIGHT)
        return (weather & B_WEATHER_SUN) ? maxHP / 8 : maxHP / 2;
    if (weather & B_WEATHER_SUN)
        return 20 * maxHP / 30;
    if (weather & B_WEATHER_RAIN)
        return maxHP / 8;
    return maxHP / 2;
}
