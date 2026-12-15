#include "global.h"
#include "battle.h"
#include "battle_util.h"
#include "battle_script_commands.h"
#include "battle_scripts.h"
#include "battle_controllers.h"
#include "battle_stat_change.h"
#include "ability_slots.h"
#include "random.h"
#include "pokemon.h"
#include "tracker_moves.h"
#include "terrain.h"
#include "tracker_weather.h"
#include "constants/battle.h"
#include "constants/hold_effects.h"
#include "constants/abilities.h"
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
// Twin Pulse: the ally used it earlier this turn.
static bool32 AllyUsedTwinPulseThisTurn(enum BattlerId battlerAtk)
{
    enum BattlerId partner;
    u32 order;

    if (!IsDoubleBattle())
        return FALSE;
    partner = GetPartnerBattler(battlerAtk);
    order = GetBattlerTurnOrderNum(partner);
    return order < gCurrentTurnActionNumber
        && gActionsByTurnOrder[order] == B_ACTION_USE_MOVE
        && gLastResultingMoves[partner] == MOVE_TWIN_PULSE;
}

static u32 FriendshipTierPower(u32 friendship)
{
    return 10 + 10 * (friendship * 11 / (MAX_FRIENDSHIP + 1));
}

// Waterfall's power by the target's height (in decimeters).
static u32 WaterfallPower(enum Species species)
{
    u32 height = GetSpeciesHeight(species);
    if (height <= 5)
        return 40;
    if (height <= 10)
        return 60;
    if (height <= 15)
        return 80;
    if (height <= 20)
        return 100;
    if (height <= 30)
        return 120;
    return 140;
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
    case MOVE_HEX: // 50% more power against a target with a major status condition.
        if (gBattleMons[ctx->battlerDef].status1 & STATUS1_ANY)
            basePower = basePower * 3 / 2;
        return basePower;
    case MOVE_TWIN_PULSE: // Double power right after the ally's Twin Pulse.
        if (AllyUsedTwinPulseThisTurn(battlerAtk))
            basePower *= 2;
        return basePower;
    case MOVE_WATERFALL: // The taller the target, the stronger the hit.
        return WaterfallPower(gBattleMons[ctx->battlerDef].species);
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
    // Hack: terrains. Heat Wave, Surf, Fire Spin, Sand Tomb and Whirlpool never miss in their terrain.
    if (DoesTerrainMoveNeverMiss(move))
        return TRUE;
    // Wildfire never misses in harsh sunlight.
    if (move == MOVE_WILDFIRE && (weather & B_WEATHER_SUN))
        return TRUE;
    // Hack: tracker weathers. Thunder and Thunderbolt in a Thunderstorm; Electric moves against Steel-types.
    if (DoesTrackerWeatherMakeMoveHit(battlerDef, move, weather))
        return TRUE;
    return FALSE;
}

// Wrap and Clamp drain 1/6 of max HP per turn; other binding moves 1/8 (1/6 for Fire Spin, Sand Tomb and Whirlpool
// used in their terrain). A Binding Band makes it 1/4 or 1/6.
u32 GetBindingDamageDivisor(enum Move wrappedMove, bool32 bindingBand, bool32 inTerrain)
{
    u32 divisor = (wrappedMove == MOVE_WRAP || wrappedMove == MOVE_CLAMP || inTerrain) ? 6 : 8;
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
    // Withdraw only softens one hit.
    gBattleMons[battlerDef].volatiles.withdrawn = FALSE;
}

static enum BattleSide GetOpposingSide(enum BattlerId battler)
{
    return GetBattlerSide(battler) == B_SIDE_PLAYER ? B_SIDE_OPPONENT : B_SIDE_PLAYER;
}

