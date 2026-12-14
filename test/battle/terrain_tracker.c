#include "global.h"
#include "test/battle.h"
#include "ability_slots.h"
#include "battle_environment.h"
#include "terrain.h"
#include "constants/map_groups.h"

// Hack: terrains follow the Pokémon Tracker (src/terrain.c).

SINGLE_BATTLE_TEST("Terrain: Fiery Terrain powers up Fire moves against grounded targets by 50%", s16 damage)
{
    enum Move terrainMove = MOVE_NONE;
    PARAMETRIZE { terrainMove = MOVE_CELEBRATE; }
    PARAMETRIZE { terrainMove = MOVE_FIERY_TERRAIN; }
    GIVEN {
        ASSUME(GetMoveType(MOVE_EMBER) == TYPE_FIRE);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, terrainMove); }
        TURN { MOVE(player, MOVE_EMBER); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_EMBER, player);
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(1.5), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Terrain: terrain boosts don't apply to targets that aren't grounded", s16 damage)
{
    enum Move terrainMove = MOVE_NONE;
    PARAMETRIZE { terrainMove = MOVE_CELEBRATE; }
    PARAMETRIZE { terrainMove = MOVE_FIERY_TERRAIN; }
    GIVEN {
        ASSUME(IsSpeciesOfType(SPECIES_PIDGEY, TYPE_FLYING));
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_PIDGEY) { HP(999); MaxHP(999); }
    } WHEN {
        TURN { MOVE(player, terrainMove); }
        TURN { MOVE(player, MOVE_EMBER); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_EMBER, player);
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_EQ(results[0].damage, results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Terrain: Sandy Terrain powers up both Ground and Rock moves", s16 damage)
{
    enum Move terrainMove = MOVE_NONE;
    enum Move move = MOVE_NONE;
    PARAMETRIZE { terrainMove = MOVE_CELEBRATE;     move = MOVE_MUD_SLAP; }
    PARAMETRIZE { terrainMove = MOVE_SANDY_TERRAIN; move = MOVE_MUD_SLAP; }
    PARAMETRIZE { terrainMove = MOVE_CELEBRATE;     move = MOVE_ROCK_THROW; }
    PARAMETRIZE { terrainMove = MOVE_SANDY_TERRAIN; move = MOVE_ROCK_THROW; }
    GIVEN {
        ASSUME(GetMoveType(MOVE_MUD_SLAP) == TYPE_GROUND);
        ASSUME(GetMoveType(MOVE_ROCK_THROW) == TYPE_ROCK);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, terrainMove); }
        TURN { MOVE(player, move, hit: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, player);
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(1.5), results[1].damage);
        EXPECT_MUL_EQ(results[2].damage, Q_4_12(1.5), results[3].damage);
    }
}

SINGLE_BATTLE_TEST("Terrain: Sandy Terrain lowers the Speed of Pokémon that aren't Ground or Rock type by 25%")
{
    GIVEN {
        ASSUME(IsSpeciesOfType(SPECIES_GEODUDE, TYPE_ROCK));
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_GEODUDE) { Speed(80); }
    } WHEN {
        TURN { MOVE(player, MOVE_SANDY_TERRAIN); }
        TURN { MOVE(player, MOVE_SCRATCH); MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        MESSAGE("Sand covered the battlefield!");
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SCRATCH, player);
    }
}

SINGLE_BATTLE_TEST("Terrain: Watery Terrain halves the Speed of non-Water types, but not of raised Pokémon")
{
    enum Species species = SPECIES_NONE;
    PARAMETRIZE { species = SPECIES_WOBBUFFET; }
    PARAMETRIZE { species = SPECIES_PIDGEY; }
    GIVEN {
        ASSUME(IsSpeciesOfType(SPECIES_PIDGEY, TYPE_FLYING));
        PLAYER(species) { Speed(100); }
        OPPONENT(SPECIES_MAGIKARP) { Speed(60); }
    } WHEN {
        TURN { MOVE(player, MOVE_WATERY_TERRAIN); }
        TURN { MOVE(player, MOVE_SCRATCH); MOVE(opponent, MOVE_SPLASH); }
    } SCENE {
        if (species == SPECIES_WOBBUFFET)
        {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_SPLASH, opponent);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_SCRATCH, player);
        }
        else
        {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_SCRATCH, player);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_SPLASH, opponent);
        }
    }
}

SINGLE_BATTLE_TEST("Terrain: terrains end after 5 turns")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_FIERY_TERRAIN); }
        TURN { }
        TURN { }
        TURN { }
        TURN { }
    } SCENE {
        MESSAGE("Fire spread across the battlefield!");
        MESSAGE("The fire disappeared from the battlefield.");
    } THEN {
        EXPECT_EQ(gFieldTimers.terrain, B_TERRAIN_NONE);
    }
}

