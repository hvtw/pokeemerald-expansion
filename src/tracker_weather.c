#include "global.h"
#include "battle.h"
#include "battle_util.h"
#include "ability_slots.h"
#include "constants/abilities.h"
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

enum BattleWeather GetWeatherAbilityWeather(enum Ability ability)
{
    switch (ability)
    {
    case ABILITY_DRIZZLE:         return BATTLE_WEATHER_RAIN;
    case ABILITY_DROUGHT:         return BATTLE_WEATHER_SUN;
    case ABILITY_SAND_STREAM:     return BATTLE_WEATHER_SANDSTORM;
    case ABILITY_SNOW_WARNING:    return GetConfig(B_SNOW_WARNING) >= GEN_9 ? BATTLE_WEATHER_SNOW : BATTLE_WEATHER_HAIL;
    case ABILITY_THUNDER_WARNING: return BATTLE_WEATHER_THUNDERSTORM;
    default:                      return BATTLE_WEATHER_NONE;
    }
}

static bool32 HasDifferentWeatherAbility(enum BattlerId battler, enum BattleWeather weather)
{
    for (u32 slot = 0; slot < NUM_ABILITY_SLOTS; slot++)
    {
        enum BattleWeather other = GetWeatherAbilityWeather(GetAbilityForSlot(battler, GetBattlerAbility(battler), slot));
        if (other != BATTLE_WEATHER_NONE && other != weather)
            return TRUE;
    }
    return FALSE;
}

// Returns TRUE if another Pokémon in battle has a different weather ability: the weather is removed.
// Overworld weather can't be removed this way (the ability is just blocked by it, as usual).
bool32 TryWeatherAbilityClash(enum BattlerId battler, enum Ability ability)
{
    enum BattleWeather weather = GetWeatherAbilityWeather(ability);

    if (weather == BATTLE_WEATHER_NONE || gBattleStruct->overworldWeatherPresent || (gBattleWeather & B_WEATHER_PRIMAL_ANY))
        return FALSE;
    for (enum BattlerId other = 0; other < gBattlersCount; other++)
    {
        if (other == battler || !IsBattlerAlive(other) || !HasDifferentWeatherAbility(other, weather))
            continue;
        gFieldTimers.weatherAbility = ABILITY_NONE;
        gBattleWeather = B_WEATHER_NONE;
        gBattleStruct->weatherDuration = 0;
        // Every weather ability in battle is cancelled out: one comes back once the others have left.
        for (enum BattlerId i = 0; i < gBattlersCount; i++)
        {
            if (i == battler || (IsBattlerAlive(i) && HasDifferentWeatherAbility(i, BATTLE_WEATHER_NONE)))
                gBattleMons[i].volatiles.weatherAbilityCancelled = TRUE;
        }
        return TRUE;
    }
    return FALSE;
}

// The ability's weather is up: it lasts while the Pokémon is in battle.
void HoldWeatherWithAbility(enum Ability ability)
{
    gFieldTimers.weatherAbility = ability;
    gBattleStruct->weatherDuration = 0;
}

// TRUE while the ability holding the weather up is on a Pokémon on the field: weather moves fail.
bool32 IsWeatherHeldByAbility(void)
{
    enum Ability ability = gFieldTimers.weatherAbility;

    if (ability == ABILITY_NONE || !(gBattleWeather & gBattleWeatherInfo[GetWeatherAbilityWeather(ability)].flag))
        return FALSE;
    for (enum BattlerId battler = 0; battler < gBattlersCount; battler++)
    {
        if (IsBattlerAlive(battler) && BattlerHasAbilityIgnoreMoldBreaker(battler, ability))
            return TRUE;
    }
    return FALSE;
}

// After a Pokémon leaves the field or loses its abilities: a weather ability that was cancelled out by a different one
// comes back once no different one is left. Returns its battler (and the ability), or MAX_BATTLERS_COUNT if none.
enum BattlerId GetWeatherAbilityToRestore(enum Ability *abilityOut)
{
    enum BattlerId found = MAX_BATTLERS_COUNT;
    enum BattleWeather onlyWeather = BATTLE_WEATHER_NONE;

    if (gBattleStruct->overworldWeatherPresent || (gBattleWeather & B_WEATHER_PRIMAL_ANY))
        return MAX_BATTLERS_COUNT;
    for (enum BattlerId battler = 0; battler < gBattlersCount; battler++)
    {
        if (!IsBattlerAlive(battler))
            continue;
        for (u32 slot = 0; slot < NUM_ABILITY_SLOTS; slot++)
        {
            enum Ability ability = GetAbilityForSlot(battler, GetBattlerAbility(battler), slot);
            enum BattleWeather weather = GetWeatherAbilityWeather(ability);

            if (weather == BATTLE_WEATHER_NONE)
                continue;
            if (onlyWeather == BATTLE_WEATHER_NONE)
                onlyWeather = weather;
            else if (weather != onlyWeather)
                return MAX_BATTLERS_COUNT; // Still cancelled out.
            if (found == MAX_BATTLERS_COUNT && gBattleMons[battler].volatiles.weatherAbilityCancelled)
            {
                found = battler;
                *abilityOut = ability;
            }
        }
    }
    if (found == MAX_BATTLERS_COUNT)
        return MAX_BATTLERS_COUNT;
    for (enum BattlerId battler = 0; battler < gBattlersCount; battler++)
        gBattleMons[battler].volatiles.weatherAbilityCancelled = FALSE;
    if (gBattleWeather & gBattleWeatherInfo[onlyWeather].flag)
    {
        // The weather is already up (a weather move started it after the clash): the ability just holds it now.
        if (gFieldTimers.weatherAbility == ABILITY_NONE)
            HoldWeatherWithAbility(*abilityOut);
        return MAX_BATTLERS_COUNT;
    }
    return found;
}

// At the end of each turn: once no Pokémon with the ability is in battle, its weather has 5 turns left.
void UpdateAbilityWeather(void)
{
    enum Ability ability = gFieldTimers.weatherAbility;

    if (ability == ABILITY_NONE)
        return;
    if (!(gBattleWeather & gBattleWeatherInfo[GetWeatherAbilityWeather(ability)].flag))
    {
        gFieldTimers.weatherAbility = ABILITY_NONE;
        return;
    }
    for (enum BattlerId battler = 0; battler < gBattlersCount; battler++)
    {
        if (IsBattlerAlive(battler) && BattlerHasAbility(battler, ability))
            return;
    }
    gFieldTimers.weatherAbility = ABILITY_NONE;
    if (gBattleStruct->weatherDuration == 0)
        gBattleStruct->weatherDuration = 5;
}
