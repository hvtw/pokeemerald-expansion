#include "global.h"
#include "battle.h"
#include "battle_util.h"
#include "battle_environment.h"
#include "ability_slots.h"
#include "random.h"
#include "battle_controllers.h"
#include "terrain.h"
#include "constants/abilities.h"
#include "constants/battle.h"
#include "constants/maps.h"
#include "constants/moves.h"

// Hack: terrains follow the Pokémon Tracker. See include/terrain.h.

static bool32 TerrainSuppressed(void)
{
    // Down to Earth suppresses all terrain effects.
    return IsAbilityOnField(ABILITY_DOWN_TO_EARTH);
}

// Every Pokémon counts as grounded in Underwater Terrain.
static bool32 IsGroundedForTerrain(enum BattlerId battler, enum Ability ability, enum HoldEffect holdEffect, enum BattleTerrain terrain)
{
    if (terrain == B_TERRAIN_UNDERWATER)
        return TRUE;
    if (IsSemiInvulnerable(battler, CHECK_ALL))
        return FALSE;
    return IsBattlerGrounded(battler, ability, holdEffect);
}

// Moves of the terrain's types deal 50% more damage to grounded targets.
uq4_12_t GetTerrainTypeBoost(enum BattlerId battlerDef, enum Ability abilityDef, enum HoldEffect holdEffectDef, enum Type moveType, enum BattleTerrain terrain)
{
    const struct TerrainInfo *info;

    if (terrain == B_TERRAIN_NONE || terrain >= B_TERRAIN_COUNT || TerrainSuppressed())
        return UQ_4_12(1.0);
    info = &gBattleTerrainInfo[terrain];
    if (moveType == TYPE_NONE || (moveType != info->boostTypes[0] && moveType != info->boostTypes[1]))
        return UQ_4_12(1.0);
    if (!IsGroundedForTerrain(battlerDef, abilityDef, holdEffectDef, terrain))
        return UQ_4_12(1.0);
    return ((100 + (info->boostPercent ? info->boostPercent : TERRAIN_BOOST_PERCENT)) * 4096) / 100; // As a UQ 4.12 multiplier.
}

// Sandy Terrain lowers the Speed of grounded non-Ground/Rock Pokémon by 25% and Watery Terrain that of grounded
// non-Water Pokémon by 50%; Electric Terrain raises the Speed of every grounded Pokémon by 25%. Returns the Speed in %.
u32 GetTerrainSpeedPercent(enum BattlerId battler, enum Ability ability, enum HoldEffect holdEffect)
{
    enum BattleTerrain terrain = gFieldTimers.terrain;
    const struct TerrainInfo *info;

    if (terrain == B_TERRAIN_NONE || terrain >= B_TERRAIN_COUNT || TerrainSuppressed())
        return 100;
    info = &gBattleTerrainInfo[terrain];
    if (info->speedPercent == 0)
        return 100;
    for (u32 i = 0; i < ARRAY_COUNT(info->speedKeepTypes); i++)
    {
        if (info->speedKeepTypes[i] != TYPE_NONE && IS_BATTLER_OF_TYPE(battler, info->speedKeepTypes[i]))
            return 100;
    }
    if (!IsGroundedForTerrain(battler, ability, holdEffect, terrain))
        return 100;
    return info->speedPercent;
}

// Underwater Terrain can't be replaced or removed.
bool32 CanTerrainBeChanged(void)
{
    return !gBattleTerrainInfo[gFieldTimers.terrain].permanent;
}

static bool32 IsPlayerOnMap(u32 map)
{
    return gSaveBlock1Ptr->location.mapGroup == MAP_GROUP(map) && gSaveBlock1Ptr->location.mapNum == MAP_NUM(map);
}