SINGLE_BATTLE_TEST("Terrain: Underwater Terrain is always active in underwater battles and can't be changed")
{
    GIVEN {
        Environment(BATTLE_ENVIRONMENT_UNDERWATER);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_FIERY_TERRAIN); }
    } SCENE {
        MESSAGE("The battle is taking place underwater!");
        MESSAGE("Wobbuffet used Fiery Terrain!");
        MESSAGE("But it failed!");
    } THEN {
        EXPECT_EQ(gFieldTimers.terrain, B_TERRAIN_UNDERWATER);
    }
}

SINGLE_BATTLE_TEST("Terrain: Underwater Terrain powers up Water moves even against Flying types", s16 damage)
{
    u32 environment;
    PARAMETRIZE { environment = BATTLE_ENVIRONMENT_PLAIN; }
    PARAMETRIZE { environment = BATTLE_ENVIRONMENT_UNDERWATER; }
    GIVEN {
        Environment(environment);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_PIDGEY) { HP(999); MaxHP(999); }
    } WHEN {
        TURN { MOVE(player, MOVE_WATER_GUN); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_WATER_GUN, player);
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(1.5), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Terrain: Mud Sport removes Electric Terrain instead of weakening Electric moves")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_ELECTRIC_TERRAIN); }
        TURN { MOVE(player, MOVE_MUD_SPORT); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_MUD_SPORT, player);
        MESSAGE("The electricity disappeared from the battlefield.");
        NOT MESSAGE("Electricity's power was weakened!");
    } THEN {
        EXPECT_EQ(gFieldTimers.terrain, B_TERRAIN_NONE);
        EXPECT_EQ(gFieldStatuses & STATUS_FIELD_MUDSPORT, 0);
    }
}

SINGLE_BATTLE_TEST("Terrain: Water Sport removes Fiery Terrain")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_FIERY_TERRAIN); }
        TURN { MOVE(player, MOVE_WATER_SPORT); }
    } SCENE {
        MESSAGE("The fire disappeared from the battlefield.");
    } THEN {
        EXPECT_EQ(gFieldTimers.terrain, B_TERRAIN_NONE);
        EXPECT_EQ(gFieldStatuses & STATUS_FIELD_WATERSPORT, 0);
    }
}

SINGLE_BATTLE_TEST("Terrain: Grassy Terrain doesn't heal")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { HP(100); MaxHP(200); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_GRASSY_TERRAIN); }
    } SCENE {
        NOT HP_BAR(player);
    } THEN {
        EXPECT_EQ(player->hp, 100);
    }
}

SINGLE_BATTLE_TEST("Terrain: Sandy Terrain doesn't lower Speed by more than 25%")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_GEODUDE) { Speed(70); }
    } WHEN {
        TURN { MOVE(player, MOVE_SANDY_TERRAIN); }
        TURN { MOVE(player, MOVE_SCRATCH); MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SCRATCH, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
    }
}

SINGLE_BATTLE_TEST("Terrain: Electric Terrain powers up Electric moves by 50%", s16 damage)
{
    enum Move terrainMove = MOVE_NONE;
    PARAMETRIZE { terrainMove = MOVE_CELEBRATE; }
    PARAMETRIZE { terrainMove = MOVE_ELECTRIC_TERRAIN; }
    GIVEN {
        ASSUME(GetMoveType(MOVE_THUNDER_SHOCK) == TYPE_ELECTRIC);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, terrainMove); }
        TURN { MOVE(player, MOVE_THUNDER_SHOCK, WITH_RNG(RNG_SECONDARY_EFFECT, FALSE)); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_THUNDER_SHOCK, player);
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(1.5), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Terrain: Electric Terrain raises the Speed of grounded Pokémon by 25%")
{
    u32 speed;
    PARAMETRIZE { speed = 85; }
    PARAMETRIZE { speed = 75; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(speed); }
        OPPONENT(SPECIES_PIDGEY) { Speed(100); }
    } WHEN {
        TURN { MOVE(player, MOVE_ELECTRIC_TERRAIN); }
        TURN { MOVE(player, MOVE_SPLASH); MOVE(opponent, MOVE_CELEBRATE); }
    } SCENE {
        if (speed == 85)
        {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_SPLASH, player);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_CELEBRATE, opponent);
        }
        else
        {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_CELEBRATE, opponent);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_SPLASH, player);
        }
    }
}

SINGLE_BATTLE_TEST("Terrain: Electric Terrain prevents sleep and drowsiness")
{
    enum Move move = MOVE_NONE;
    PARAMETRIZE { move = MOVE_SPORE; }
    PARAMETRIZE { move = MOVE_HYPNOSIS; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(1); }
    } WHEN {
        TURN { MOVE(player, MOVE_ELECTRIC_TERRAIN); MOVE(opponent, move, hit: TRUE); }
    } THEN {
        EXPECT_EQ(player->status1 & (STATUS1_SLEEP | STATUS1_DROWSY), 0);
    }
}

