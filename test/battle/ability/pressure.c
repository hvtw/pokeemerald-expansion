#include "global.h"
#include "mp.h"
#include "test/battle.h"

// MP system: Pressure no longer makes moves cost more. Its replacement effect (lowering the
// opponents' Attack and Sp. Atk on switch-in) is tested once it's implemented.

SINGLE_BATTLE_TEST("Pressure doesn't make moves used against it cost extra MP")
{
    GIVEN {
        PLAYER(SPECIES_WOBBUFFET) { MP(100); Moves(MOVE_SCRATCH); }
        OPPONENT(SPECIES_WOBBUFFET) { Ability(ABILITY_PRESSURE); }
    } WHEN {
        TURN { MOVE(player, MOVE_SCRATCH); }
    } THEN {
        EXPECT_EQ(player->mp, 100 - GetMoveBaseMPCost(MOVE_SCRATCH));
    }
}
