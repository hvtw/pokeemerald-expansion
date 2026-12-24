#include "global.h"
#include "test/battle.h"
#include "item_use.h"

TO_DO_BATTLE_TEST("Poke Balls can't be thrown when there's 2 opposing wild battlers")
TO_DO_BATTLE_TEST("Poke Balls can't be thrown when there's no space in the Pokemon Storage System")
TO_DO_BATTLE_TEST("Poke Balls can't be thrown when an opposing wild battler is in a semi-invulnerable state")
TO_DO_BATTLE_TEST("Poke Balls can't be thrown when WE_FLAG_NO_CATCHING is set")

WILD_BATTLE_TEST("Poke Balls can't be thrown at Groudon, Kyogre and Rayquaza")
{
    enum Species species;
    bool32 catchable;
    PARAMETRIZE { species = SPECIES_WOBBUFFET; catchable = TRUE; }
    PARAMETRIZE { species = SPECIES_LUGIA; catchable = TRUE; }
    PARAMETRIZE { species = SPECIES_GROUDON; catchable = FALSE; }
    PARAMETRIZE { species = SPECIES_KYOGRE; catchable = FALSE; }
    PARAMETRIZE { species = SPECIES_RAYQUAZA; catchable = FALSE; }
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET);
        OPPONENT(species);
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE); }
    } THEN {
        EXPECT_EQ(CanThrowBall(), catchable);
        EXPECT_EQ(CannotUseItemsInBattle(ITEM_MASTER_BALL, NULL), !catchable);
    }
}