SINGLE_BATTLE_TEST("Terrain: Electric Terrain wakes up sleeping and drowsy Pokémon")
{
    u32 status;
    PARAMETRIZE { status = STATUS1_SLEEP_TURN(3); }
    PARAMETRIZE { status = STATUS1_DROWSY; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Status1(status); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_ELECTRIC_TERRAIN); }
    } SCENE {
        MESSAGE("The Electric Terrain woke Wobbuffet up!");
    } THEN {
        EXPECT_EQ(player->status1, 0);
    }
}

SINGLE_BATTLE_TEST("Terrain: Fiery Terrain prevents frostbite and thaws out frozen Pokémon")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Status1(STATUS1_FREEZE); Speed(1); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(100); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_FIERY_TERRAIN); }
        TURN { MOVE(opponent, MOVE_ICE_BEAM, WITH_RNG(RNG_SECONDARY_EFFECT, TRUE)); }
    } SCENE {
        MESSAGE("The Fiery Terrain thawed Wobbuffet out!");
    } THEN {
        EXPECT_EQ(player->status1, 0);
    }
}

SINGLE_BATTLE_TEST("Terrain: Watery and Underwater Terrain prevent burns but don't cure them")
{
    u32 environment, status;
    PARAMETRIZE { environment = BATTLE_ENVIRONMENT_PLAIN;      status = 0; }
    PARAMETRIZE { environment = BATTLE_ENVIRONMENT_UNDERWATER; status = 0; }
    PARAMETRIZE { environment = BATTLE_ENVIRONMENT_PLAIN;      status = STATUS1_BURN; }
    GIVEN {
        Environment(environment);
        PLAYER(SPECIES_WOBBUFFET) { Status1(status); Speed(1); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(100); }
    } WHEN {
        if (environment == BATTLE_ENVIRONMENT_PLAIN)
            TURN { MOVE(opponent, MOVE_WATERY_TERRAIN); }
        else
            TURN { }
        TURN { MOVE(opponent, MOVE_WILL_O_WISP, hit: TRUE); }
    } SCENE {
        if (status == 0)
            MESSAGE("Wobbuffet is protected by the terrain!");
    } THEN {
        EXPECT_EQ(player->status1 & STATUS1_BURN, status);
    }
}

SINGLE_BATTLE_TEST("Terrain abilities: Fiery Surge's terrain lasts while the Pokémon is in battle")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_FIERY_SURGE); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { }
        TURN { }
        TURN { }
        TURN { }
        TURN { }
        TURN { }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_FIERY_SURGE);
        MESSAGE("Fire spread across the battlefield!");
        NOT MESSAGE("The fire disappeared from the battlefield.");
    } THEN {
        EXPECT_EQ(gFieldTimers.terrain, B_TERRAIN_FIERY);
    }
}

SINGLE_BATTLE_TEST("Terrain abilities: a Surge's terrain ends 5 turns after the Pokémon leaves battle")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_SANDY_SURGE); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { SWITCH(player, 1); }
        TURN { }
        TURN { }
        TURN { }
        TURN { }
    } SCENE {
        MESSAGE("Sand covered the battlefield!");
        MESSAGE("The sand disappeared from the battlefield.");
    } THEN {
        EXPECT_EQ(gFieldTimers.terrain, B_TERRAIN_NONE);
    }
}

SINGLE_BATTLE_TEST("Terrain abilities: different Surges cancel each other out")
// Both are sent out together, so the first Surge already sees the other one and no terrain starts.
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_FIERY_SURGE); Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_WATERY_SURGE); Speed(1); }
    } WHEN {
        TURN { }
    } SCENE {
        NOT MESSAGE("Fire spread across the battlefield!");
        ABILITY_POPUP(player, ABILITY_FIERY_SURGE);
        MESSAGE("The terrain-summoning abilities canceled each other out!");
    } THEN {
        EXPECT_EQ(gFieldTimers.terrain, B_TERRAIN_NONE);
    }
}

SINGLE_BATTLE_TEST("Terrain abilities: Swift Swim raises Speed by 50% in Watery Terrain")
{
    u32 speed;
    PARAMETRIZE { speed = 70; }
    PARAMETRIZE { speed = 60; }
    GIVEN {
        PLAYER(SPECIES_MAGIKARP) { Ability(ABILITY_SWIFT_SWIM); Speed(speed); }
        OPPONENT(SPECIES_MAGIKARP) { Ability(ABILITY_RATTLED); Speed(100); }
    } WHEN {
        TURN { MOVE(player, MOVE_WATERY_TERRAIN); }
        TURN { MOVE(player, MOVE_SPLASH); MOVE(opponent, MOVE_CELEBRATE); }
    } SCENE {
        if (speed == 70)
        {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_SPLASH, player);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_CELEBRATE, opponent);
        }
        else
        {
            ANIMATION(ANIM_TYPE_MOVE, MOVE_CELEBRATE, opponent);
            ANIMATION(ANIM_TYPE_MOVE, MOVE_SPLASH, player);
        }
    }
}

