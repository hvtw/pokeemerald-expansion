#include "global.h"
#include "test/battle.h"

// Hack: Tail Bundle. A Pokémon with it can hold up to three items at once, and
// every one of them works; holding the same item twice doesn't stack.

ASSUMPTIONS
{
    ASSUME(GetSpeciesAbility(SPECIES_DELIBIRD, 0) == ABILITY_TAIL_BUNDLE);
}

SINGLE_BATTLE_TEST("Tail Bundle: an item in slot II works (Leftovers)")
{
    GIVEN {
        ASSUME(GetItemHoldEffect(ITEM_LEFTOVERS) == HOLD_EFFECT_LEFTOVERS);
        PLAYER(SPECIES_DELIBIRD) { Item(ITEM_CHARCOAL); Item2(ITEM_LEFTOVERS); HP(50); MaxHP(160); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); MOVE(opponent, MOVE_CELEBRATE); }
    } SCENE {
        HP_BAR(player, damage: -10);
    }
}

SINGLE_BATTLE_TEST("Tail Bundle: a Berry in slot III is eaten and the other items stay")
{
    GIVEN {
        ASSUME(GetItemHoldEffect(ITEM_SITRUS_BERRY) == HOLD_EFFECT_RESTORE_PCT_HP);
        ASSUME(GetMoveEffect(MOVE_SUPER_FANG) == EFFECT_FIXED_PERCENT_DAMAGE);
        PLAYER(SPECIES_DELIBIRD) { Item(ITEM_QUICK_CLAW); Item2(ITEM_CHARCOAL); Item3(ITEM_SITRUS_BERRY); HP(100); MaxHP(100); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); MOVE(opponent, MOVE_SUPER_FANG); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_SUPER_FANG, opponent);
        HP_BAR(player, damage: 50);
        HP_BAR(player, damage: -25);
    } THEN {
        EXPECT_EQ(player->items[0], ITEM_QUICK_CLAW);
        EXPECT_EQ(player->items[1], ITEM_CHARCOAL);
        EXPECT_EQ(player->items[2], ITEM_NONE);
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HELD_ITEM), ITEM_QUICK_CLAW);
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HELD_ITEM_2), ITEM_CHARCOAL);
        EXPECT_EQ(GetMonData(&gPlayerParty[0], MON_DATA_HELD_ITEM_3), ITEM_NONE);
    }
}

SINGLE_BATTLE_TEST("Tail Bundle: different type-boosting items each boost their type", s16 damage)
{
    enum Item item2;
    PARAMETRIZE { item2 = ITEM_NONE; }
    PARAMETRIZE { item2 = ITEM_MYSTIC_WATER; }
    GIVEN {
        ASSUME(GetMoveType(MOVE_WATER_GUN) == TYPE_WATER);
        PLAYER(SPECIES_DELIBIRD) { Item(ITEM_CHARCOAL); Item2(item2); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(player, MOVE_WATER_GUN); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_MUL_EQ(results[0].damage, UQ_4_12(1.2), results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Tail Bundle: holding the same item twice doesn't stack", s16 damage)
{
    enum Item item2;
    PARAMETRIZE { item2 = ITEM_NONE; }
    PARAMETRIZE { item2 = ITEM_CHARCOAL; }
    GIVEN {
        ASSUME(GetMoveType(MOVE_EMBER) == TYPE_FIRE);
        PLAYER(SPECIES_DELIBIRD) { Item(ITEM_CHARCOAL); Item2(item2); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(player, MOVE_EMBER); }
    } SCENE {
        HP_BAR(opponent, captureDamage: &results[i].damage);
    } FINALLY {
        EXPECT_EQ(results[0].damage, results[1].damage);
    }
}

SINGLE_BATTLE_TEST("Tail Bundle: a Choice item in slot II locks the move")
{
    GIVEN {
        ASSUME(GetItemHoldEffect(ITEM_CHOICE_BAND) == HOLD_EFFECT_CHOICE_BAND);
        PLAYER(SPECIES_DELIBIRD) { Item(ITEM_LEFTOVERS); Item2(ITEM_CHOICE_BAND); Moves(MOVE_TACKLE, MOVE_EMBER); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); }
        TURN { MOVE(player, MOVE_EMBER, allowed: FALSE); MOVE(player, MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
    }
}

SINGLE_BATTLE_TEST("Tail Bundle: a Quick Claw in slot III lets the holder move first")
{
    PASSES_RANDOMLY(2, 10, RNG_QUICK_CLAW);
    GIVEN {
        ASSUME(GetItemHoldEffect(ITEM_QUICK_CLAW) == HOLD_EFFECT_QUICK_CLAW);
        PLAYER(SPECIES_DELIBIRD) { Item(ITEM_LEFTOVERS); Item2(ITEM_CHARCOAL); Item3(ITEM_QUICK_CLAW); Speed(1); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); Speed(100); }
    } WHEN {
        TURN { MOVE(player, MOVE_TACKLE); MOVE(opponent, MOVE_TACKLE); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, player);
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TACKLE, opponent);
    }
}

SINGLE_BATTLE_TEST("Tail Bundle: Thief takes a random one of the items and the rest stay in order")
{
    u32 rng;
    enum Item stolen, left1, left2;
    PARAMETRIZE { rng = 1; stolen = ITEM_MAGNET;     left1 = ITEM_CHARCOAL;  left2 = ITEM_MYSTIC_WATER; }
    PARAMETRIZE { rng = 2; stolen = ITEM_MYSTIC_WATER;  left1 = ITEM_CHARCOAL;  left2 = ITEM_MAGNET; }
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_THIEF) == EFFECT_STEAL_ITEM);
        ASSUME(B_TRAINERS_KNOCK_OFF_ITEMS == TRUE);
        PLAYER(SPECIES_DELIBIRD) { Item(ITEM_CHARCOAL); Item2(ITEM_MAGNET); Item3(ITEM_MYSTIC_WATER); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); MOVE(opponent, MOVE_THIEF, WITH_RNG(RNG_TAIL_BUNDLE_ITEM, rng)); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_THIEF, opponent);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_ITEM_STEAL, player);
    } THEN {
        EXPECT_EQ(opponent->item, stolen);
        EXPECT_EQ(player->items[0], left1);
        EXPECT_EQ(player->items[1], left2);
        EXPECT_EQ(player->items[2], ITEM_NONE);
    }
}

