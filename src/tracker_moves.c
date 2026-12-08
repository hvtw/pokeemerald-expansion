#include "global.h"
#include "battle.h"
#include "battle_util.h"
#include "tracker_moves.h"
#include "constants/battle.h"
#include "constants/hold_effects.h"
#include "constants/moves.h"

// Hack: move mechanics from the Pokémon Tracker's Gen III move effects.

void GetMultiHitRange(enum Move move, u32 *minHits, u32 *maxHits)
{
    if (move == MOVE_RAPID_PUNCH)
    {
        *minHits = TRACKER_RAPID_PUNCH_MIN;
        *maxHits = TRACKER_RAPID_PUNCH_MAX;
    }
    else
    {
        *minHits = TRACKER_MULTI_HIT_MIN;
        *maxHits = TRACKER_MULTI_HIT_MAX;
    }
}

// Friendship tiers: power goes from 10 to 110 in steps of 10.
static u32 FriendshipTierPower(u32 friendship)
{
    return 10 + 10 * (friendship * 11 / (MAX_FRIENDSHIP + 1));
}

u32 TrackerMoveBasePower(struct DamageContext *ctx, u32 basePower)
{
    enum BattlerId battlerAtk = ctx->battlerAtk;
    u32 timesHit = GetBattlerPartyState(battlerAtk)->timesGotHit;

    switch (ctx->move)
    {
    case MOVE_RAGE: // +20 power each time the user was hit, up to 140.
        basePower += 20 * timesHit;
        return min(basePower, 140);
    case MOVE_BURNING_RAGE: // +30 power each time the user was hit, up to 210.
        basePower += 30 * timesHit;
        return min(basePower, 210);
    case MOVE_PAY_DAY:
        if (ctx->holdEffects[battlerAtk] == HOLD_EFFECT_DOUBLE_PRIZE)
            basePower *= 2;
        return basePower;
    default:
        break;
    }

    switch (GetMoveEffect(ctx->move))
    {
    case EFFECT_RETURN:
        return FriendshipTierPower(gBattleMons[battlerAtk].friendship);
    case EFFECT_FRUSTRATION:
        return FriendshipTierPower(MAX_FRIENDSHIP - gBattleMons[battlerAtk].friendship);
    default:
        return basePower;
    }
}

static bool32 IsSureHitTrapMove(enum Move move)
{
    return move == MOVE_HEADLOCK || move == MOVE_CLAMP;
}

// Headlock, Clamp and Anchor Shot: while the trap lasts, neither Pokémon's moves miss the other.
static bool32 IsTrappedBy(enum BattlerId trapped, enum BattlerId trapper)
{
    if (gBattleMons[trapped].volatiles.wrapped
     && gBattleMons[trapped].volatiles.wrappedBy == trapper
     && IsSureHitTrapMove(gBattleMons[trapped].volatiles.wrappedMove))
        return TRUE;
    if (gBattleMons[trapped].volatiles.anchorShotTrapped
     && gBattleMons[trapped].volatiles.escapePrevention
     && gBattleMons[trapped].volatiles.battlerPreventingEscape == trapper)
        return TRUE;
    return FALSE;
}

bool32 TrackerMoveAlwaysHits(enum BattlerId battlerAtk, enum BattlerId battlerDef, enum Move move, u32 weather)
{
    if (battlerAtk == battlerDef)
        return FALSE;
    if (IsTrappedBy(battlerDef, battlerAtk) || IsTrappedBy(battlerAtk, battlerDef))
        return TRUE;
    // Dream Eater and Nightmare never miss a sleeping target.
    if ((move == MOVE_DREAM_EATER || move == MOVE_NIGHTMARE) && (gBattleMons[battlerDef].status1 & STATUS1_SLEEP))
        return TRUE;
    // Wildfire never misses in harsh sunlight.
    if (move == MOVE_WILDFIRE && (weather & B_WEATHER_SUN))
        return TRUE;
    return FALSE;
}

// Wrap and Clamp drain 1/6 of max HP per turn; other binding moves 1/8. A Binding Band makes it 1/4 or 1/6.
u32 GetBindingDamageDivisor(enum Move wrappedMove, bool32 bindingBand)
{
    u32 divisor = (wrappedMove == MOVE_WRAP || wrappedMove == MOVE_CLAMP) ? 6 : 8;
    if (bindingBand)
        divisor = divisor * 3 / 4;
    return divisor;
}

// Roar and Whirlwind fail if the user is a lower level than the target.
bool32 TrackerRoarFails(enum BattlerId battlerAtk, enum BattlerId battlerDef)
{
    return gBattleMons[battlerAtk].level < gBattleMons[battlerDef].level;
}

// Evasion boosts (Double Team, Minimize...) are lost when the Pokémon is hit.
void TrackerOnHitByAttack(enum BattlerId battlerDef)
{
    if (gBattleMons[battlerDef].statStages[STAT_EVASION] > DEFAULT_STAT_STAGE)
        gBattleMons[battlerDef].statStages[STAT_EVASION] = DEFAULT_STAT_STAGE;
}