SINGLE_BATTLE_TEST("Terrain abilities: Sand Rush raises Speed by 50% in Sandy Terrain, not in a sandstorm")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_SAND_RUSH); Speed(70); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(100); }
    } WHEN {
        TURN { MOVE(player, MOVE_SANDSTORM); }
        TURN { MOVE(player, MOVE_SPLASH); MOVE(opponent, MOVE_CELEBRATE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_CELEBRATE, opponent);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SPLASH, player);
    }
}

DOUBLE_BATTLE_TEST("Terrain abilities: Ferry lends its Speed to slower allies in Watery Terrain")
{
    GIVEN {
        PLAYER(SPECIES_MAGIKARP) { Ability(ABILITY_FERRY); Speed(100); }
        PLAYER(SPECIES_WOBBUFFET) { Speed(10); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(90); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(1); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_WATERY_TERRAIN); }
        TURN { MOVE(playerRight, MOVE_SPLASH); MOVE(opponentLeft, MOVE_CELEBRATE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SPLASH, playerRight);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_CELEBRATE, opponentLeft);
    }
}

SINGLE_BATTLE_TEST("Terrain abilities: Camouflage changes the Pokémon's type with the terrain")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_CAMOUFLAGE); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_SANDY_TERRAIN); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_CAMOUFLAGE);
    } THEN {
        EXPECT_EQ(gBattleMons[B_POSITION_PLAYER_LEFT].types[0], TYPE_GROUND);
    }
}

SINGLE_BATTLE_TEST("Terrain abilities: Kecleon's Camouflage changes its type with the terrain and back when it ends")
{
    GIVEN {
        ASSUME(SpeciesHasAbility(SPECIES_KECLEON, ABILITY_CAMOUFLAGE));
        PLAYER(SPECIES_KECLEON);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_WATERY_TERRAIN); }
        TURN {}
        TURN {}
        TURN {}
        TURN {}
    } SCENE {
        ABILITY_POPUP(player, ABILITY_CAMOUFLAGE);
    } THEN {
        EXPECT_EQ(gBattleMons[B_POSITION_PLAYER_LEFT].types[0], TYPE_NORMAL);
    }
}

SINGLE_BATTLE_TEST("Terrain abilities: Kecleon's Camouflage activates on switch-in when a terrain is already up")
{
    GIVEN {
        ASSUME(SpeciesHasAbility(SPECIES_KECLEON, ABILITY_CAMOUFLAGE));
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_KECLEON);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_FIERY_TERRAIN); }
        TURN { SWITCH(player, 1); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_CAMOUFLAGE);
    } THEN {
        EXPECT_EQ(gBattleMons[B_POSITION_PLAYER_LEFT].types[0], TYPE_FIRE);
    }
}

SINGLE_BATTLE_TEST("Terrain abilities: Arena Trap traps foes in a Sand Tomb in Sandy Terrain")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_ARENA_TRAP); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(player, MOVE_SANDY_TERRAIN); }
    } SCENE {
        MESSAGE("Sand covered the battlefield!");
        ABILITY_POPUP(player, ABILITY_ARENA_TRAP);
        MESSAGE("Wobbuffet trapped its foes in a Sand Tomb!");
    } THEN {
        EXPECT(opponent->volatiles.wrapped);
    }
}

SINGLE_BATTLE_TEST("Terrain abilities: Water Veil no longer prevents burns")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_WATER_VEIL); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_WILL_O_WISP, hit: TRUE); }
    } THEN {
        EXPECT(player->status1 & STATUS1_BURN);
    }
}

SINGLE_BATTLE_TEST("Terrain abilities: Hydration cures status in Watery Terrain")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_HYDRATION); Status1(STATUS1_POISON); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_WATERY_TERRAIN); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_HYDRATION);
    } THEN {
        EXPECT_EQ(player->status1, 0);
    }
}

SINGLE_BATTLE_TEST("Terrain abilities: a Surge switching in against a different Surge removes the terrain")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_FIERY_SURGE); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT) { Ability(ABILITY_WATERY_SURGE); }
    } WHEN {
        TURN { SWITCH(opponent, 1); }
    } SCENE {
        MESSAGE("Fire spread across the battlefield!");
        ABILITY_POPUP(opponent, ABILITY_WATERY_SURGE);
        MESSAGE("The terrain-summoning abilities canceled each other out!");
    } THEN {
        EXPECT_EQ(gFieldTimers.terrain, B_TERRAIN_NONE);
    }
}