// Withdraw, Sharpen, Amnesia and Charge. Returns FALSE if the move fails; otherwise the script prints
// gTrackerStatusStringIds (or jumps to *jumpTo if it's set).
bool32 TrackerStatusMove(enum BattlerId battlerAtk, enum BattlerId battlerDef, enum Move move, const u8 **jumpTo)
{
    struct BattlePokemon *mon = &gBattleMons[battlerAtk];

    *jumpTo = NULL;
    switch (move)
    {
    case MOVE_WITHDRAW: // The next hit the user takes is halved.
        if (mon->volatiles.withdrawn)
            return FALSE;
        mon->volatiles.withdrawn = TRUE;
        gBattleCommunication[MULTISTRING_CHOOSER] = B_MSG_TRACKER_WITHDREW;
        return TRUE;
    case MOVE_SHARPEN: // Each use makes contact hurt the attacker more (see TrackerSharpenDamage).
        if (mon->volatiles.sharpenLevel >= TRACKER_SHARPEN_MAX)
            return FALSE;
        mon->volatiles.sharpenLevel++;
        gBattleCommunication[MULTISTRING_CHOOSER] = B_MSG_TRACKER_SHARPENED;
        return TRUE;
    case MOVE_AMNESIA: // Resets the user's stat changes, good and bad.
    {
        bool32 changed = FALSE;
        for (enum Stat stat = STAT_ATK; stat < NUM_BATTLE_STATS; stat++)
        {
            if (mon->statStages[stat] != DEFAULT_STAT_STAGE)
            {
                mon->statStages[stat] = DEFAULT_STAT_STAGE;
                changed = TRUE;
            }
        }
        if (!changed)
            return FALSE;
        gEffectBattler = battlerAtk;
        gBattleCommunication[MULTISTRING_CHOOSER] = B_MSG_TRACKER_STATS_RESET;
        return TRUE;
    }
    case MOVE_THORNS: // Grass Spikes: up to 3 layers, apart from Spikes'.
    {
        enum BattleSide side = GetOpposingSide(battlerAtk);
        if (gSideTimers[side].thornsAmount >= 3)
            return FALSE;
        if (gSideTimers[side].thornsAmount == 0)
            PushHazardTypeToQueue(side, HAZARDS_THORNS);
        gSideTimers[side].thornsAmount++;
        gBattleCommunication[MULTISTRING_CHOOSER] = B_MSG_TRACKER_THORNS;
        return TRUE;
    }
    case MOVE_BANANA_PEEL: // One peel at a time.
    {
        enum BattleSide side = GetOpposingSide(battlerAtk);
        if (IsHazardOnSide(side, HAZARDS_BANANA_PEEL))
            return FALSE;
        PushHazardTypeToQueue(side, HAZARDS_BANANA_PEEL);
        gBattleCommunication[MULTISTRING_CHOOSER] = B_MSG_TRACKER_BANANA_PEEL;
        return TRUE;
    }
    case MOVE_FUTURE_GUARD: // Two turns from now, the Pokémon in this position is protected for the whole turn.
        if (gBattleStruct->futureGuardTurn[battlerAtk] > gBattleTurnCounter)
            return FALSE;
        gBattleStruct->futureGuardTurn[battlerAtk] = gBattleTurnCounter + TRACKER_FUTURE_GUARD_DELAY;
        gBattleCommunication[MULTISTRING_CHOOSER] = B_MSG_TRACKER_FUTURE_GUARD;
        return TRUE;
    case MOVE_CHARGE: // Doubles next turn's Electric moves for the user and its ally.
        mon->volatiles.chargeTimer = 2;
        if (IsDoubleBattle() && IsBattlerAlive(GetPartnerBattler(battlerAtk)))
            gBattleMons[GetPartnerBattler(battlerAtk)].volatiles.chargeTimer = 2;
        gBattleCommunication[MULTISTRING_CHOOSER] = B_MSG_TRACKER_CHARGING;
        return TRUE;
    default:
        return FALSE;
    }
}

// Smelling Salts: +2 Speed for 5 turns. Fails while it's still active on the target.
bool32 TrackerSmellingSalts(enum BattlerId battlerDef)
{
    if (gBattleMons[battlerDef].volatiles.smellingSaltsTurns != 0)
        return FALSE;
    gBattleMons[battlerDef].volatiles.smellingSaltsTurns = TRACKER_SMELLING_SALTS_TURNS;
    return TRUE;
}

bool32 TrackerCureParalysis(enum BattlerId battler)
{
    if (!(gBattleMons[battler].status1 & STATUS1_PARALYSIS))
        return FALSE;
    gBattleMons[battler].status1 &= ~STATUS1_PARALYSIS;
    BtlController_EmitSetMonData(battler, 0, REQUEST_STATUS_BATTLE, 0, 4, &gBattleMons[battler].status1);
    MarkBattlerForControllerExec(battler);
    gBattleScripting.battler = battler;
    return TRUE;
}