// Terrain that some places always have (it lasts the whole battle, but moves and abilities can replace it):
// Underwater Terrain when battling underwater (permanent), Icy Terrain in icy caves, Watery Terrain on water,
// Grassy Terrain in forests, Electric Terrain in New Mauville and the Power Plant, and Sandy Terrain in the
// Route 111 desert. Each random dungeon has its theme's terrain, reward room included.
struct MapTerrain
{
    u16 map;
    u8 terrain;
};

static const struct MapTerrain sMapTerrains[] =
{
    // Icy places come before water, so surfing in them is still icy.
    { MAP_ISLAND_CAVE,                          B_TERRAIN_ICY },
    { MAP_SHOAL_CAVE_LOW_TIDE_ENTRANCE_ROOM,    B_TERRAIN_ICY },
    { MAP_SHOAL_CAVE_LOW_TIDE_INNER_ROOM,       B_TERRAIN_ICY },
    { MAP_SHOAL_CAVE_LOW_TIDE_STAIRS_ROOM,      B_TERRAIN_ICY },
    { MAP_SHOAL_CAVE_LOW_TIDE_LOWER_ROOM,       B_TERRAIN_ICY },
    { MAP_SHOAL_CAVE_LOW_TIDE_ICE_ROOM,         B_TERRAIN_ICY },
    { MAP_SHOAL_CAVE_HIGH_TIDE_ENTRANCE_ROOM,   B_TERRAIN_ICY },
    { MAP_SHOAL_CAVE_HIGH_TIDE_INNER_ROOM,      B_TERRAIN_ICY },
    { MAP_FOUR_ISLAND_ICEFALL_CAVE_ENTRANCE,    B_TERRAIN_ICY },
    { MAP_FOUR_ISLAND_ICEFALL_CAVE_1F,          B_TERRAIN_ICY },
    { MAP_FOUR_ISLAND_ICEFALL_CAVE_B1F,         B_TERRAIN_ICY },
    { MAP_FOUR_ISLAND_ICEFALL_CAVE_BACK,        B_TERRAIN_ICY },
    { MAP_SEAFOAM_ISLANDS_1F,                   B_TERRAIN_ICY },
    { MAP_SEAFOAM_ISLANDS_B1F,                  B_TERRAIN_ICY },
    { MAP_SEAFOAM_ISLANDS_B2F,                  B_TERRAIN_ICY },
    { MAP_SEAFOAM_ISLANDS_B3F,                  B_TERRAIN_ICY },
    { MAP_SEAFOAM_ISLANDS_B4F,                  B_TERRAIN_ICY },
};

static const struct MapTerrain sLandMapTerrains[] =
{
    { MAP_PETALBURG_WOODS,                      B_TERRAIN_GRASSY },
    { MAP_RANDOM_DUNGEON_FOREST,                B_TERRAIN_GRASSY },
    { MAP_RANDOM_DUNGEON_FOREST_REWARD,         B_TERRAIN_GRASSY },
    { MAP_VIRIDIAN_FOREST,                      B_TERRAIN_GRASSY },
    { MAP_THREE_ISLAND_BERRY_FOREST,            B_TERRAIN_GRASSY },
    { MAP_SIX_ISLAND_PATTERN_BUSH,              B_TERRAIN_GRASSY },
    { MAP_NEW_MAUVILLE_ENTRANCE,                B_TERRAIN_ELECTRIC },
    { MAP_NEW_MAUVILLE_INSIDE,                  B_TERRAIN_ELECTRIC },
    { MAP_RANDOM_DUNGEON_NEW_MAUVILLE,          B_TERRAIN_ELECTRIC },
    { MAP_RANDOM_DUNGEON_NEW_MAUVILLE_REWARD,   B_TERRAIN_ELECTRIC },
    { MAP_POWER_PLANT,                          B_TERRAIN_ELECTRIC },
    { MAP_MIRAGE_TOWER_1F,                      B_TERRAIN_SANDY },
    { MAP_MIRAGE_TOWER_2F,                      B_TERRAIN_SANDY },
    { MAP_MIRAGE_TOWER_3F,                      B_TERRAIN_SANDY },
    { MAP_MIRAGE_TOWER_4F,                      B_TERRAIN_SANDY },
    { MAP_DESERT_UNDERPASS,                     B_TERRAIN_SANDY },
    { MAP_RANDOM_DUNGEON_DESERT,                B_TERRAIN_SANDY },
    { MAP_RANDOM_DUNGEON_DESERT_REWARD,         B_TERRAIN_SANDY },
};

