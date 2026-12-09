#include "global.h"
#include "test/battle.h"

// Hack: battle gimmicks (Mega Evolution, Z-Moves, Dynamax, Terastallization) are disabled (B_BATTLE_GIMMICKS).

SINGLE_BATTLE_TEST("Battle gimmicks: no Pokémon can use a battle gimmick")
{
    enum Gimmick gimmick;
    PARAMETRIZE { gimmick = GIMMICK_TERA; }
    PARAMETRIZE { gimmick = GIMMICK_DYNAMAX; }
    PARAMETRIZE { gimmick = GIMMICK_MEGA; }
    GIVEN {
        ASSUME(!B_BATTLE_GIMMICKS);
        if (gimmick == GIMMICK_MEGA)
            PLAYER(SPECIES_VENUSAUR) { Item(ITEM_VENUSAURITE); }
        else if (gimmick == GIMMICK_TERA)
            PLAYER(SPECIES_VENUSAUR) { TeraType(TYPE_FIRE); }
        else
            PLAYER(SPECIES_VENUSAUR);
        OPPONENT(SPECIES_CLAYDOL) { TeraType(TYPE_GROUND); }
    } WHEN {
        TURN { MOVE(player, MOVE_CELEBRATE, gimmick: gimmick); MOVE(opponent, MOVE_CELEBRATE, gimmick: GIMMICK_TERA); }
    } THEN {
        EXPECT_EQ(GetActiveGimmick(B_BATTLER_0), GIMMICK_NONE);
        EXPECT_EQ(GetActiveGimmick(B_BATTLER_1), GIMMICK_NONE);
        EXPECT_EQ(player->species, SPECIES_VENUSAUR);
    }
}