// When Smelling Salts runs out, the 2 Speed stages it gave are taken away again.
bool32 TrackerSmellingSaltsEndTurn(enum BattlerId battler)
{
    struct BattlePokemon *mon = &gBattleMons[battler];
    if (mon->volatiles.smellingSaltsTurns == 0 || --mon->volatiles.smellingSaltsTurns != 0)
        return FALSE;
    mon->statStages[STAT_SPEED] = max(MIN_STAT_STAGE, mon->statStages[STAT_SPEED] - 2);
    return TRUE;
}

// Haze also removes confusion, Focus Energy, Mist, Reflect and Light Screen.
void TrackerHazeExtras(void)
{
    for (enum BattlerId battler = 0; battler < gBattlersCount; battler++)
    {
        gBattleMons[battler].volatiles.confusionTimer = 0;
        gBattleMons[battler].volatiles.focusEnergy = FALSE;
    }
    for (enum BattleSide side = 0; side < NUM_BATTLE_SIDES; side++)
    {
        gSideStatuses[side] &= ~(SIDE_STATUS_REFLECT | SIDE_STATUS_LIGHTSCREEN | SIDE_STATUS_MIST);
        gSideTimers[side].reflectTimer = 0;
        gSideTimers[side].lightscreenTimer = 0;
        gSideTimers[side].mistTimer = 0;
    }
}

// Charm and Captivate lower the target's higher attacking stat (Attack on a tie).
enum Stat TrackerRedirectAttackingStatDrop(enum Move move, enum BattlerId battlerDef, enum Stat stat)
{
    if (move != MOVE_CHARM && move != MOVE_CAPTIVATE)
        return stat;
    if (stat != STAT_ATK && stat != STAT_SPATK)
        return stat;
    return gBattleMons[battlerDef].spAttack > gBattleMons[battlerDef].attack ? STAT_SPATK : STAT_ATK;
}

// Growth raises Sp. Atk by 2 instead of 1 in harsh sunlight or while the user's Overgrow is active.
bool32 TrackerGrowthBoosted(enum BattlerId battler, bool32 sunny)
{
    if (sunny || IsTerrainUp(B_TERRAIN_GRASSY)) // Hack: terrains. Grassy Terrain too.
        return TRUE;
    return BattlerHasAbility(battler, ABILITY_OVERGROW) && gBattleMons[battler].hp <= gBattleMons[battler].maxHP / 3;
}

// Withdraw halves the next hit.
uq4_12_t TrackerDefenderDamageModifier(enum BattlerId battlerDef)
{
    if (gBattleMons[battlerDef].volatiles.withdrawn)
        return UQ_4_12(0.5);
    return UQ_4_12(1.0);
}

// Sharpen: a Pokémon that makes contact with the user takes 1/16, 1/8 or 1/4 of its max HP (1-3 uses).
u32 TrackerSharpenDamage(enum BattlerId battlerDef, enum BattlerId battlerAtk)
{
    static const u8 sDivisors[TRACKER_SHARPEN_MAX + 1] = {0, 16, 8, 4};
    u32 level = gBattleMons[battlerDef].volatiles.sharpenLevel;
    if (level == 0)
        return 0;
    return max(1, gBattleMons[battlerAtk].maxHP / sDivisors[min(level, TRACKER_SHARPEN_MAX)]);
}

// Block only stops the target from fleeing or switching for the rest of the turn.
void TrackerOnEscapePrevented(enum BattlerId battler, enum Move move)
{
    if (move == MOVE_BLOCK)
        gBattleMons[battler].volatiles.blockedThisTurn = TRUE;
}

// Bide lasts 2 or 3 turns.
u32 TrackerBideTurns(void)
{
    return RandomUniform(RNG_BIDE_TURNS, 2, 3);
}

// Celebrate: if an opponent was knocked out this turn or last turn, the user's ally (or the user, if it has
// none) raises its highest stat by one stage. Returns the battler to boost, or MAX_BATTLERS_COUNT.
enum BattlerId TrackerCelebrateBoost(enum BattlerId battlerAtk)
{
    enum BattlerId battler = battlerAtk;
    enum Stat stat;