static enum BattleTerrain FindMapTerrain(const struct MapTerrain *table, u32 count)
{
    for (u32 i = 0; i < count; i++)
    {
        if (IsPlayerOnMap(table[i].map))
            return table[i].terrain;
    }
    return B_TERRAIN_NONE;
}

enum BattleTerrain GetMapTerrain(void)
{
    enum BattleTerrain terrain;

    if (gBattleEnvironment == BATTLE_ENVIRONMENT_UNDERWATER)
        return B_TERRAIN_UNDERWATER;
    if (gBattleTypeFlags & (BATTLE_TYPE_LINK | BATTLE_TYPE_FRONTIER | BATTLE_TYPE_RECORDED_LINK))
        return B_TERRAIN_NONE;
    terrain = FindMapTerrain(sMapTerrains, ARRAY_COUNT(sMapTerrains));
    if (terrain != B_TERRAIN_NONE)
        return terrain;
    // Battles on water: surfing, fishing, or Pokémon met in the water.
    if (gBattleEnvironment == BATTLE_ENVIRONMENT_WATER || gBattleEnvironment == BATTLE_ENVIRONMENT_POND)
        return B_TERRAIN_WATERY;
    terrain = FindMapTerrain(sLandMapTerrains, ARRAY_COUNT(sLandMapTerrains));
    if (terrain != B_TERRAIN_NONE)
        return terrain;
    // The desert part of Route 111 (its sand), not the grassy ends.
    if (IsPlayerOnMap(MAP_ROUTE111) && gBattleEnvironment == BATTLE_ENVIRONMENT_SAND)
        return B_TERRAIN_SANDY;
    return B_TERRAIN_NONE;
}

// The tracker's Grassy and Electric Terrain only power up moves: no Grassy healing, no sleep immunity in
// Electric Terrain, and so on. Misty and Psychic Terrain aren't part of the hack.
bool32 TerrainHasGen7Effects(void)
{
    return FALSE;
}

// Mud Sport removes Electric Terrain and Water Sport removes Fiery Terrain, instead of their usual effect.
bool32 TrySportRemovesTerrain(enum Move move)
{
    enum BattleTerrain terrain = gFieldTimers.terrain;

    if (!((move == MOVE_MUD_SPORT && terrain == B_TERRAIN_ELECTRIC)
       || (move == MOVE_WATER_SPORT && terrain == B_TERRAIN_FIERY)))
        return FALSE;
    gBattleCommunication[MULTISTRING_CHOOSER] = gBattleTerrainInfo[terrain].endMessage;
    gFieldTimers.terrain = B_TERRAIN_NONE;
    gFieldTimers.terrainTimer = 0;
    return TRUE;
}

// Whether the terrain is up and its effects aren't suppressed (Down to Earth). For abilities that work in a terrain.
bool32 IsTerrainUp(enum BattleTerrain terrain)
{
    return gFieldTimers.terrain == terrain && !TerrainSuppressed();
}

// Watery or Underwater Terrain.
bool32 IsWaterTerrainUp(void)
{
    return IsTerrainUp(B_TERRAIN_WATERY) || IsTerrainUp(B_TERRAIN_UNDERWATER);
}

