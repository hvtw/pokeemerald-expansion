#include "global.h"
#include "test/battle.h"
#include "tracker_weather.h"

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

SINGLE_BATTLE_TEST("Weather abilities: the weather lasts while the Pokémon is in battle")
{
    enum Ability ability;
    PARAMETRIZE { ability = ABILITY_DRIZZLE; }
    PARAMETRIZE { ability = ABILITY_DROUGHT; }
    PARAMETRIZE { ability = ABILITY_SAND_STREAM; }
    PARAMETRIZE { ability = ABILITY_SNOW_WARNING; }
    PARAMETRIZE { ability = ABILITY_THUNDER_WARNING; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ability); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { }
        TURN { }
        TURN { }
        TURN { }
        TURN { }
        TURN { }
        TURN { }
    } SCENE {
        ABILITY_POPUP(player, ability);
        NONE_OF {
            MESSAGE("The heavy rain stopped.");
            MESSAGE("The sunlight faded.");
            MESSAGE("The sandstorm subsided.");
            MESSAGE("The snowstorm stopped.");
            MESSAGE("The thunderstorm passed.");
        }
    } THEN {
        EXPECT(gBattleWeather & gBattleWeatherInfo[GetWeatherAbilityWeather(ability)].flag);
        EXPECT_EQ(gBattleStruct->weatherDuration, 0);
    }
}

SINGLE_BATTLE_TEST("Weather abilities: Thunder Warning starts a Thunderstorm")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_THUNDER_WARNING); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_THUNDER_WARNING);
        MESSAGE("A thunderstorm began to rumble!");
    } THEN {
        EXPECT(gBattleWeather & B_WEATHER_THUNDERSTORM);
    }
}

SINGLE_BATTLE_TEST("Weather abilities: the weather ends 5 turns after the Pokémon leaves battle")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_DRIZZLE); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { SWITCH(player, 1); }
        TURN { }
        TURN { }
        TURN { }
        TURN { }
    } SCENE {
        MESSAGE("A heavy rain began to fall!");
        MESSAGE("The heavy rain stopped.");
    } THEN {
        EXPECT_EQ(gBattleWeather, B_WEATHER_NONE);
    }
}

SINGLE_BATTLE_TEST("Weather abilities: different weather abilities cancel each other out")
// Both are sent out together, so the first ability already sees the other one and no weather starts.
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_DRIZZLE); Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_DROUGHT); Speed(1); }
    } WHEN {
        TURN { }
    } SCENE {
        NOT MESSAGE("A heavy rain began to fall!");
        ABILITY_POPUP(player, ABILITY_DRIZZLE);
        MESSAGE("The weather-summoning abilities canceled each other out!");
    } THEN {
        EXPECT_EQ(gBattleWeather, B_WEATHER_NONE);
    }
}

SINGLE_BATTLE_TEST("Weather abilities: one switching in against a different one removes the weather")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_SAND_STREAM); }
        OPPONENT(SPECIES_WOBBUFFET);
        OPPONENT(SPECIES_WYNAUT) { Ability(ABILITY_THUNDER_WARNING); }
    } WHEN {
        TURN { SWITCH(opponent, 1); }
    } SCENE {
        MESSAGE("A sandstorm kicked up!");
        ABILITY_POPUP(opponent, ABILITY_THUNDER_WARNING);
        MESSAGE("The weather-summoning abilities canceled each other out!");
    } THEN {
        EXPECT_EQ(gBattleWeather, B_WEATHER_NONE);
    }
}

SINGLE_BATTLE_TEST("Weather abilities: a cancelled-out weather comes back when the other Pokémon faints")
{
    GIVEN {
        ASSUME(GetMoveCategory(MOVE_SCRATCH) != DAMAGE_CATEGORY_STATUS);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_THUNDER_WARNING); HP(1); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_DROUGHT); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SCRATCH); SEND_OUT(player, 1); }
    } SCENE {
        MESSAGE("The weather-summoning abilities canceled each other out!");
        MESSAGE("Wobbuffet fainted!");
        ABILITY_POPUP(opponent, ABILITY_DROUGHT);
        MESSAGE("The sunlight turned harsh!");
    } THEN {
        EXPECT(gBattleWeather & B_WEATHER_SUN);
        EXPECT_EQ(gFieldTimers.weatherAbility, ABILITY_DROUGHT);
    }
}

SINGLE_BATTLE_TEST("Weather abilities: a cancelled-out weather comes back when the other Pokémon switches out")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_THUNDER_WARNING); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_DROUGHT); }
    } WHEN {
        TURN { SWITCH(player, 1); }
        TURN { MOVE(player, MOVE_RAIN_DANCE); }
    } SCENE {
        MESSAGE("The weather-summoning abilities canceled each other out!");
        ABILITY_POPUP(opponent, ABILITY_DROUGHT);
        MESSAGE("The sunlight turned harsh!");
        MESSAGE("Wynaut used Rain Dance!");
        NOT MESSAGE("A heavy rain began to fall!");
    } THEN {
        EXPECT(gBattleWeather & B_WEATHER_SUN);
    }
}