SINGLE_BATTLE_TEST("Terrain moves: Heat Wave is 50% stronger and can't miss in Fiery Terrain", s16 damage)
{
    enum Move terrainMove = MOVE_NONE;
    PARAMETRIZE { terrainMove = MOVE_CELEBRATE; }
    PARAMETRIZE { terrainMove = MOVE_FIERY_TERRAIN; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { HP(999); MaxHP(999); }
    } WHEN {
        TURN { MOVE(player, terrainMove); }
        TURN { MOVE(player, MOVE_HEAT_WAVE, hit: TRUE, WITH_RNG(RNG_SECONDARY_EFFECT, FALSE)); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_HEAT_WAVE, player);
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        // 1.5x from the terrain's Fire boost and 1.5x from Heat Wave's own power-up.
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(2.25), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Terrain moves: Heat Wave can't miss in Fiery Terrain")
{
    GIVEN {
        ASSUME(GetMoveAccuracy(MOVE_HEAT_WAVE) < 100);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { HP(999); MaxHP(999); }
    } WHEN {
        TURN { MOVE(player, MOVE_FIERY_TERRAIN); }
        TURN { MOVE(player, MOVE_HEAT_WAVE, hit: FALSE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_HEAT_WAVE, player);
        HP_BAR(opponent);
    }
}

SINGLE_BATTLE_TEST("Terrain moves: Fire Spin has double power in Fiery Terrain", s16 damage)
{
    enum Move terrainMove = MOVE_NONE;
    PARAMETRIZE { terrainMove = MOVE_CELEBRATE; }
    PARAMETRIZE { terrainMove = MOVE_FIERY_TERRAIN; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { HP(999); MaxHP(999); }
    } WHEN {
        TURN { MOVE(player, terrainMove); }
        TURN { MOVE(player, MOVE_FIRE_SPIN, hit: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_FIRE_SPIN, player);
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        // 1.5x from the terrain's Fire boost and 2x from Fire Spin's own power-up.
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(3.0), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Terrain moves: Fire Spin's trap deals 1/6 of max HP per turn in Fiery Terrain")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { HP(600); MaxHP(600); }
    } WHEN {
        TURN { MOVE(player, MOVE_FIERY_TERRAIN); }
        TURN { MOVE(player, MOVE_FIRE_SPIN, hit: FALSE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_FIRE_SPIN, player);
        HP_BAR(opponent);
        MESSAGE("The opposing Wobbuffet is hurt by Fire Spin!");
        HP_BAR(opponent, damage: 100);
    }
}

DOUBLE_BATTLE_TEST("Terrain moves: Fire Spin hits both foes in Fiery Terrain")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_FIERY_TERRAIN); }
        TURN { MOVE(playerLeft, MOVE_FIRE_SPIN, target: opponentLeft); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_FIRE_SPIN, playerLeft);
        HP_BAR(opponentLeft);
        HP_BAR(opponentRight);
    } THEN {
        EXPECT(opponentLeft->volatiles.wrapped);
        EXPECT(opponentRight->volatiles.wrapped);
    }
}

DOUBLE_BATTLE_TEST("Terrain moves: Whirlpool hits both foes in Underwater Terrain")
{
    GIVEN {
        Environment(BATTLE_ENVIRONMENT_UNDERWATER);
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_WHIRLPOOL, target: opponentLeft); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_WHIRLPOOL, playerLeft);
        HP_BAR(opponentLeft);
        HP_BAR(opponentRight);
    }
}

DOUBLE_BATTLE_TEST("Terrain moves: Flash Fire doesn't draw in Fire Spin when it hits both foes in Fiery Terrain")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT) { Ability(ABILITY_FLASH_FIRE); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_FIERY_TERRAIN); }
        TURN { MOVE(playerLeft, MOVE_FIRE_SPIN, target: opponentLeft); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_FIRE_SPIN, playerLeft);
        HP_BAR(opponentLeft);
    } THEN {
        // Fire Spin still hits and traps the other foe; the Flash Fire Pokémon absorbs its share.
        EXPECT(opponentLeft->volatiles.wrapped);
        EXPECT_EQ(opponentRight->hp, opponentRight->maxHP);
        EXPECT(opponentRight->volatiles.flashFireBoosted);
    }
}

DOUBLE_BATTLE_TEST("Flash Fire doesn't draw in its partner's Fire moves")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT) { Ability(ABILITY_FLASH_FIRE); }
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_EMBER, target: playerLeft, WITH_RNG(RNG_SECONDARY_EFFECT, FALSE)); }
    } SCENE {
        NOT ABILITY_POPUP(opponentRight, ABILITY_FLASH_FIRE);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_EMBER, opponentLeft);
        HP_BAR(playerLeft);
    }
}

DOUBLE_BATTLE_TEST("Flash Fire still draws in the other side's single-target Fire moves")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT) { Ability(ABILITY_FLASH_FIRE); }
    } WHEN {
        TURN { MOVE(playerLeft, MOVE_EMBER, target: opponentLeft); }
    } SCENE {
        ABILITY_POPUP(opponentRight, ABILITY_FLASH_FIRE);
        NOT HP_BAR(opponentLeft);
    }
}