enum BattleTerrain GetSurgeTerrain(enum Ability ability)
{
    switch (ability)
    {
    case ABILITY_GRASSY_SURGE:   return B_TERRAIN_GRASSY;
    case ABILITY_ELECTRIC_SURGE: return B_TERRAIN_ELECTRIC;
    case ABILITY_FIERY_SURGE:    return B_TERRAIN_FIERY;
    case ABILITY_SANDY_SURGE:    return B_TERRAIN_SANDY;
    case ABILITY_WATERY_SURGE:   return B_TERRAIN_WATERY;
    case ABILITY_ICY_SURGE:      return B_TERRAIN_ICY;
    default:                     return B_TERRAIN_NONE;
    }
}

static bool32 HasDifferentSurge(enum BattlerId battler, enum BattleTerrain terrain)
{
    for (u32 slot = 0; slot < NUM_ABILITY_SLOTS; slot++)
    {
        enum BattleTerrain other = GetSurgeTerrain(GetAbilityForSlot(battler, GetBattlerAbility(battler), slot));
        if (other != B_TERRAIN_NONE && other != terrain)
            return TRUE;
    }
    return FALSE;
}

// A Surge starts its terrain on entry, and the terrain lasts until 5 turns after the Pokémon leaves battle.
// If another Pokémon in battle has a different Surge, both are negated and the terrain is removed.
enum SurgeResult TryActivateTerrainSurge(enum BattlerId battler, enum Ability ability)
{
    enum BattleTerrain terrain = GetSurgeTerrain(ability);

    if (terrain == B_TERRAIN_NONE || !CanTerrainBeChanged())
        return SURGE_NONE;

    for (enum BattlerId other = 0; other < gBattlersCount; other++)
    {
        if (other == battler || !IsBattlerAlive(other) || !HasDifferentSurge(other, terrain))
            continue;
        gFieldTimers.terrainSurge = ABILITY_NONE;
        if (gFieldTimers.terrain != B_TERRAIN_NONE)
        {
            gFieldTimers.terrain = B_TERRAIN_NONE;
            gFieldTimers.terrainTimer = 0;
            TryToRevertMimicryAndFlags();
        }
        return SURGE_CLASH;
    }

    if (gFieldTimers.terrain == terrain)
    {
        // Already up (e.g. from a Pokémon with the same Surge): just keep it going.
        gFieldTimers.terrainTimer = 0;
        gFieldTimers.terrainSurge = ability;
        return SURGE_NONE;
    }
    if (!TryChangeBattleTerrain(battler, terrain))
        return SURGE_NONE;
    gFieldTimers.terrainTimer = 0;
    gFieldTimers.terrainSurge = ability;
    gBattleCommunication[MULTISTRING_CHOOSER] = gBattleTerrainInfo[terrain].startMessage;
    return SURGE_SET;
}

// At the end of each turn: once no Pokémon with the Surge is in battle, its terrain has 5 turns left.
void UpdateSurgeTerrain(void)
{
    enum Ability surge = gFieldTimers.terrainSurge;

    if (surge == ABILITY_NONE)
        return;
    if (gFieldTimers.terrain != GetSurgeTerrain(surge))
    {
        gFieldTimers.terrainSurge = ABILITY_NONE;
        return;
    }
    for (enum BattlerId battler = 0; battler < gBattlersCount; battler++)
    {
        if (IsBattlerAlive(battler) && BattlerHasAbility(battler, surge))
            return;
    }
    gFieldTimers.terrainSurge = ABILITY_NONE;
    if (gFieldTimers.terrainTimer == 0)
        gFieldTimers.terrainTimer = 5;
}

// Ferry: in Watery Terrain, slower allies use the Pokémon's Speed.
u32 ApplyFerrySpeed(enum BattlerId battler, u32 speed)
{
    static bool8 sCalculating = FALSE;
    enum BattlerId partner;
    u32 ferrySpeed;

    if (sCalculating || !IsDoubleBattle() || !IsTerrainUp(B_TERRAIN_WATERY))
        return speed;
    partner = GetPartnerBattler(battler);
    if (!IsBattlerAlive(partner) || !BattlerHasAbility(partner, ABILITY_FERRY))
        return speed;
    sCalculating = TRUE;
    ferrySpeed = GetBattlerTotalSpeedStat(partner, GetBattlerAbility(partner), GetBattlerHoldEffect(partner));
    sCalculating = FALSE;
    return max(speed, ferrySpeed);
}

