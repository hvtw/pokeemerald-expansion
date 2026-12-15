#include "global.h"
#include "test/battle.h"

// Tests for this hack's batch 2 abilities (the ones with more complex effects).
// Effects come from the Pokémon Tracker's ability descriptions.

SINGLE_BATTLE_TEST("Twin Beat makes a damaging move hit twice at half power")
{
    s16 hit1, hit2;
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TWIN_BEAT); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
        HP_BAR(opponent, captureDamage: &hit1);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
        HP_BAR(opponent, captureDamage: &hit2);
        MESSAGE("The Pokémon was hit 2 times!");
    } THEN {
        EXPECT_EQ(hit1 > 0, TRUE);
        EXPECT_EQ(hit2 > 0, TRUE);
    }
}

SINGLE_BATTLE_TEST("Triple Threat makes a damaging move hit three times at a third of its power", s16 damage)
{
    enum Ability ability = ABILITY_NONE;
    PARAMETRIZE { ability = ABILITY_TELEPATHY; }
    PARAMETRIZE { ability = ABILITY_TRIPLE_THREAT; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ability); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
        if (ability == ABILITY_TRIPLE_THREAT)
        {
            HP_BAR(opponent);
            HP_BAR(opponent);
            MESSAGE("The Pokémon was hit 3 times!");
        }
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, UQ_4_12(0.3333), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Twin Beat doesn't change moves that already hit more than once")
{
    GIVEN {
        ASSUME(GetMoveStrikeCount(MOVE_DOUBLE_KICK) == 2);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TWIN_BEAT); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(player, MOVE_DOUBLE_KICK); }
    } SCENE {
        MESSAGE("The Pokémon was hit 2 times!");
    }
}

SINGLE_BATTLE_TEST("Twin Beat and Triple Threat don't split moves that deal set damage")
{
    enum Ability ability = ABILITY_NONE;
    enum Move move = MOVE_NONE;
    PARAMETRIZE { ability = ABILITY_TWIN_BEAT;     move = MOVE_NIGHT_SHADE; }
    PARAMETRIZE { ability = ABILITY_TRIPLE_THREAT; move = MOVE_NIGHT_SHADE; }
    PARAMETRIZE { ability = ABILITY_TWIN_BEAT;     move = MOVE_DRAGON_RAGE; }
    PARAMETRIZE { ability = ABILITY_TRIPLE_THREAT; move = MOVE_SUPER_FANG; }
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_NIGHT_SHADE) == EFFECT_LEVEL_DAMAGE);
        ASSUME(GetMoveEffect(MOVE_DRAGON_RAGE) == EFFECT_LEVEL_DAMAGE);
        ASSUME(GetMoveEffect(MOVE_SUPER_FANG) == EFFECT_FIXED_PERCENT_DAMAGE);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ability); Level(50); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); HP(200); MaxHP(200); }
    } WHEN {
        TURN { MOVE(player, move); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, move, player);
        if (move == MOVE_NIGHT_SHADE || move == MOVE_DRAGON_RAGE)
            HP_BAR(opponent, damage: 50);
        else
            HP_BAR(opponent, damage: 100);
        NONE_OF {
            ANIMATION(ANIM_TYPE_MOVE, move, player);
            MESSAGE("The Pokémon was hit 2 times!");
        }
    }
}

SINGLE_BATTLE_TEST("Phoenix Down brings the Pokémon back with half its HP the first time it faints")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_PHOENIX_DOWN); HP(1); MaxHP(100); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
    } SCENE {
        ABILITY_POPUP(opponent, ABILITY_PHOENIX_DOWN);
        MESSAGE("The opposing Wobbuffet rose from the ashes!");
        NOT MESSAGE("The opposing Wobbuffet fainted!");
    } THEN {
        EXPECT_EQ(opponent->hp, 50);
    }
}

SINGLE_BATTLE_TEST("Phoenix Down only works once per battle")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_PHOENIX_DOWN); HP(1); MaxHP(2); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
        TURN { MOVE(player, MOVE_TACKLE); SEND_OUT(opponent, 1); }
    } SCENE {
        ABILITY_POPUP(opponent, ABILITY_PHOENIX_DOWN);
        MESSAGE("The opposing Wobbuffet fainted!");
    }
}

SINGLE_BATTLE_TEST("Vengeance curses the attacker that knocked the Pokémon out")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_VENGEANCE); HP(1); }
        OPPONENT(SPECIES_WOBBUFFET);
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); SEND_OUT(opponent, 1); }
    } SCENE {
        MESSAGE("The opposing Wobbuffet fainted!");
        ABILITY_POPUP(opponent, ABILITY_VENGEANCE);
        MESSAGE("Wobbuffet was cursed by the opposing Wobbuffet!");
        HP_BAR(player);
    } THEN {
        EXPECT(player->volatiles.cursed);
    }
}

SINGLE_BATTLE_TEST("Hibernate restores 1/8 of max HP at the end of each turn while asleep")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_HIBERNATE); Status1(STATUS1_SLEEP_TURN(5)); HP(1); MaxHP(80); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN {}
    } SCENE {
        ABILITY_POPUP(player, ABILITY_HIBERNATE);
        HP_BAR(player, damage: -10);
    }
}

