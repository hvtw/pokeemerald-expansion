#ifndef GUARD_TRACKER_WEATHER_H
#define GUARD_TRACKER_WEATHER_H

#include "constants/battle_move_effects.h"

// Hack: weathers follow the Pokémon Tracker (data/effects.json). Rain is Heavy Rain, sun is Harsh Sunlight,
// snow is a Snowstorm (it replaces hail) and the Thunderstorm is new. Engine code calls into these with
// small "Hack: tracker weathers" hooks.
//   Heavy Rain:     Water moves x1.5, Fire moves x0.5, Grass-types' Defense x1.25.
//   Harsh Sunlight: Fire moves x1.5, Water moves x0.5, Grass-types' Sp. Def x1.25.
//   Snowstorm:      Ice-types' Defense x1.5, no damage.
//   Thunderstorm:   Electric moves x1.5; Thunder and Thunderbolt never miss; Electric moves never miss Steel-types.

uq4_12_t GetTrackerWeatherDefenseModifier(enum BattlerId battlerDef, bool32 usesDefStat, u32 weather);
uq4_12_t GetTrackerWeatherPowerModifier(enum Type moveType, u32 weather);
bool32 DoesTrackerWeatherMakeMoveHit(enum BattlerId battlerDef, enum Move move, u32 weather);
u32 GetMistDuration(void);
u32 GetWeatherHealAmount(enum BattleMoveEffects effect, u32 maxHP, u32 weather);

// Weather abilities (Drizzle, Drought, Sand Stream, Snow Warning, Thunder Warning) start their weather on entry, and it
// lasts until 5 turns after the Pokémon leaves battle. If another Pokémon in battle has a different weather ability,
// both are negated and the weather is removed; once only one weather is left among them, it comes back. While a Pokémon with the ability is on the field, weather moves fail.
enum BattleWeather GetWeatherAbilityWeather(enum Ability ability);
bool32 TryWeatherAbilityClash(enum BattlerId battler, enum Ability ability);
void HoldWeatherWithAbility(enum Ability ability);
bool32 IsWeatherHeldByAbility(void);
enum BattlerId GetWeatherAbilityToRestore(enum Ability *abilityOut);
void UpdateAbilityWeather(void);

#endif // GUARD_TRACKER_WEATHER_H