SINGLE_BATTLE_TEST("Terrain moves: Nature Power becomes a 100-power move of the terrain's type", s16 damage)
{
    enum Move terrainMove = MOVE_NONE;
    PARAMETRIZE { terrainMove = MOVE_CELEBRATE; }
    PARAMETRIZE { terrainMove = MOVE_SANDY_TERRAIN; }
    GIVEN {
        ASSUME(GetMoveType(MOVE_NATURE_POWER) == TYPE_NORMAL);
        ASSUME(GetMovePower(MOVE_NATURE_POWER) == 50);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, terrainMove); }
        TURN { MOVE(player, MOVE_NATURE_POWER); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_NATURE_POWER, player);
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        // Double power, and Sandy Terrain's 50% boost now that it's a Ground move.
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(3.0), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Terrain moves: Nature Power is Fire-type in Fiery Terrain")
{
    GIVEN {
        ASSUME(IsSpeciesOfType(SPECIES_ODDISH, TYPE_GRASS));
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_FIERY_SURGE); }
        OPPONENT(SPECIES_ODDISH);
    } WHEN {
        TURN { MOVE(player, MOVE_NATURE_POWER); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_NATURE_POWER, player);
        MESSAGE("It's super effective!");
    }
}

AI_SINGLE_BATTLE_TEST("Terrain moves: AI sees Nature Power's terrain type and power")
{
    enum Ability surge;
    enum Move expectedMove;
    PARAMETRIZE { surge = ABILITY_NONE; expectedMove = MOVE_HEADBUTT; }
    PARAMETRIZE { surge = ABILITY_WATERY_SURGE; expectedMove = MOVE_NATURE_POWER; }
    GIVEN {
        ASSUME(GetMovePower(MOVE_HEADBUTT) == 70);
        ASSUME(GetMoveType(MOVE_HEADBUTT) == TYPE_NORMAL);
        AI_FLAGS(AI_FLAG_CHECK_BAD_MOVE | AI_FLAG_CHECK_VIABILITY | AI_FLAG_TRY_TO_FAINT);
        PLAYER(SPECIES_WOBBUFFET) { Ability(surge); }
        OPPONENT(SPECIES_KECLEON) { Moves(MOVE_NATURE_POWER, MOVE_HEADBUTT); }
    } WHEN {
        TURN { EXPECT_MOVE(opponent, expectedMove); }
    }
}

SINGLE_BATTLE_TEST("Terrain moves: Surf is 50% stronger in Watery Terrain", s16 damage)
{
    enum Move terrainMove = MOVE_NONE;
    PARAMETRIZE { terrainMove = MOVE_CELEBRATE; }
    PARAMETRIZE { terrainMove = MOVE_WATERY_TERRAIN; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { HP(999); MaxHP(999); }
    } WHEN {
        TURN { MOVE(player, terrainMove); }
        TURN { MOVE(player, MOVE_SURF, hit: TRUE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SURF, player);
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        // 1.5x from the terrain's Water boost and 1.5x from Surf's own power-up.
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(2.25), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Terrain moves: Surf can't miss in Watery Terrain")
{
    GIVEN {
        ASSUME(GetMoveAccuracy(MOVE_SURF) < 100);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { HP(999); MaxHP(999); }
    } WHEN {
        TURN { MOVE(player, MOVE_WATERY_TERRAIN); }
        TURN { MOVE(player, MOVE_SURF, hit: FALSE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SURF, player);
        HP_BAR(opponent);
    }
}

SINGLE_BATTLE_TEST("Terrain moves: Surf fails in Underwater Terrain")
{
    GIVEN {
        Environment(BATTLE_ENVIRONMENT_UNDERWATER);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_SURF); }
    } SCENE {
        MESSAGE("Wobbuffet used Surf!");
        MESSAGE("But it failed!");
        NONE_OF { ANIMATION(ANIM_TYPE_MOVE, MOVE_SURF, player); HP_BAR(opponent); }
    }
}

SINGLE_BATTLE_TEST("Terrain moves: Dive and Dig hit in one turn in their terrain")
{
    enum Move terrainMove = MOVE_NONE, move = MOVE_NONE;
    u32 environment = BATTLE_ENVIRONMENT_PLAIN;
    PARAMETRIZE { terrainMove = MOVE_WATERY_TERRAIN; move = MOVE_DIVE; }
    PARAMETRIZE { terrainMove = MOVE_CELEBRATE;      move = MOVE_DIVE; environment = BATTLE_ENVIRONMENT_UNDERWATER; }
    PARAMETRIZE { terrainMove = MOVE_SANDY_TERRAIN;  move = MOVE_DIG; }
    GIVEN {
        Environment(environment);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET) { HP(999); MaxHP(999); }
    } WHEN {
        TURN { MOVE(player, terrainMove); }
        TURN { MOVE(player, move); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, player);
        HP_BAR(opponent);
    } THEN {
        EXPECT_EQ((u32)gBattleMons[B_POSITION_PLAYER_LEFT].volatiles.multipleTurns, FALSE);
        EXPECT_EQ((u32)gBattleMons[B_POSITION_PLAYER_LEFT].volatiles.semiInvulnerable, STATE_NONE);
    }
}

SINGLE_BATTLE_TEST("Terrain moves: Dive and Dig are 50% stronger in Watery and Sandy Terrain", s16 damage)
{
    enum Move terrainMove = MOVE_NONE, move = MOVE_NONE;
    PARAMETRIZE { terrainMove = MOVE_CELEBRATE;      move = MOVE_DIVE; }
    PARAMETRIZE { terrainMove = MOVE_WATERY_TERRAIN; move = MOVE_DIVE; }
    PARAMETRIZE { terrainMove = MOVE_CELEBRATE;      move = MOVE_DIG; }
    PARAMETRIZE { terrainMove = MOVE_SANDY_TERRAIN;  move = MOVE_DIG; }
    GIVEN {
        // A Power Herb makes them hit in one turn without terrain too.
        ASSUME(GetItemHoldEffect(ITEM_POWER_HERB) == HOLD_EFFECT_POWER_HERB);
        PLAYER(SPECIES_WOBBUFFET) { Item(ITEM_POWER_HERB); }
        OPPONENT(SPECIES_WOBBUFFET) { HP(999); MaxHP(999); }
    } WHEN {
        TURN { MOVE(player, terrainMove); }
        TURN { MOVE(player, move); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, player);
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        // 1.5x from the terrain's type boost and 1.5x from the move's own power-up.
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(2.25), results[1].damage);
        EXPECT_MUL_EQ(results[2].damage, Q_4_12(2.25), results[3].damage);
    }
}

