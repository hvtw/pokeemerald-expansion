#include "global.h"
#include "battle.h"
#include "battle_controllers.h"
#include "event_data.h"
#include "mp.h"
#include "constants/vars.h"
#include "pokemon.h"
#include "constants/moves.h"

// MP system.
//
// Instead of each move having its own PP, every Pokémon has one MP pool.
// Max MP is level * MP_PER_LEVEL, raised by MP_UP_PERCENT per MP Up used.
// Moves cost MP: moves that used to have lots of PP are cheap and moves that
// had little PP are expensive, so the cost is worked out from the move's
// original PP value. Very powerful moves have hand-set costs below.

u32 GetMaxMP(u32 level, u32 mpUps)
{
    u32 baseMaxMP = level * MP_PER_LEVEL;

    if (mpUps > MAX_MP_UPS)
        mpUps = MAX_MP_UPS;
    return baseMaxMP + (baseMaxMP * MP_UP_PERCENT * mpUps) / 100;
}

u32 GetMonMaxMP(struct Pokemon *mon)
{
    return GetMaxMP(GetMonData(mon, MON_DATA_LEVEL), GetMonData(mon, MON_DATA_MP_UPS));
}

u32 GetBoxMonMaxMP(struct BoxPokemon *boxMon)
{
    return GetMaxMP(GetLevelFromBoxMonExp(boxMon), GetBoxMonData(boxMon, MON_DATA_MP_UPS));
}

void BoxMonRestoreMP(struct BoxPokemon *boxMon)
{
    u32 maxMP = GetBoxMonMaxMP(boxMon);
    SetBoxMonData(boxMon, MON_DATA_MP, &maxMP);
}

// Moves whose cost is set by hand instead of worked out from their PP.
static u32 GetMPCostOverride(enum Move move)
{
    switch (move)
    {
    case MOVE_HYPER_BEAM:
    case MOVE_BLAST_BURN:
    case MOVE_HYDRO_CANNON:
    case MOVE_FRENZY_PLANT:
    case MOVE_EXPLOSION:
    case MOVE_SELF_DESTRUCT:
    case MOVE_ERUPTION:
    case MOVE_WATER_SPOUT:
    case MOVE_FOCUS_PUNCH:
        return 100;
    case MOVE_SKY_ATTACK:
    case MOVE_PSYCHO_BOOST:
    case MOVE_OVERHEAT:
        return 60;
    default:
        return 0;
    }
}

u32 GetMoveBaseMPCost(enum Move move)
{
    u32 cost, pp;

    if (move == MOVE_NONE || move == MOVE_STRUGGLE)
        return 0;

    cost = GetMPCostOverride(move);
    if (cost != 0)
        return cost;

    pp = GetMovePP(move);
    if (pp >= MP_COST_FROM_PP_BASE)
        return 1;
    return MP_COST_FROM_PP_BASE - pp;
}

// Each PP Up applied to the move's slot cuts its cost by PP_UP_COST_REDUCTION_PERCENT.
u32 GetMoveMPCost(enum Move move, u8 ppBonuses, u32 moveIndex)
{
    u32 cost = GetMoveBaseMPCost(move);
    u32 ppUps = (ppBonuses & gPPUpGetMask[moveIndex]) >> (2 * moveIndex);

    if (cost == 0)
        return 0;
    cost -= (cost * PP_UP_COST_REDUCTION_PERCENT * ppUps) / 100;
    if (cost == 0)
        cost = 1;
    return cost;
}

// Moves that share a type with the user (STAB) cost STAB_MP_COST_PERCENT of their MP,
// rounded down, so a 1 MP STAB move is free.
u32 ApplyStabMPDiscount(u32 cost)
{
    return cost * STAB_MP_COST_PERCENT / 100;
}

bool32 IsSpeciesStabMove(enum Species species, enum Move move)
{
    enum Type type = GetMoveType(move);
    return GetSpeciesType(species, 0) == type || GetSpeciesType(species, 1) == type;
}

// Cost outside battle (summary screen), using the species' types.
u32 GetMonMoveMPCost(enum Species species, enum Move move, u8 ppBonuses, u32 moveIndex)
{
    u32 cost = GetMoveMPCost(move, ppBonuses, moveIndex);

    if (IsSpeciesStabMove(species, move))
        cost = ApplyStabMPDiscount(cost);
    return cost;
}

// Cost in battle, using the battler's current types.
u32 GetBattlerMoveMPCost(enum BattlerId battler, u32 moveIndex)
{
    enum Move move = gBattleMons[battler].moves[moveIndex];
    u32 cost = GetMoveMPCost(move, gBattleMons[battler].ppBonuses, moveIndex);

    if (move != MOVE_NONE && IS_BATTLER_OF_TYPE(battler, GetMoveType(move)))
        cost = ApplyStabMPDiscount(cost);
    return cost;
}

bool32 CanBattlerAffordMove(enum BattlerId battler, u32 moveIndex)
{
    return gBattleMons[battler].mp >= GetBattlerMoveMPCost(battler, moveIndex);
}

void SpendBattlerMP(enum BattlerId battler, u32 moveIndex)
{
    u32 cost = GetBattlerMoveMPCost(battler, moveIndex);

    if (gBattleMons[battler].mp > cost)
        gBattleMons[battler].mp -= cost;
    else
        gBattleMons[battler].mp = 0;

    BtlController_EmitSetMonData(battler, B_COMM_TO_CONTROLLER, REQUEST_MP_BATTLE, 0, sizeof(gBattleMons[battler].mp), &gBattleMons[battler].mp);
    MarkBattlerForControllerExec(battler);
}

// Every MP_STEP_REGEN_STEPS steps the player takes restore MP_STEP_REGEN MP to every Pokémon
// in the party, and MP_STEP_REGEN_LEAD to the lead (the first party Pokémon that isn't an
// egg or fainted).
void RestorePartyMPOnStep(void)
{
    bool32 leadFound = FALSE;
    u16 *steps = GetVarPointer(VAR_MP_STEP_COUNTER);

    if (++(*steps) < MP_STEP_REGEN_STEPS)
        return;
    *steps = 0;

    for (u32 i = 0; i < PARTY_SIZE; i++)
    {
        struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][i];
        u32 mp, maxMP, regen;

        if (GetMonData(mon, MON_DATA_SPECIES) == SPECIES_NONE || GetMonData(mon, MON_DATA_IS_EGG))
            continue;

        regen = MP_STEP_REGEN;
        if (!leadFound && GetMonData(mon, MON_DATA_HP) != 0)
        {
            leadFound = TRUE;
            regen = MP_STEP_REGEN_LEAD;
        }

        mp = GetMonData(mon, MON_DATA_MP);
        maxMP = GetMonMaxMP(mon);
        if (mp >= maxMP)
            continue;
        mp += regen;
        if (mp > maxMP)
            mp = maxMP;
        SetMonData(mon, MON_DATA_MP, &mp);
    }
}