// Arena Trap: in Sandy Terrain, traps grounded foes in a Sand Tomb.
bool32 TryArenaTrapSandTomb(enum BattlerId battler)
{
    bool32 trapped = FALSE;

    if (!IsTerrainUp(B_TERRAIN_SANDY))
        return FALSE;
    for (enum BattlerId foe = 0; foe < gBattlersCount; foe++)
    {
        if (IsBattlerAlly(battler, foe) || !IsBattlerAlive(foe) || gBattleMons[foe].volatiles.wrapped
         || !IsBattlerGrounded(foe, GetBattlerAbility(foe), GetBattlerHoldEffect(foe)))
            continue;
        SetWrapTurns(foe, GetBattlerHoldEffect(battler));
        gBattleMons[foe].volatiles.wrapped = TRUE;
        gBattleMons[foe].volatiles.wrappedMove = MOVE_SAND_TOMB;
        gBattleMons[foe].volatiles.wrappedBy = battler;
        gBattleMons[foe].volatiles.wrappedInTerrain = FALSE;
        trapped = TRUE;
    }
    return trapped;
}

// Whether a grounded Pokémon is protected by the terrain: Electric Terrain from sleep and drowsiness, Fiery
// Terrain from freezing and frostbite, Watery and Underwater Terrain from burns.
bool32 IsTerrainProtected(enum BattlerId battler, enum BattleTerrain terrain)
{
    if (!IsTerrainUp(terrain))
        return FALSE;
    return IsGroundedForTerrain(battler, GetBattlerAbility(battler), GetBattlerHoldEffect(battler), terrain);
}

// Electric Terrain wakes grounded Pokémon up (sleep and drowsiness) and Fiery Terrain thaws them out (freeze and
// frostbite), when the terrain starts or the Pokémon enters it. Sets the message for BattleScript_TerrainCuredStatus.
bool32 TryTerrainCureStatus(enum BattlerId battler)
{
    u32 status = gBattleMons[battler].status1;

    if (!IsBattlerAlive(battler))
        return FALSE;
    if (status & (STATUS1_SLEEP | STATUS1_DROWSY) && IsTerrainProtected(battler, B_TERRAIN_ELECTRIC))
    {
        if (status & STATUS1_SLEEP)
            TryDeactivateSleepClause(battler, gBattlerPartyIndexes[battler]);
        gBattleMons[battler].status1 &= ~(STATUS1_SLEEP | STATUS1_DROWSY);
        gBattleMons[battler].volatiles.nightmare = FALSE;
        gBattleCommunication[MULTISTRING_CHOOSER] = 0;
    }
    else if (status & STATUS1_ICY_ANY && IsTerrainProtected(battler, B_TERRAIN_FIERY))
    {
        gBattleMons[battler].status1 &= ~STATUS1_ICY_ANY;
        gBattleCommunication[MULTISTRING_CHOOSER] = 1;
    }
    else
    {
        return FALSE;
    }
    gBattleScripting.battler = battler;
    BtlController_EmitSetMonData(battler, B_COMM_TO_CONTROLLER, REQUEST_STATUS_BATTLE, 0, sizeof(gBattleMons[battler].status1), &gBattleMons[battler].status1);
    MarkBattlerForControllerExec(battler);
    return TRUE;
}