SINGLE_BATTLE_TEST("Tail Bundle: the holder can steal into a free slot")
{
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_THIEF) == EFFECT_STEAL_ITEM);
        PLAYER(SPECIES_DELIBIRD) { Item(ITEM_CHARCOAL); Item2(ITEM_LEFTOVERS); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); Item(ITEM_HYPER_POTION); }
    } WHEN {
        TURN { MOVE(player, MOVE_THIEF); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_THIEF, player);
        ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_ITEM_STEAL, opponent);
    } THEN {
        EXPECT_EQ(player->items[0], ITEM_CHARCOAL);
        EXPECT_EQ(player->items[1], ITEM_LEFTOVERS);
        EXPECT_EQ(player->items[2], ITEM_HYPER_POTION);
        EXPECT_EQ(opponent->item, ITEM_NONE);
    }
}

SINGLE_BATTLE_TEST("Tail Bundle: the holder can't steal with all three slots full")
{
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_THIEF) == EFFECT_STEAL_ITEM);
        PLAYER(SPECIES_DELIBIRD) { Item(ITEM_CHARCOAL); Item2(ITEM_LEFTOVERS); Item3(ITEM_MYSTIC_WATER); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); Item(ITEM_HYPER_POTION); }
    } WHEN {
        TURN { MOVE(player, MOVE_THIEF); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_THIEF, player);
        NOT ANIMATION(ANIM_TYPE_GENERAL, B_ANIM_ITEM_STEAL, opponent);
    } THEN {
        EXPECT_EQ(opponent->item, ITEM_HYPER_POTION);
    }
}

SINGLE_BATTLE_TEST("Tail Bundle: Knock Off removes a random one of the items")
{
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_KNOCK_OFF) == EFFECT_KNOCK_OFF);
        PLAYER(SPECIES_DELIBIRD) { Item(ITEM_CHARCOAL); Item2(ITEM_LEFTOVERS); Item3(ITEM_MYSTIC_WATER); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); }
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); MOVE(opponent, MOVE_KNOCK_OFF, WITH_RNG(RNG_TAIL_BUNDLE_ITEM, 1)); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_KNOCK_OFF, opponent);
        MESSAGE("The opposing Wobbuffet knocked off Delibird's Leftovers!");
    } THEN {
        EXPECT_EQ(player->items[0], ITEM_CHARCOAL);
        EXPECT_EQ(player->items[1], ITEM_MYSTIC_WATER);
        EXPECT_EQ(player->items[2], ITEM_NONE);
    }
}

SINGLE_BATTLE_TEST("Tail Bundle: Trick swaps a random one of the items")
{
    GIVEN {
        ASSUME(GetMoveEffect(MOVE_TRICK) == EFFECT_TRICK);
        PLAYER(SPECIES_DELIBIRD) { Item(ITEM_CHARCOAL); Item2(ITEM_LEFTOVERS); Item3(ITEM_MYSTIC_WATER); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_TELEPATHY); Item(ITEM_HYPER_POTION); }
    } WHEN {
        TURN { MOVE(player, MOVE_TRICK, WITH_RNG(RNG_TAIL_BUNDLE_ITEM, 2)); }
    } SCENE {
        ANIMATION(ANIM_TYPE_MOVE, MOVE_TRICK, player);
    } THEN {
        EXPECT_EQ(opponent->item, ITEM_MYSTIC_WATER);
        EXPECT_EQ(player->items[0], ITEM_HYPER_POTION);
        EXPECT_EQ(player->items[1], ITEM_CHARCOAL);
        EXPECT_EQ(player->items[2], ITEM_LEFTOVERS);
    }
}
