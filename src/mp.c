#include "global.h"
#include "battle.h"
#include "battle_controllers.h"
#include "event_data.h"
#include "mp.h"
#include "constants/vars.h"
#include "party_menu.h"
#include "pokemon.h"
#include "string_util.h"
#include "constants/items.h"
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

// Each PP Down applied to the move cuts its cost by PP_UP_COST_REDUCTION_PERCENT.
u32 GetMoveMPCost(enum Move move, u32 ppDowns)
{
    u32 cost = GetMoveBaseMPCost(move);

    if (cost == 0)
        return 0;
    if (ppDowns > MAX_PP_DOWNS)
        ppDowns = MAX_PP_DOWNS;
    cost -= (cost * PP_UP_COST_REDUCTION_PERCENT * ppDowns) / 100;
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
u32 GetMonMoveMPCost(enum Species species, enum Move move, u32 ppDowns)
{
    u32 cost = GetMoveMPCost(move, ppDowns);

    if (IsSpeciesStabMove(species, move))
        cost = ApplyStabMPDiscount(cost);
    return cost;
}

u32 GetBattlerMovePPDowns(enum BattlerId battler, u32 moveIndex)
{
    // The 3rd bit is only stored on the party Pokémon, and a transformed battler's moves aren't its own.
    u32 high = gBattleMons[battler].volatiles.transformed ? 0 : GetMonData(GetBattlerMon(battler), MON_DATA_PP_DOWNS_HIGH);
    return GetPPDowns(gBattleMons[battler].ppBonuses, high, moveIndex);
}

// Cost in battle, using the battler's current types.
u32 GetBattlerMoveMPCost(enum BattlerId battler, u32 moveIndex)
{
    enum Move move = gBattleMons[battler].moves[moveIndex];
    u32 cost = GetMoveMPCost(move, GetBattlerMovePPDowns(battler, moveIndex));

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

// PP Downs. The old PP Up count (2 bits per move in MON_DATA_PP_BONUSES) only goes to 3, so the
// 3rd bit of each move's count is kept in MON_DATA_PP_DOWNS_HIGH (bit N = move slot N).
u32 GetPPDowns(u32 ppBonuses, u32 ppDownsHigh, u32 moveIndex)
{
    return ((ppBonuses >> (moveIndex * 2)) & 3) | (((ppDownsHigh >> moveIndex) & 1) << 2);
}

u32 GetBoxMonMovePPDowns(struct BoxPokemon *boxMon, u32 moveIndex)
{
    return GetPPDowns(GetBoxMonData(boxMon, MON_DATA_PP_BONUSES), GetBoxMonData(boxMon, MON_DATA_PP_DOWNS_HIGH), moveIndex);
}

void SetBoxMonMovePPDowns(struct BoxPokemon *boxMon, u32 moveIndex, u32 ppDowns)
{
    u8 ppBonuses = GetBoxMonData(boxMon, MON_DATA_PP_BONUSES);
    u8 high = GetBoxMonData(boxMon, MON_DATA_PP_DOWNS_HIGH);

    if (ppDowns > MAX_PP_DOWNS)
        ppDowns = MAX_PP_DOWNS;
    ppBonuses = (ppBonuses & gPPUpClearMask[moveIndex]) | ((ppDowns & 3) << (moveIndex * 2));
    high = (high & ~(1u << moveIndex)) | (((ppDowns >> 2) & 1) << moveIndex);
    SetBoxMonData(boxMon, MON_DATA_PP_BONUSES, &ppBonuses);
    SetBoxMonData(boxMon, MON_DATA_PP_DOWNS_HIGH, &high);
}

void SwapBoxMonPPDownsHigh(struct BoxPokemon *boxMon, u32 moveIndex1, u32 moveIndex2)
{
    u8 high = GetBoxMonData(boxMon, MON_DATA_PP_DOWNS_HIGH);
    u32 bit1 = (high >> moveIndex1) & 1;
    u32 bit2 = (high >> moveIndex2) & 1;

    high &= ~((1u << moveIndex1) | (1u << moveIndex2));
    high |= (bit1 << moveIndex2) | (bit2 << moveIndex1);
    SetBoxMonData(boxMon, MON_DATA_PP_DOWNS_HIGH, &high);
}

void ClearBoxMonPPDownsHigh(struct BoxPokemon *boxMon, u32 moveIndex)
{
    u8 high = GetBoxMonData(boxMon, MON_DATA_PP_DOWNS_HIGH);
    high &= ~(1u << moveIndex);
    SetBoxMonData(boxMon, MON_DATA_PP_DOWNS_HIGH, &high);
}

// For when the first move is deleted and the others move up a slot.
void ShiftBoxMonPPDownsHighDown(struct BoxPokemon *boxMon)
{
    u8 high = GetBoxMonData(boxMon, MON_DATA_PP_DOWNS_HIGH) >> 1;
    SetBoxMonData(boxMon, MON_DATA_PP_DOWNS_HIGH, &high);
}

// MP items. Ether and Max Ether restore MP; Elixir and Max Elixir became MP Up and MP Max
// (raise max MP); PP Up and PP Max became PP Down and PP Min (lower one move's MP cost).
static const u8 sText_MPWasRestored[] = _("{STR_VAR_1}'s MP was restored.{PAUSE_UNTIL_PRESS}");
static const u8 sText_MaxMPRose[] = _("{STR_VAR_1}'s max MP rose.{PAUSE_UNTIL_PRESS}");
static const u8 sText_MPCostWentDown[] = _("{STR_VAR_1}'s MP cost went down.{PAUSE_UNTIL_PRESS}");

bool32 IsMPItem(enum Item item)
{
    switch (item)
    {
    case ITEM_ETHER:
    case ITEM_MAX_ETHER:
    case ITEM_ELIXIR:
    case ITEM_MAX_ELIXIR:
    case ITEM_PP_UP:
    case ITEM_PP_MAX:
        return TRUE;
    default:
        return FALSE;
    }
}

bool32 CanMPItemHaveEffect(struct Pokemon *mon, enum Item item, u32 moveIndex)
{
    switch (item)
    {
    case ITEM_ETHER:
    case ITEM_MAX_ETHER:
        return GetMonData(mon, MON_DATA_MP) < GetMonMaxMP(mon);
    case ITEM_ELIXIR:
    case ITEM_MAX_ELIXIR:
        return GetMonData(mon, MON_DATA_MP_UPS) < MAX_MP_UPS;
    case ITEM_PP_UP:
    case ITEM_PP_MAX:
    {
        enum Move move = GetMonData(mon, MON_DATA_MOVE1 + moveIndex);
        // A move that already costs 1 MP can't get any cheaper.
        return moveIndex < MAX_MON_MOVES && GetMoveBaseMPCost(move) > 1
            && GetBoxMonMovePPDowns(&mon->box, moveIndex) < MAX_PP_DOWNS;
    }
    default:
        return FALSE;
    }
}

// Returns TRUE if the item did something.
bool32 UseMPItem(struct Pokemon *mon, enum Item item, u32 moveIndex)
{
    u32 mp, maxMP, mpUps, oldMaxMP;

    if (!CanMPItemHaveEffect(mon, item, moveIndex))
        return FALSE;

    switch (item)
    {
    case ITEM_ETHER:
    case ITEM_MAX_ETHER:
        maxMP = GetMonMaxMP(mon);
        mp = GetMonData(mon, MON_DATA_MP);
        if (item == ITEM_MAX_ETHER)
            mp = maxMP;
        else
            mp += max(1, maxMP * ETHER_MP_RESTORE_PERCENT / 100);
        if (mp > maxMP)
            mp = maxMP;
        SetMonData(mon, MON_DATA_MP, &mp);
        break;
    case ITEM_ELIXIR:
    case ITEM_MAX_ELIXIR:
        // Current MP goes up by as much as max MP does.
        oldMaxMP = GetMonMaxMP(mon);
        mpUps = (item == ITEM_MAX_ELIXIR) ? MAX_MP_UPS : GetMonData(mon, MON_DATA_MP_UPS) + 1;
        SetMonData(mon, MON_DATA_MP_UPS, &mpUps);
        maxMP = GetMonMaxMP(mon);
        mp = GetMonData(mon, MON_DATA_MP) + (maxMP - oldMaxMP);
        if (mp > maxMP)
            mp = maxMP;
        SetMonData(mon, MON_DATA_MP, &mp);
        break;
    case ITEM_PP_UP:
    case ITEM_PP_MAX:
        SetBoxMonMovePPDowns(&mon->box, moveIndex,
                             (item == ITEM_PP_MAX) ? MAX_PP_DOWNS : GetBoxMonMovePPDowns(&mon->box, moveIndex) + 1);
        break;
    default:
        return FALSE;
    }
    return TRUE;
}

// Puts the message shown after using an MP item in gStringVar4.
void GetMPItemMessage(struct Pokemon *mon, enum Item item, u32 moveIndex)
{
    switch (item)
    {
    case ITEM_PP_UP:
    case ITEM_PP_MAX:
        StringCopy(gStringVar1, GetMoveName(GetMonData(mon, MON_DATA_MOVE1 + moveIndex)));
        StringExpandPlaceholders(gStringVar4, sText_MPCostWentDown);
        break;
    case ITEM_ELIXIR:
    case ITEM_MAX_ELIXIR:
        GetMonNickname(mon, gStringVar1);
        StringExpandPlaceholders(gStringVar4, sText_MaxMPRose);
        break;
    default:
        GetMonNickname(mon, gStringVar1);
        StringExpandPlaceholders(gStringVar4, sText_MPWasRestored);
        break;
    }
}