SINGLE_BATTLE_TEST("Hypnotic makes an opponent drowsy 10% of the time at the end of the turn")
{
    PASSES_RANDOMLY(10, 100, RNG_HYPNOTIC);
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_HYPNOTIC); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN {}
    } SCENE {
        ABILITY_POPUP(player, ABILITY_HYPNOTIC);
        MESSAGE("The opposing Wobbuffet became drowsy!");
    }
}

SINGLE_BATTLE_TEST("Headache attacks a random opponent at the end of every third turn")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_HEADACHE); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN {}
        TURN {}
        TURN {}
    } SCENE {
        ABILITY_POPUP(player, ABILITY_HEADACHE);
        MESSAGE("Wobbuffet's headache lashed out at the opposing Wobbuffet!");
        HP_BAR(opponent);
    }
}

SINGLE_BATTLE_TEST("Headache doesn't attack before the third turn")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_HEADACHE); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN {}
        TURN {}
    } SCENE {
        NOT ABILITY_POPUP(player, ABILITY_HEADACHE);
    } THEN {
        EXPECT_EQ(opponent->hp, opponent->maxHP);
    }
}

SINGLE_BATTLE_TEST("Calming Scent lowers the Attack of every other Pokémon in harsh sunlight")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_DROUGHT); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_CALMING_SCENT); }
    } WHEN {
        TURN {}
    } SCENE {
        ABILITY_POPUP(player, ABILITY_DROUGHT);
        ABILITY_POPUP(opponent, ABILITY_CALMING_SCENT);
    } THEN {
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE - 1);
        EXPECT_EQ(opponent->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Calming Scent does nothing without harsh sunlight")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_CALMING_SCENT); }
    } WHEN {
        TURN {}
    } SCENE {
        NOT ABILITY_POPUP(opponent, ABILITY_CALMING_SCENT);
    } THEN {
        EXPECT_EQ(player->statStages[STAT_ATK], DEFAULT_STAT_STAGE);
    }
}

SINGLE_BATTLE_TEST("Black Hole makes single-target status moves fail and heals 1/8 of max HP")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_BLACK_HOLE); HP(1); MaxHP(80); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(opponent, MOVE_HYPNOSIS, hit: TRUE); }
    } SCENE {
        ABILITY_POPUP(player, ABILITY_BLACK_HOLE);
        HP_BAR(player, damage: -10);
    } THEN {
        EXPECT(!(player->status1 & STATUS1_DROWSY));
    }
}

DOUBLE_BATTLE_TEST("Black Hole draws in single-target status moves aimed at its ally")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { Ability(ABILITY_BLACK_HOLE); HP(1); MaxHP(80); }
        PLAYER(SPECIES_WYNAUT) { Ability(ABILITY_TELEPATHY); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
        OPPONENT(SPECIES_WYNAUT) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(opponentLeft, MOVE_HYPNOSIS, target: playerRight); }
    } SCENE {
        ABILITY_POPUP(playerLeft, ABILITY_BLACK_HOLE);
    } THEN {
        EXPECT(!(playerRight->status1 & STATUS1_DROWSY));
    }
}


SINGLE_BATTLE_TEST("Twin Beat and Triple Threat don't split moves that hit both foes, two-turn moves or OHKO moves")
{
    enum Ability ability = ABILITY_NONE;
    enum Move move = MOVE_NONE;
    PARAMETRIZE { ability = ABILITY_TWIN_BEAT;     move = MOVE_ROCK_SLIDE; }
    PARAMETRIZE { ability = ABILITY_TRIPLE_THREAT; move = MOVE_ROCK_SLIDE; }
    PARAMETRIZE { ability = ABILITY_TWIN_BEAT;     move = MOVE_RAZOR_WIND; }
    PARAMETRIZE { ability = ABILITY_TRIPLE_THREAT; move = MOVE_RAZOR_WIND; }
    PARAMETRIZE { ability = ABILITY_TWIN_BEAT;     move = MOVE_GUILLOTINE; }
    PARAMETRIZE { ability = ABILITY_TRIPLE_THREAT; move = MOVE_GUILLOTINE; }
    GIVEN {
        ASSUME(GetMoveTarget(MOVE_ROCK_SLIDE) == TARGET_BOTH);
        ASSUME(GetMoveEffect(MOVE_RAZOR_WIND) == EFFECT_TWO_TURNS_ATTACK);
        ASSUME(GetMoveEffect(MOVE_GUILLOTINE) == EFFECT_OHKO);
        PLAYER(SPECIES_WOBBUFFET) { Ability(ability); Level(50); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); Level(50); HP(999); MaxHP(999); }
    } WHEN {
        TURN { MOVE(player, move, WITH_RNG(RNG_ACCURACY, TRUE)); }
        if (move == MOVE_RAZOR_WIND)
            TURN { SKIP_TURN(player); }
    } SCENE {
        HP_BAR(opponent);
        NONE_OF {
            HP_BAR(opponent);
            MESSAGE("The Pokémon was hit 2 times!");
            MESSAGE("The Pokémon was hit 3 times!");
        }
    }
}