    if (gSideTimers[GetOpposingSide(battlerAtk)].retaliateTimer == 0)
        return MAX_BATTLERS_COUNT;
    if (IsDoubleBattle() && IsBattlerAlive(GetPartnerBattler(battlerAtk)))
        battler = GetPartnerBattler(battlerAtk);
    stat = GetHighestStatId(battler);
    if (CompareStat(battler, stat, MAX_STAT_STAGE, CMP_EQUAL, ABILITY_NONE))
        return MAX_BATTLERS_COUNT;
    SetStatChange(battler, stat, 1);
    return battler;
}

// Beat Up's second hit uses an ally's Attack: the partner on the field, or else the first other healthy
// party member. Returns FALSE (the user's own Attack is used) if there's no one to help.
bool32 TrackerBeatUpAttack(enum BattlerId battlerAtk, u32 *atkStat, u8 *atkStage)
{
    struct Pokemon *party;

    if (gMultiHitCounter != 1)
        return FALSE;

    if (IsDoubleBattle() && IsBattlerAlive(GetPartnerBattler(battlerAtk)))
    {
        enum BattlerId partner = GetPartnerBattler(battlerAtk);
        *atkStat = gBattleMons[partner].attack;
        *atkStage = gBattleMons[partner].statStages[STAT_ATK];
        return TRUE;
    }

    party = GetBattlerParty(battlerAtk);
    for (u32 i = 0; i < PARTY_SIZE; i++)
    {
        if (i == gBattlerPartyIndexes[battlerAtk]
         || GetMonData(&party[i], MON_DATA_SPECIES) == SPECIES_NONE
         || GetMonData(&party[i], MON_DATA_IS_EGG)
         || GetMonData(&party[i], MON_DATA_HP) == 0)
            continue;
        *atkStat = GetMonData(&party[i], MON_DATA_ATK);
        *atkStage = DEFAULT_STAT_STAGE;
        return TRUE;
    }
    return FALSE;
}

// Present: half the time it deals a fixed 50, 100 or 150 HP of damage, otherwise it heals the target
// by 25%, 50% or 75% of its max HP.
static u8 sPresentHealPercent;

void TrackerRollPresent(void)
{
    u32 tier = RandomUniform(RNG_PRESENT, 1, 6);
    if (tier <= 3)
    {
        gBattleStruct->presentBasePower = 50 * tier;
        sPresentHealPercent = 0;
    }
    else
    {
        gBattleStruct->presentBasePower = 0;
        sPresentHealPercent = 25 * (tier - 3);
        gBattleStruct->dynamicMoveCategory = DAMAGE_CATEGORY_STATUS;
    }
}

u32 TrackerPresentHealAmount(enum BattlerId battlerDef)
{
    u32 percent = sPresentHealPercent ? sPresentHealPercent : 25;
    return max(1, gBattleMons[battlerDef].maxHP * percent / 100);
}

// Uproar lasts 2 or 3 turns.
u32 TrackerUproarTurns(void)
{
    return RandomUniform(RNG_UPROAR_TURNS, 2, 3);
}

// Nightmare only works on a sleeping target.
bool32 TrackerMoveFailsOnTarget(enum BattlerId battlerDef, enum Move move)
{
    if (move == MOVE_NIGHTMARE)
        return !(gBattleMons[battlerDef].status1 & STATUS1_SLEEP);
    return FALSE;
}

// Muddy Water halves the power of the target's Electric moves for 5 turns.
uq4_12_t TrackerAttackerPowerModifier(enum BattlerId battlerAtk, enum Type moveType)
{
    if (moveType == TYPE_ELECTRIC && gBattleMons[battlerAtk].volatiles.muddyWaterTurns)
        return UQ_4_12(0.5);
    return UQ_4_12(1.0);
}

bool32 TrackerMuddyWaterEndTurn(enum BattlerId battler)
{
    struct BattlePokemon *mon = &gBattleMons[battler];
    return mon->volatiles.muddyWaterTurns != 0 && --mon->volatiles.muddyWaterTurns == 0;
}

// Sky Attack completes in one turn while the user's side has a Tailwind.
bool32 TrackerTwoTurnMoveSkipsCharge(enum BattlerId battlerAtk, enum Move move)
{
    return move == MOVE_SKY_ATTACK && (gSideStatuses[GetBattlerSide(battlerAtk)] & SIDE_STATUS_TAILWIND);
}

