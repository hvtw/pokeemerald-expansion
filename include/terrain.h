#ifndef GUARD_TERRAIN_H
#define GUARD_TERRAIN_H

// Hack: terrains follow the Pokémon Tracker (data/effects.json). Each terrain powers up its types' moves
// by 50% against grounded targets; Sandy and Watery Terrain also halve the Speed of grounded Pokémon
// that aren't of their types. Engine code calls into these with small "Hack: terrains" hooks.

#define TERRAIN_BOOST_MODIFIER  UQ_4_12(1.5)
#define TERRAIN_NO_SEED         0xF // gBattleTerrainInfo[].seedHoldEffect for terrains without a Seed item.

uq4_12_t GetTerrainTypeBoost(enum BattlerId battlerDef, enum Ability abilityDef, enum HoldEffect holdEffectDef, enum Type moveType, enum BattleTerrain terrain);
bool32 TerrainHalvesSpeed(enum BattlerId battler, enum Ability ability, enum HoldEffect holdEffect);
bool32 CanTerrainBeChanged(void);
enum BattleTerrain GetMapTerrain(void);
bool32 TerrainHasGen7Effects(void);
bool32 TrySportRemovesTerrain(enum Move move);
bool32 IsTerrainUp(enum BattleTerrain terrain);
bool32 IsWaterTerrainUp(void);

enum SurgeResult
{
    SURGE_NONE,
    SURGE_SET,   // The terrain started.
    SURGE_CLASH, // Another Pokémon has a different Surge: both are negated and the terrain is removed.
};

enum BattleTerrain GetSurgeTerrain(enum Ability ability);
enum SurgeResult TryActivateTerrainSurge(enum BattlerId battler, enum Ability ability);
void UpdateSurgeTerrain(void);
u32 ApplyFerrySpeed(enum BattlerId battler, u32 speed);
bool32 TryArenaTrapSandTomb(enum BattlerId battler);

#endif // GUARD_TERRAIN_H
