#include "global.h"
#include "test/battle.h"

// Hack: tracker weathers (include/tracker_weather.h).

ASSUMPTIONS
{
    ASSUME(GetMoveWeatherType(MOVE_THUNDERSTORM) == BATTLE_WEATHER_THUNDERSTORM);
    ASSUME(GetMoveWeatherType(MOVE_SNOWSTORM) == BATTLE_WEATHER_SNOW);
    ASSUME(GetMoveWeatherType(MOVE_RAIN_DANCE) == BATTLE_WEATHER_RAIN);
    ASSUME(GetMoveWeatherType(MOVE_SUNNY_DAY) == BATTLE_WEATHER_SUN);
    ASSUME(GetMoveCategory(MOVE_SCRATCH) == DAMAGE_CATEGORY_PHYSICAL);
    ASSUME(GetMoveType(MOVE_SCRATCH) == TYPE_NORMAL);
    ASSUME(GetMoveType(MOVE_THUNDER_SHOCK) == TYPE_ELECTRIC);
    ASSUME(GetMoveCategory(MOVE_THUNDER_SHOCK) == DAMAGE_CATEGORY_SPECIAL);
}

SINGLE_BATTLE_TEST("Weathers: Thunderstorm starts with a message and lasts 5 turns")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_THUNDERSTORM); }
        TURN {}
        TURN {}
        TURN {}
        TURN {}
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_THUNDERSTORM, player);
        MESSAGE("A thunderstorm began to rumble!");
        MESSAGE("The thunderstorm rumbles on.");
        MESSAGE("The thunderstorm rumbles on.");
        MESSAGE("The thunderstorm rumbles on.");
        MESSAGE("The thunderstorm rumbles on.");
        MESSAGE("The thunderstorm passed.");
    }
}

SINGLE_BATTLE_TEST("Weathers: Thunderstorm powers up Electric moves by 50%", s16 damage)
{
    enum Move move;
    PARAMETRIZE { move = MOVE_CELEBRATE; }
    PARAMETRIZE { move = MOVE_THUNDERSTORM; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, move); }
        TURN { MOVE(player, MOVE_THUNDER_SHOCK); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(1.5), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Weathers: Thunderstorm doesn't change other moves' power", s16 damage)
{
    enum Move move;
    PARAMETRIZE { move = MOVE_CELEBRATE; }
    PARAMETRIZE { move = MOVE_THUNDERSTORM; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, move); }
        TURN { MOVE(player, MOVE_SCRATCH); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_EQ(results[0].damage, results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Weathers: Thunder and Thunderbolt never miss in a Thunderstorm")
{
    enum Move move;
    PARAMETRIZE { move = MOVE_THUNDER; }
    PARAMETRIZE { move = MOVE_THUNDERBOLT; }
    PASSES_RANDOMLY(100, 100, RNG_ACCURACY);
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_THUNDERSTORM); }
        TURN { MOVE(player, move); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, player);
    }
}

SINGLE_BATTLE_TEST("Weathers: Electric moves never miss Steel-types in a Thunderstorm")
{
    PASSES_RANDOMLY(100, 100, RNG_ACCURACY);
    GIVEN {
        ASSUME(GetMoveType(MOVE_ZAP_CANNON) == TYPE_ELECTRIC);
        ASSUME(GetMoveAccuracy(MOVE_ZAP_CANNON) < 100);
        ASSUME(GetSpeciesType(SPECIES_SKARMORY, 0) == TYPE_STEEL || GetSpeciesType(SPECIES_SKARMORY, 1) == TYPE_STEEL);
        ASSUME(GetSpeciesType(SPECIES_SKARMORY, 0) != TYPE_GROUND && GetSpeciesType(SPECIES_SKARMORY, 1) != TYPE_GROUND);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_SKARMORY);
    } WHEN {
        TURN { MOVE(opponent, MOVE_THUNDERSTORM); }
        TURN { MOVE(player, MOVE_ZAP_CANNON); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_ZAP_CANNON, player);
    }
}

SINGLE_BATTLE_TEST("Weathers: Electric moves can still miss other types in a Thunderstorm")
{
    PASSES_RANDOMLY(GetMoveAccuracy(MOVE_ZAP_CANNON), 100, RNG_ACCURACY);
    GIVEN {
        ASSUME(GetMoveAccuracy(MOVE_ZAP_CANNON) < 100);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_THUNDERSTORM); }
        TURN { MOVE(player, MOVE_ZAP_CANNON); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_ZAP_CANNON, player);
    }
}