SINGLE_BATTLE_TEST("Terrain moves: Dive isn't powered up in Underwater Terrain beyond the terrain's boost", s16 damage)
{
    u32 environment;
    PARAMETRIZE { environment = BATTLE_ENVIRONMENT_PLAIN; }
    PARAMETRIZE { environment = BATTLE_ENVIRONMENT_UNDERWATER; }
    GIVEN {
        Environment(environment);
        PLAYER(SPECIES_WOBBUFFET) { Item(ITEM_POWER_HERB); }
        OPPONENT(SPECIES_WOBBUFFET) { HP(999); MaxHP(999); }
    } WHEN {
        TURN { MOVE(player, MOVE_DIVE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_DIVE, player);
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(1.5), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Terrain moves: Ingrain heals 1/8 of max HP per turn in Grassy Terrain")
{
    enum Move terrainMove = MOVE_NONE;
    u32 divisor = 0;
    PARAMETRIZE { terrainMove = MOVE_CELEBRATE;      divisor = 16; }
    PARAMETRIZE { terrainMove = MOVE_GRASSY_TERRAIN; divisor = 8; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { HP(1); MaxHP(160); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, terrainMove); MOVE(player, MOVE_INGRAIN); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_INGRAIN, player);
        HP_BAR(player, damage: -(160 / divisor));
    }
}

SINGLE_BATTLE_TEST("Terrain moves: Growth raises Sp. Atk by 2 in Grassy Terrain")
{
    enum Move terrainMove = MOVE_NONE;
    s32 spAtkStages = 0;
    PARAMETRIZE { terrainMove = MOVE_CELEBRATE;      spAtkStages = 1; }
    PARAMETRIZE { terrainMove = MOVE_GRASSY_TERRAIN; spAtkStages = 2; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, terrainMove); MOVE(player, MOVE_GROWTH); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_GROWTH, player);
    } THEN {
        EXPECT_EQ(gBattleMons[B_POSITION_PLAYER_LEFT].statStages[STAT_ATK], DEFAULT_STAT_STAGE + 1);
        EXPECT_EQ(gBattleMons[B_POSITION_PLAYER_LEFT].statStages[STAT_SPATK], DEFAULT_STAT_STAGE + spAtkStages);
    }
}

SINGLE_BATTLE_TEST("Terrain moves: the Camouflage move takes the terrain's type, except Misty and Psychic Terrain's")
{
    enum Move terrainMove = MOVE_NONE;
    enum Type type = TYPE_NONE;
    PARAMETRIZE { terrainMove = MOVE_FIERY_TERRAIN; type = TYPE_FIRE; }
    PARAMETRIZE { terrainMove = MOVE_SANDY_TERRAIN; type = TYPE_GROUND; }
    PARAMETRIZE { terrainMove = MOVE_MISTY_TERRAIN; type = gBattleEnvironmentInfo[BATTLE_ENVIRONMENT_PLAIN].camouflageType; }
    GIVEN {
        Environment(BATTLE_ENVIRONMENT_PLAIN);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, terrainMove); MOVE(player, MOVE_CAMOUFLAGE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_CAMOUFLAGE, player);
    } THEN {
        EXPECT_EQ(gBattleMons[B_POSITION_PLAYER_LEFT].types[0], type);
    }
}