// Moves the tracker powers up in a terrain: Heat Wave in Fiery Terrain, and the trapping moves Fire Spin (Fiery),
// Sand Tomb (Sandy) and Whirlpool (Watery and Underwater). These can't miss in their terrain.
bool32 IsMoveBoostedByTerrain(enum Move move)
{
    switch (move)
    {
    case MOVE_HEAT_WAVE:
    case MOVE_FIRE_SPIN:
        return IsTerrainUp(B_TERRAIN_FIERY);
    case MOVE_SAND_TOMB:
    case MOVE_DIG:
        return IsTerrainUp(B_TERRAIN_SANDY);
    case MOVE_WHIRLPOOL:
        return IsWaterTerrainUp();
    case MOVE_SURF:
    case MOVE_DIVE:
        // Dive completes in one turn in Underwater Terrain too, but isn't powered up there.
        return IsTerrainUp(B_TERRAIN_WATERY);
    default:
        return FALSE;
    }
}

static bool32 IsTerrainTrapMove(enum Move move)
{
    return move == MOVE_FIRE_SPIN || move == MOVE_SAND_TOMB || move == MOVE_WHIRLPOOL;
}

// In their terrain, Fire Spin, Sand Tomb and Whirlpool hit both foes, and their trap deals 1/6 of max HP per turn.
bool32 DoesTerrainTrapMoveHitBothFoes(enum Move move)
{
    return IsTerrainTrapMove(move) && IsMoveBoostedByTerrain(move);
}

// Heat Wave, Surf and the trapping moves can't miss in their terrain.
bool32 DoesTerrainMoveNeverMiss(enum Move move)
{
    return move != MOVE_DIVE && move != MOVE_DIG && IsMoveBoostedByTerrain(move);
}

// Dive completes in one turn in Watery and Underwater Terrain, Dig in Sandy Terrain.
bool32 DoesTerrainSkipCharge(enum Move move)
{
    if (move == MOVE_DIVE)
        return IsWaterTerrainUp();
    if (move == MOVE_DIG)
        return IsTerrainUp(B_TERRAIN_SANDY);
    return FALSE;
}

// Surf fails in Underwater Terrain.
bool32 DoesTerrainMakeMoveFail(enum Move move)
{
    return move == MOVE_SURF && IsTerrainUp(B_TERRAIN_UNDERWATER);
}

// Ingrain heals 1/8 of max HP per turn in Grassy Terrain instead of 1/16.
u32 GetIngrainHealDivisor(void)
{
    return IsTerrainUp(B_TERRAIN_GRASSY) ? 8 : 16;
}

// Nature Power is a 50-power Normal move with no terrain. In Grassy, Electric, Fiery, Sandy, Watery, Icy or
// Underwater Terrain it takes the terrain's type and has 100 power. Returns TYPE_NONE when it stays Normal.
enum Type GetNaturePowerTerrainType(void)
{
    if (TerrainSuppressed())
        return TYPE_NONE;
    switch (gFieldTimers.terrain)
    {
    case B_TERRAIN_GRASSY:
    case B_TERRAIN_ELECTRIC:
    case B_TERRAIN_FIERY:
    case B_TERRAIN_SANDY:
    case B_TERRAIN_WATERY:
    case B_TERRAIN_ICY:
    case B_TERRAIN_UNDERWATER:
        return gBattleTerrainInfo[gFieldTimers.terrain].type;
    default:
        return TYPE_NONE;
    }
}

// The Camouflage move takes the type of a terrain with effects (not Misty or Psychic Terrain), or else the
// battle environment's.
enum Type GetCamouflageType(void)
{
    enum Type type = GetNaturePowerTerrainType();
    if (type != TYPE_NONE)
        return type;
    return gBattleEnvironmentInfo[gBattleEnvironment].camouflageType;
}

// In their terrain, the trapping moves have double power and Heat Wave, Surf, Dive and Dig 50% more (on top of the
// terrain's own boost).
// Nature Power has double power in any terrain that changes its type.
u32 TerrainMoveBasePower(enum Move move, u32 basePower)
{
    if (move == MOVE_NATURE_POWER)
        return GetNaturePowerTerrainType() != TYPE_NONE ? basePower * 2 : basePower;
    if (!IsMoveBoostedByTerrain(move))
        return basePower;
    if (IsTerrainTrapMove(move))
        return basePower * 2;
    return basePower * 3 / 2;
}