SINGLE_BATTLE_TEST("Weathers: Heavy Rain raises Grass-types' Defense by 25%", s16 damage)
{
    enum Move move;
    PARAMETRIZE { move = MOVE_CELEBRATE; }
    PARAMETRIZE { move = MOVE_RAIN_DANCE; }
    GIVEN {
        ASSUME(GetSpeciesType(SPECIES_TANGELA, 0) == TYPE_GRASS || GetSpeciesType(SPECIES_TANGELA, 1) == TYPE_GRASS);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_TANGELA);
    } WHEN {
        TURN { MOVE(opponent, move); }
        TURN { MOVE(player, MOVE_SCRATCH); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[1].damage, Q_4_12(1.25), results[0].damage);
    }
}

SINGLE_BATTLE_TEST("Weathers: Harsh Sunlight raises Grass-types' Sp. Def by 25%", s16 damage)
{
    enum Move move;
    PARAMETRIZE { move = MOVE_CELEBRATE; }
    PARAMETRIZE { move = MOVE_SUNNY_DAY; }
    GIVEN {
        ASSUME(GetSpeciesType(SPECIES_TANGELA, 0) == TYPE_GRASS || GetSpeciesType(SPECIES_TANGELA, 1) == TYPE_GRASS);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_TANGELA);
    } WHEN {
        TURN { MOVE(opponent, move); }
        TURN { MOVE(player, MOVE_THUNDER_SHOCK); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[1].damage, Q_4_12(1.25), results[0].damage);
    }
}

SINGLE_BATTLE_TEST("Weathers: Heavy Rain and Harsh Sunlight don't change Grass-types' other defense", s16 damage)
{
    enum Move weatherMove, attack;
    PARAMETRIZE { weatherMove = MOVE_CELEBRATE;  attack = MOVE_THUNDER_SHOCK; }
    PARAMETRIZE { weatherMove = MOVE_RAIN_DANCE; attack = MOVE_THUNDER_SHOCK; }
    PARAMETRIZE { weatherMove = MOVE_CELEBRATE;  attack = MOVE_SCRATCH; }
    PARAMETRIZE { weatherMove = MOVE_SUNNY_DAY;  attack = MOVE_SCRATCH; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_TANGELA);
    } WHEN {
        TURN { MOVE(opponent, weatherMove); }
        TURN { MOVE(player, attack); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_EQ(results[0].damage, results[1].damage);
        EXPECT_EQ(results[2].damage, results[3].damage);
    }
}

SINGLE_BATTLE_TEST("Weathers: Snowstorm raises Ice-types' Defense by 50%", s16 damage)
{
    enum Move move;
    PARAMETRIZE { move = MOVE_CELEBRATE; }
    PARAMETRIZE { move = MOVE_SNOWSTORM; }
    GIVEN {
        ASSUME(GetSpeciesType(SPECIES_GLALIE, 0) == TYPE_ICE || GetSpeciesType(SPECIES_GLALIE, 1) == TYPE_ICE);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_GLALIE);
    } WHEN {
        TURN { MOVE(opponent, move); }
        TURN { MOVE(player, MOVE_SCRATCH); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[1].damage, Q_4_12(1.5), results[0].damage);
    }
}

SINGLE_BATTLE_TEST("Weathers: Snowstorm doesn't damage Pokémon")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_SNOWSTORM); }
        TURN {}
    } SCENE {
        MESSAGE("A snowstorm began to rage!");
        NONE_OF {
            HP_BAR(player);
            HP_BAR(opponent);
        }
        MESSAGE("The snowstorm rages on.");
    }
}

SINGLE_BATTLE_TEST("Weathers: the Snowstorm move is Hail renamed")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_SNOWSTORM); }
    } SCENE {
        MESSAGE("Wobbuffet used Snowstorm!");
        MESSAGE("A snowstorm began to rage!");
    }
}

SINGLE_BATTLE_TEST("Weathers: Aeroblast summons Heavy Rain")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_AEROBLAST); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_AEROBLAST, player);
        HP_BAR(opponent);
        MESSAGE("A heavy rain began to fall!");
    } THEN {
        EXPECT(gBattleWeather & B_WEATHER_RAIN);
    }
}

SINGLE_BATTLE_TEST("Weathers: Blizzard has 50% accuracy in Harsh Sunlight")
{
    PASSES_RANDOMLY(50, 100, RNG_ACCURACY);
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_SUNNY_DAY); }
        TURN { MOVE(player, MOVE_BLIZZARD); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BLIZZARD, player);
    }
}

SINGLE_BATTLE_TEST("Weathers: Blizzard never misses in a Snowstorm")
{
    PASSES_RANDOMLY(100, 100, RNG_ACCURACY);
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_SNOWSTORM); }
        TURN { MOVE(player, MOVE_BLIZZARD); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_BLIZZARD, player);
    }
}

SINGLE_BATTLE_TEST("Weathers: Thunder has 50% accuracy in Harsh Sunlight")
{
    PASSES_RANDOMLY(50, 100, RNG_ACCURACY);
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_SUNNY_DAY); }
        TURN { MOVE(player, MOVE_THUNDER); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_THUNDER, player);
    }
}