// When Rollout ends, the user loses the Speed it gained from it.
void TrackerRolloutEnded(enum BattlerId battler)
{
    struct BattlePokemon *mon = &gBattleMons[battler];
    if (mon->volatiles.rolloutSpeedGained == 0)
        return;
    mon->statStages[STAT_SPEED] = max(MIN_STAT_STAGE, (s32)mon->statStages[STAT_SPEED] - (s32)mon->volatiles.rolloutSpeedGained);
    mon->volatiles.rolloutSpeedGained = 0;
}

// Banana Peel: the heavier the Pokémon, the harder it falls (Low Kick's weight brackets).
u32 TrackerBananaPeelDamage(enum BattlerId battler, enum Ability ability, enum HoldEffect holdEffect)
{
    u32 weight = GetBattlerWeight(battler, ability, holdEffect); // In 0.1 kg.
    u32 divisor;

    if (weight < 100)
        divisor = 32;
    else if (weight < 250)
        divisor = 16;
    else if (weight < 500)
        divisor = 12;
    else if (weight < 1000)
        divisor = 8;
    else if (weight < 2000)
        divisor = 6;
    else
        divisor = 4;
    return max(1, GetNonDynamaxMaxHP(battler) / divisor);
}

// Whether the battler's chosen move this turn will hit the given Pokémon.
static bool32 ChosenMoveWillHit(enum BattlerId attacker, enum BattlerId battler)
{
    enum Move move = GetBattlerChosenMove(attacker);

    if (move == MOVE_NONE || IsBattleMoveStatus(move))
        return FALSE;
    switch (GetBattlerMoveTargetType(attacker, move))
    {
    case TARGET_BOTH:
        return !IsBattlerAlly(attacker, battler);
    case TARGET_FOES_AND_ALLY:
        return TRUE;
    case TARGET_SELECTED:
    case TARGET_SMART:
    case TARGET_DEPENDS:
    case TARGET_OPPONENT:
    case TARGET_RANDOM:
        if (!IsDoubleBattle())
            return !IsBattlerAlly(attacker, battler);
        return gBattleStruct->moveTarget[attacker] == battler;
    default:
        return FALSE;
    }
}

// Gobble Up: the first Pokémon still to move this turn whose attack will hit the user,
// or MAX_BATTLERS_COUNT if there is none.
enum BattlerId TrackerGobbleUpAttacker(enum BattlerId battler)
{
    for (u32 i = gCurrentTurnActionNumber + 1; i < gBattlersCount; i++)
    {
        enum BattlerId attacker = gBattlerByTurnOrder[i];
        if (attacker != battler
         && IsBattlerAlive(attacker)
         && gActionsByTurnOrder[i] == B_ACTION_USE_MOVE
         && ChosenMoveWillHit(attacker, battler))
            return attacker;
    }
    return MAX_BATTLERS_COUNT;
}

// Future Guard: at the start of its turn, the Pokémon in the guarded position is protected like Protect.
void TrackerFutureGuardTurnStart(enum BattlerId battler)
{
    if (gBattleStruct->futureGuardTurn[battler] != 0
     && gBattleStruct->futureGuardTurn[battler] == gBattleTurnCounter
     && gProtectStructs[battler].protected == PROTECT_NONE)
        gProtectStructs[battler].protected = PROTECT_NORMAL;
}

// Protect and the like are less likely to work during and right after a Future Guard, as if used twice in a row.
void TrackerFutureGuardProtectPenalty(enum BattlerId battler)
{
    u32 guardTurn = gBattleStruct->futureGuardTurn[battler];
    if (guardTurn != 0
     && (gBattleTurnCounter == guardTurn || gBattleTurnCounter == guardTurn + 1)
     && gBattleMons[battler].volatiles.consecutiveMoveUses == 0)
        gBattleMons[battler].volatiles.consecutiveMoveUses = 1;
}

// Turns until the position's Future Guard protects it: 0 during that turn, -1 if there's none.
s32 TrackerFutureGuardTurnsLeft(enum BattlerId battler)
{
    u32 guardTurn = gBattleStruct->futureGuardTurn[battler];
    if (guardTurn == 0 || guardTurn < gBattleTurnCounter)
        return -1;
    return guardTurn - gBattleTurnCounter;
}