DOUBLE_BATTLE_TEST("Weather abilities: a cancelled-out weather stays away while a different one is still on the field")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_THUNDER_WARNING); HP(1); }
        PLAYER(SPECIES_WYNAUT) { Ability(ABILITY_SAND_STREAM); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_DROUGHT); }
        OPPONENT(SPECIES_WYNAUT);
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_SCRATCH, target: playerLeft); SEND_OUT(playerLeft, 2); }
    } SCENE {
        MESSAGE("Wobbuffet fainted!");
        NOT ABILITY_POPUP(opponentLeft, ABILITY_DROUGHT);
    } THEN {
        EXPECT_EQ(gBattleWeather, B_WEATHER_NONE);
    }
}

SINGLE_BATTLE_TEST("Weather abilities: a weather move fails while the ability's Pokémon is on the field")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_THUNDER_WARNING); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); MOVE(opponent, MOVE_SUNNY_DAY); }
    } SCENE {
        MESSAGE("A thunderstorm began to rumble!");
        MESSAGE("The opposing Wobbuffet used Sunny Day!");
        NOT MESSAGE("The sunlight turned harsh!");
        MESSAGE("But it failed!");
    } THEN {
        EXPECT(gBattleWeather & B_WEATHER_THUNDERSTORM);
        EXPECT_EQ(gFieldTimers.weatherAbility, ABILITY_THUNDER_WARNING);
    }
}

SINGLE_BATTLE_TEST("Weather abilities: a weather move fails while an ally with the ability is on the field")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_DROUGHT); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_RAIN_DANCE); }
    } SCENE {
        MESSAGE("Wobbuffet used Rain Dance!");
        NOT MESSAGE("A heavy rain began to fall!");
    } THEN {
        EXPECT(gBattleWeather & B_WEATHER_SUN);
    }
}

SINGLE_BATTLE_TEST("Weather abilities: after the Pokémon leaves the field, a weather move replaces its weather for 5 turns")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_THUNDER_WARNING); }
        PLAYER(SPECIES_WYNAUT);
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { SWITCH(player, 1); MOVE(opponent, MOVE_SUNNY_DAY); }
        TURN { }
        TURN { }
        TURN { }
        TURN { }
    } SCENE {
        MESSAGE("A thunderstorm began to rumble!");
        MESSAGE("The sunlight turned harsh!");
        MESSAGE("The sunlight faded.");
    } THEN {
        EXPECT_EQ(gBattleWeather, B_WEATHER_NONE);
    }
}

SINGLE_BATTLE_TEST("Weather abilities: Chlorophyll raises Speed by 50% in Harsh Sunlight")
{
    u32 speed;
    PARAMETRIZE { speed = 149; }
    PARAMETRIZE { speed = 151; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_CHLOROPHYLL); Speed(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Speed(speed); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_SUNNY_DAY); }
        TURN { MOVE(player, MOVE_CELEBRATE); MOVE(opponent, MOVE_CELEBRATE); }
    } SCENE {
        MESSAGE("The opposing Wobbuffet used Sunny Day!");
        if (speed == 149) {
            MESSAGE("Wobbuffet used Celebrate!");
            MESSAGE("The opposing Wobbuffet used Celebrate!");
        } else {
            MESSAGE("The opposing Wobbuffet used Celebrate!");
            MESSAGE("Wobbuffet used Celebrate!");
        }
    }
}

SINGLE_BATTLE_TEST("Weather abilities: Overcharge raises Sp. Atk by 50% in a Thunderstorm", s16 damage)
{
    enum Ability ability;
    PARAMETRIZE { ability = ABILITY_STATIC; }
    PARAMETRIZE { ability = ABILITY_OVERCHARGE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ability); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_THUNDERSTORM); MOVE(player, MOVE_EMBER); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, Q_4_12(1.5), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Weather abilities: Overcharge loses 1/8 of max HP each turn in a Thunderstorm")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_OVERCHARGE); HP(200); MaxHP(200); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_THUNDERSTORM); }
    } SCENE {
        MESSAGE("The opposing Wobbuffet used Thunderstorm!");
        ABILITY_POPUP(player, ABILITY_OVERCHARGE);
        HP_BAR(player, damage: 25);
    }
}

SINGLE_BATTLE_TEST("Weather abilities: Overcharge does nothing outside a Thunderstorm")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_OVERCHARGE); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(opponent, MOVE_RAIN_DANCE); }
    } SCENE {
        NONE_OF {
            ABILITY_POPUP(player, ABILITY_OVERCHARGE);
            HP_BAR(player);
        }
    }
}
