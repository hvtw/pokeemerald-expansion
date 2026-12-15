#include "global.h"
#include "battle.h"
#include "battle_util.h"
#include "move.h"
#include "mutation.h"
#include "constants/battle.h"

// Hack: Mutation. See include/mutation.h.

bool32 IsStatusMoveTargetingUser(enum BattlerId battler, enum Move move)
{
    // Curse targets a foe only when a Ghost type uses it.
    if (GetMoveEffect(move) == EFFECT_CURSE)
        return !IS_BATTLER_OF_TYPE(battler, TYPE_GHOST);

    switch (GetMoveTarget(move))
    {
    case TARGET_USER:
    case TARGET_USER_AND_ALLY:
    case TARGET_USER_OR_ALLY:
        return TRUE;
    default:
        return FALSE;
    }
}