static enum BattleTerrain MapTerrainAt(u32 map, u32 environment)
{
    struct WarpData saved = gSaveBlock1Ptr->location;
    u32 savedEnvironment = gBattleEnvironment;
    u32 savedFlags = gBattleTypeFlags;
    enum BattleTerrain terrain;

    gSaveBlock1Ptr->location.mapGroup = MAP_GROUP(map);
    gSaveBlock1Ptr->location.mapNum = MAP_NUM(map);
    gBattleEnvironment = environment;
    gBattleTypeFlags = 0;
    terrain = GetMapTerrain();
    gSaveBlock1Ptr->location = saved;
    gBattleEnvironment = savedEnvironment;
    gBattleTypeFlags = savedFlags;
    return terrain;
}

TEST("Terrain: some places have their own terrain")
{
    EXPECT_EQ(MapTerrainAt(MAP_PETALBURG_WOODS, BATTLE_ENVIRONMENT_GRASS), B_TERRAIN_GRASSY);
    EXPECT_EQ(MapTerrainAt(MAP_RANDOM_DUNGEON_FOREST, BATTLE_ENVIRONMENT_GRASS), B_TERRAIN_GRASSY);
    EXPECT_EQ(MapTerrainAt(MAP_VIRIDIAN_FOREST, BATTLE_ENVIRONMENT_GRASS), B_TERRAIN_GRASSY);
    EXPECT_EQ(MapTerrainAt(MAP_NEW_MAUVILLE_INSIDE, BATTLE_ENVIRONMENT_BUILDING), B_TERRAIN_ELECTRIC);
    EXPECT_EQ(MapTerrainAt(MAP_RANDOM_DUNGEON_NEW_MAUVILLE, BATTLE_ENVIRONMENT_BUILDING), B_TERRAIN_ELECTRIC);
    EXPECT_EQ(MapTerrainAt(MAP_POWER_PLANT, BATTLE_ENVIRONMENT_BUILDING), B_TERRAIN_ELECTRIC);
    EXPECT_EQ(MapTerrainAt(MAP_ROUTE111, BATTLE_ENVIRONMENT_SAND), B_TERRAIN_SANDY);
    EXPECT_EQ(MapTerrainAt(MAP_MIRAGE_TOWER_1F, BATTLE_ENVIRONMENT_SAND), B_TERRAIN_SANDY);
    EXPECT_EQ(MapTerrainAt(MAP_RANDOM_DUNGEON_DESERT, BATTLE_ENVIRONMENT_CAVE), B_TERRAIN_SANDY);
    EXPECT_EQ(MapTerrainAt(MAP_SHOAL_CAVE_LOW_TIDE_ICE_ROOM, BATTLE_ENVIRONMENT_CAVE), B_TERRAIN_ICY);
    EXPECT_EQ(MapTerrainAt(MAP_FOUR_ISLAND_ICEFALL_CAVE_1F, BATTLE_ENVIRONMENT_CAVE), B_TERRAIN_ICY);
    EXPECT_EQ(MapTerrainAt(MAP_ROUTE110, BATTLE_ENVIRONMENT_WATER), B_TERRAIN_WATERY);
    EXPECT_EQ(MapTerrainAt(MAP_GRANITE_CAVE_B2F, BATTLE_ENVIRONMENT_POND), B_TERRAIN_WATERY);
    EXPECT_EQ(MapTerrainAt(MAP_ROUTE124, BATTLE_ENVIRONMENT_UNDERWATER), B_TERRAIN_UNDERWATER);
}

TEST("Terrain: places without their own terrain have none")
{
    // Route 111's grassy ends aren't desert, and beaches elsewhere aren't either.
    EXPECT_EQ(MapTerrainAt(MAP_ROUTE111, BATTLE_ENVIRONMENT_GRASS), B_TERRAIN_NONE);
    EXPECT_EQ(MapTerrainAt(MAP_ROUTE109, BATTLE_ENVIRONMENT_SAND), B_TERRAIN_NONE);
    EXPECT_EQ(MapTerrainAt(MAP_ROUTE101, BATTLE_ENVIRONMENT_GRASS), B_TERRAIN_NONE);
    EXPECT_EQ(MapTerrainAt(MAP_GRANITE_CAVE_1F, BATTLE_ENVIRONMENT_CAVE), B_TERRAIN_NONE);
}

TEST("Terrain: surfing in an icy cave is still Icy Terrain")
{
    EXPECT_EQ(MapTerrainAt(MAP_SHOAL_CAVE_HIGH_TIDE_ENTRANCE_ROOM, BATTLE_ENVIRONMENT_POND), B_TERRAIN_ICY);
}