SINGLE_BATTLE_TEST("Weathers: Mist lasts 8 turns when used in a Snowstorm")
{
    enum Move weatherMove;
    PARAMETRIZE { weatherMove = MOVE_CELEBRATE; }
    PARAMETRIZE { weatherMove = MOVE_SNOWSTORM; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Speed(10); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(20); }
    } WHEN {
        TURN { MOVE(opponent, weatherMove); MOVE(player, MOVE_MIST); }
        TURN {}
        TURN {}
        TURN {}
        TURN {}
        TURN {}
        TURN {}
        TURN { MOVE(opponent, MOVE_GROWL); }
    } SCENE {
        MESSAGE("Wobbuffet surrounds itself with a protective mist!");
        MESSAGE("The opposing Wobbuffet used Growl!");
        if (weatherMove == MOVE_SNOWSTORM)
            MESSAGE("Wobbuffet is protected by the mist!");
        else
            NOT MESSAGE("Wobbuffet is protected by the mist!");
    }
}

SINGLE_BATTLE_TEST("Weathers: Weather Ball is Electric-type in a Thunderstorm and Ground-type in a sandstorm")
{
    enum Move weatherMove;
    enum Species species;
    PARAMETRIZE { weatherMove = MOVE_THUNDERSTORM; species = SPECIES_SANDSHREW; }
    PARAMETRIZE { weatherMove = MOVE_SANDSTORM;    species = SPECIES_PIDGEY; }
    GIVEN {
        ASSUME(GetSpeciesType(SPECIES_SANDSHREW, 0) == TYPE_GROUND || GetSpeciesType(SPECIES_SANDSHREW, 1) == TYPE_GROUND);
        ASSUME(GetSpeciesType(SPECIES_PIDGEY, 0) == TYPE_FLYING || GetSpeciesType(SPECIES_PIDGEY, 1) == TYPE_FLYING);
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(species);
    } WHEN {
        TURN { MOVE(opponent, weatherMove); MOVE(player, MOVE_WEATHER_BALL); }
    } SCENE {
        MESSAGE("Wobbuffet used Weather Ball!");
        if (species == SPECIES_SANDSHREW)
            MESSAGE("It doesn't affect the opposing Sandshrew…");
        else
            MESSAGE("It doesn't affect the opposing Pidgey…");
    }
}

SINGLE_BATTLE_TEST("Weathers: Morning Sun and Synthesis heal 2/3 in Harsh Sunlight, 1/8 in Heavy Rain and 1/2 otherwise")
{
    enum Move move, weatherMove;
    s32 heal;
    PARAMETRIZE { move = MOVE_MORNING_SUN; weatherMove = MOVE_SUNNY_DAY;    heal = 160; }
    PARAMETRIZE { move = MOVE_MORNING_SUN; weatherMove = MOVE_RAIN_DANCE;   heal = 30; }
    PARAMETRIZE { move = MOVE_MORNING_SUN; weatherMove = MOVE_SANDSTORM;    heal = 120; }
    PARAMETRIZE { move = MOVE_MORNING_SUN; weatherMove = MOVE_THUNDERSTORM; heal = 120; }
    PARAMETRIZE { move = MOVE_SYNTHESIS;   weatherMove = MOVE_SUNNY_DAY;    heal = 160; }
    PARAMETRIZE { move = MOVE_SYNTHESIS;   weatherMove = MOVE_RAIN_DANCE;   heal = 30; }
    PARAMETRIZE { move = MOVE_SYNTHESIS;   weatherMove = MOVE_SNOWSTORM;    heal = 120; }
    GIVEN {
        WITH_CONFIG(B_TIME_OF_DAY_HEALING_MOVES, GEN_3);
        PLAYER(SPECIES_WOBBUFFET) { HP(1); MaxHP(240); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, weatherMove); MOVE(player, move); }
    } SCENE {
        HP_BAR(player, damage: -heal);
    }
}

SINGLE_BATTLE_TEST("Weathers: Moonlight heals 1/8 in Harsh Sunlight and 1/2 otherwise")
{
    enum Move weatherMove;
    s32 heal;
    PARAMETRIZE { weatherMove = MOVE_SUNNY_DAY;  heal = 30; }
    PARAMETRIZE { weatherMove = MOVE_RAIN_DANCE; heal = 120; }
    PARAMETRIZE { weatherMove = MOVE_CELEBRATE;  heal = 120; }
    GIVEN {
        WITH_CONFIG(B_TIME_OF_DAY_HEALING_MOVES, GEN_3);
        PLAYER(SPECIES_WOBBUFFET) { HP(1); MaxHP(240); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, weatherMove); MOVE(player, MOVE_MOONLIGHT); }
    } SCENE {
        HP_BAR(player, damage: -heal);
    }
}
