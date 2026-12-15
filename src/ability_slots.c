#include "global.h"
#include "ability_slots.h"
#include "battle.h"
#include "battle_util.h"
#include "random.h"
#include "pokemon.h"
#include "constants/abilities.h"
#include "constants/battle_util.h"

// Ability slots.
//
// Instead of having one ability picked from its species' list, a Pokémon has
// every ability its species lists, one per slot (I-III), and all of them are
// active at once. A species may leave slots empty (ABILITY_NONE); for example
// Treecko only has Overgrow, while Sceptile has Overgrow, Run Away and
// Sharpness. Slot data comes from the Pokémon Tracker (tools/tracker_import).

bool32 SpeciesHasAbility(enum Species species, enum Ability ability)
{
    if (ability == ABILITY_NONE)
        return FALSE;

    for (u32 i = 0; i < NUM_ABILITY_SLOTS; i++)
    {
        if (GetSpeciesAbility(species, i) == ability)
            return TRUE;
    }
    return FALSE;
}

bool32 MonHasAbility(struct Pokemon *mon, enum Ability ability)
{
    return SpeciesHasAbility(GetMonData(mon, MON_DATA_SPECIES), ability);
}

bool32 BoxMonHasAbility(struct BoxPokemon *boxMon, enum Ability ability)
{
    return SpeciesHasAbility(GetBoxMonData(boxMon, MON_DATA_SPECIES), ability);
}

// abilities is a list ending in ABILITY_NONE.
bool32 MonHasAnyAbility(struct Pokemon *mon, const enum Ability *abilities)
{
    for (u32 i = 0; abilities[i] != ABILITY_NONE; i++)
    {
        if (MonHasAbility(mon, abilities[i]))
            return TRUE;
    }
    return FALSE;
}

// In battle.
//
// gBattleMons[battler].abilities[] holds a battler's slots. Code that asks
// "does this battler have ability X?" uses BattlerHasAbility, which checks every
// slot (each slot can be suppressed on its own, e.g. by Mold Breaker).
// Abilities that trigger (on switch-in, at the end of the turn, when hit, ...)
// go through AbilityBattleEffectsEachSlot so each slot gets its turn, in order.

void SetBattlerAbilitiesFromSpecies(enum BattlerId battler, enum Species species)
{
    for (u32 i = 0; i < NUM_ABILITY_SLOTS; i++)
        gBattleMons[battler].abilities[i] = GetSpeciesAbility(species, i);
}

// Gives the battler just this one ability (used by tests' Ability(...)).
void SetBattlerOnlyAbility(enum BattlerId battler, enum Ability ability)
{
    gBattleMons[battler].abilities[0] = ability;
    for (u32 i = 1; i < NUM_ABILITY_SLOTS; i++)
        gBattleMons[battler].abilities[i] = ABILITY_NONE;
}

enum Ability GetBattlerAbilityInSlot(enum BattlerId battler, u32 slot)
{
    return GetBattlerAbilityInSlotInternal(battler, slot, FALSE, FALSE);
}

static bool32 BattlerHasAbilityInternal(enum BattlerId battler, enum Ability ability, bool32 ignoreMoldBreaker, bool32 noAbilityShield)
{
    if (ability == ABILITY_NONE || battler >= MAX_BATTLERS_COUNT)
        return FALSE;

    // Hack abilities that share an existing ability's effect: Perfect Alloy works like
    // Magic Guard and Magnet Rise like Levitate.
    if (ability == ABILITY_MAGIC_GUARD && BattlerHasAbilityInternal(battler, ABILITY_PERFECT_ALLOY, ignoreMoldBreaker, noAbilityShield))
        return TRUE;
    if (ability == ABILITY_LEVITATE && BattlerHasAbilityInternal(battler, ABILITY_MAGNET_RISE, ignoreMoldBreaker, noAbilityShield))
        return TRUE;

    for (u32 i = 0; i < NUM_ABILITY_SLOTS; i++)
    {
        if (gBattleMons[battler].abilities[i] == ability
         && GetBattlerAbilityInSlotInternal(battler, i, ignoreMoldBreaker, noAbilityShield) == ability)
            return TRUE;
    }
    return FALSE;
}

bool32 BattlerHasAbility(enum BattlerId battler, enum Ability ability)
{
    return BattlerHasAbilityInternal(battler, ability, FALSE, FALSE);
}

bool32 BattlerHasAbilityIgnoreMoldBreaker(enum BattlerId battler, enum Ability ability)
{
    return BattlerHasAbilityInternal(battler, ability, TRUE, FALSE);
}

bool32 BattlerHasAbilityNoAbilityShield(enum BattlerId battler, enum Ability ability)
{
    return BattlerHasAbilityInternal(battler, ability, FALSE, TRUE);
}

// abilities is a list ending in ABILITY_NONE.
bool32 BattlerHasAnyAbility(enum BattlerId battler, const enum Ability *abilities)
{
    for (u32 i = 0; abilities[i] != ABILITY_NONE; i++)
    {
        if (BattlerHasAbility(battler, abilities[i]))
            return TRUE;
    }
    return FALSE;
}

void SetBattlerAbilityInSlot(enum BattlerId battler, u32 slot, enum Ability ability)
{
    gBattleMons[battler].abilities[slot] = ability;
    MarkBattlerAbilitySlotChanged(battler, slot);
}

void MarkBattlerAbilitySlotChanged(enum BattlerId battler, u32 slot)
{
    gBattleStruct->changedAbilitySlots[battler] |= (1u << slot);
}

u32 GetBattlerAbilitySlot(enum BattlerId battler, enum Ability ability)
{
    for (u32 i = 0; i < NUM_ABILITY_SLOTS; i++)
    {
        if (ability != ABILITY_NONE && gBattleMons[battler].abilities[i] == ability)
            return i;
    }
    return NUM_ABILITY_SLOTS;
}

enum Ability GetBattlerAbilityForPopUp(enum BattlerId battler)
{
    if (GetBattlerAbilitySlot(battler, gLastUsedAbility) != NUM_ABILITY_SLOTS)
        return gLastUsedAbility;
    for (u32 i = 0; i < NUM_ABILITY_SLOTS; i++)
    {
        if (gBattleMons[battler].abilities[i] != ABILITY_NONE)
            return gBattleMons[battler].abilities[i];
    }
    return ABILITY_NONE;
}

bool32 GetMonAbilitiesInBattle(u32 personality, enum Ability *abilities)
{
    if (!gMain.inBattle)
        return FALSE;

    for (enum BattlerId battler = 0; battler < gBattlersCount; battler++)
    {
        if (GetBattlerSide(battler) != B_SIDE_PLAYER
         || gBattleStruct->battlerState[battler].notOnField
         || gBattleMons[battler].hp == 0
         || gBattleMons[battler].personality != personality)
            continue;
        for (u32 i = 0; i < NUM_ABILITY_SLOTS; i++)
            abilities[i] = gBattleMons[battler].abilities[i];
        return TRUE;
    }
    return FALSE;
}

enum Ability GetAbilityForSlot(enum BattlerId battler, enum Ability firstAbility, u32 slot)
{
    enum Ability ability;

    if (slot == 0)
        return firstAbility;
    if (battler >= MAX_BATTLERS_COUNT)
        return ABILITY_NONE;
    ability = GetBattlerAbilityInSlot(battler, slot);
    if (ability == firstAbility)
        return ABILITY_NONE;
    return ability;
}

static bool32 IsAbilityInFilter(enum Ability ability, const enum Ability *filter)
{
    if (filter == NULL)
        return TRUE;
    for (u32 i = 0; filter[i] != ABILITY_NONE; i++)
    {
        if (filter[i] == ability)
            return TRUE;
    }
    return FALSE;
}

u32 AbilityBattleEffectsEachSlot(enum AbilityEffect caseID, enum BattlerId battler, enum Move move, bool32 shouldAbilityTrigger, const enum Ability *filter)
{
    u8 *done = &gBattleStruct->abilitySlotsDone[battler][caseID];

    for (u32 i = 0; i < NUM_ABILITY_SLOTS; i++)
    {
        enum Ability ability;

        if (*done & (1u << i))
            continue;
        *done |= (1u << i);

        ability = GetBattlerAbilityInSlot(battler, i);
        if (ability == ABILITY_NONE || !IsAbilityInFilter(ability, filter))
            continue;

        u32 effect = AbilityBattleEffects(caseID, battler, ability, move, shouldAbilityTrigger);
        if (effect)
            return effect;
    }

    // Every slot has been tried: start from slot I next time.
    *done = 0;
    return 0;
}

// Forget which slots have triggered, e.g. when the battler switches in or a new turn starts.
void ResetAbilitySlotTriggers(enum BattlerId battler)
{
    for (u32 i = 0; i < ABILITYEFFECT_COUNT; i++)
        gBattleStruct->abilitySlotsDone[battler][i] = 0;
    gBattleStruct->changedAbilitySlots[battler] = 0;
}

// Role Play and Skill Swap.
//
// Role Play copies one of the target's abilities, picked at random, into the
// user's first empty slot. If the user's three slots are full, the copies replace
// them in menu order: the first replaces slot I, the next slot II, and so on.
// Skill Swap swaps one random ability of the user with one random ability of
// the target, each going into the slot the other's left.
// Abilities the other Pokémon already has aren't picked, so no Pokémon ends up
// with the same ability twice; if nothing can be picked, the move fails.

u32 GetPickableAbilitySlots(enum BattlerId from, enum BattlerId to, bool32 forSwap, u8 *slots)
{
    u32 count = 0;

    for (u32 slot = 0; slot < NUM_ABILITY_SLOTS; slot++)
    {
        enum Ability ability = gBattleMons[from].abilities[slot];

        if (ability == ABILITY_NONE || GetBattlerAbilitySlot(to, ability) != NUM_ABILITY_SLOTS)
            continue;
        if (forSwap ? gAbilitiesInfo[ability].cantBeSwapped : gAbilitiesInfo[ability].cantBeCopied)
            continue;
        slots[count++] = slot;
    }
    return count;
}

// The user's first empty slot, or the next one in menu order. Abilities that
// can't be suppressed (Multitype, ...) can't be replaced.
u32 GetRolePlayUserSlot(enum BattlerId user)
{
    for (u32 slot = 0; slot < NUM_ABILITY_SLOTS; slot++)
    {
        if (gBattleMons[user].abilities[slot] == ABILITY_NONE)
            return slot;
    }
    for (u32 i = 0; i < NUM_ABILITY_SLOTS; i++)
    {
        u32 slot = (gBattleStruct->rolePlayNextSlot[user] + i) % NUM_ABILITY_SLOTS;
        if (!gAbilitiesInfo[gBattleMons[user].abilities[slot]].cantBeSuppressed)
            return slot;
    }
    return NUM_ABILITY_SLOTS;
}

// Trace copies a random one of the target's abilities, skipping ones that can't
// be traced and ones the Trace Pokémon already has.
static u32 GetTraceableAbilitySlots(enum BattlerId user, enum BattlerId target, u8 *slots)
{
    u32 count = 0;

    if (!IsBattlerAlive(target))
        return 0;
    for (u32 slot = 0; slot < NUM_ABILITY_SLOTS; slot++)
    {
        enum Ability ability = gBattleMons[target].abilities[slot];

        if (ability == ABILITY_NONE || gAbilitiesInfo[ability].cantBeTraced
         || GetBattlerAbilitySlot(user, ability) != NUM_ABILITY_SLOTS)
            continue;
        slots[count++] = slot;
    }
    return count;
}

bool32 CanTraceAbilityFrom(enum BattlerId user, enum BattlerId target)
{
    u8 slots[NUM_ABILITY_SLOTS];
    return GetTraceableAbilitySlots(user, target, slots) != 0;
}

enum Ability PickTraceAbility(enum BattlerId user, enum BattlerId target)
{
    u8 slots[NUM_ABILITY_SLOTS];
    u32 count = GetTraceableAbilitySlots(user, target, slots);

    if (count == 0)
        return ABILITY_NONE;
    return gBattleMons[target].abilities[slots[RandomUniform(RNG_TRACE_ABILITY, 0, count - 1)]];
}

bool32 TryPickRolePlayAbility(enum BattlerId user, enum BattlerId target, struct AbilityCopy *copy)
{
    u8 slots[NUM_ABILITY_SLOTS];
    u32 count = GetPickableAbilitySlots(target, user, FALSE, slots);
    u32 userSlot = GetRolePlayUserSlot(user);

    if (count == 0 || userSlot == NUM_ABILITY_SLOTS)
        return FALSE;
    if (gBattleMons[user].abilities[userSlot] != ABILITY_NONE)
        gBattleStruct->rolePlayNextSlot[user] = (userSlot + 1) % NUM_ABILITY_SLOTS;

    copy->userSlot = userSlot;
    copy->userOld = gBattleMons[user].abilities[userSlot];
    copy->userNew = gBattleMons[target].abilities[slots[RandomUniform(RNG_ROLE_PLAY, 0, count - 1)]];
    return TRUE;
}

bool32 TryPickSkillSwapAbilities(enum BattlerId user, enum BattlerId target, struct AbilityCopy *copy)
{
    u8 userSlots[NUM_ABILITY_SLOTS], targetSlots[NUM_ABILITY_SLOTS];
    u32 userCount = GetPickableAbilitySlots(user, target, TRUE, userSlots);
    u32 targetCount = GetPickableAbilitySlots(target, user, TRUE, targetSlots);

    if (userCount == 0 || targetCount == 0)
        return FALSE;

    copy->userSlot = userSlots[RandomUniform(RNG_SKILL_SWAP_USER, 0, userCount - 1)];
    copy->targetSlot = targetSlots[RandomUniform(RNG_SKILL_SWAP_TARGET, 0, targetCount - 1)];
    copy->userOld = copy->targetNew = gBattleMons[user].abilities[copy->userSlot];
    copy->targetOld = copy->userNew = gBattleMons[target].abilities[copy->targetSlot];
    return TRUE;
}

// The trainer AI.

bool32 AI_BattlerHasAbility(enum BattlerId battler, enum Ability ability)
{
    if (ability == ABILITY_NONE || battler >= MAX_BATTLERS_COUNT)
        return FALSE;
    if (gAiLogicData->abilities[battler] == ability)
        return TRUE;
    return BattlerHasAbilityIgnoreMoldBreaker(battler, ability);
}

enum Ability AI_GetBattlerAbilityInSlot(enum BattlerId battler, u32 slot)
{
    if (battler >= MAX_BATTLERS_COUNT)
        return ABILITY_NONE;
    return GetAbilityForSlot(battler, gAiLogicData->abilities[battler], slot);
}

// abilities is a list ending in ABILITY_NONE.
bool32 AI_BattlerHasAnyAbility(enum BattlerId battler, const enum Ability *abilities)
{
    for (u32 i = 0; abilities[i] != ABILITY_NONE; i++)
    {
        if (AI_BattlerHasAbility(battler, abilities[i]))
            return TRUE;
    }
    return FALSE;
}

bool32 AI_AnyBattlerAbility(enum BattlerId battler, bool32 (*check)(enum Ability ability))
{
    for (u32 slot = 0; slot < NUM_ABILITY_SLOTS; slot++)
    {
        enum Ability ability = AI_GetBattlerAbilityInSlot(battler, slot);
        if (ability != ABILITY_NONE && check(ability))
            return TRUE;
    }
    return FALSE;
}

s32 AI_GetBattlerAbilitiesRating(enum BattlerId battler)
{
    s32 rating = 0;

    for (u32 i = 0; i < NUM_ABILITY_SLOTS; i++)
    {
        enum Ability ability = GetBattlerAbilityInSlotInternal(battler, i, TRUE, FALSE);
        if (ability != ABILITY_NONE)
            rating += gAbilitiesInfo[ability].aiRating;
    }
    return rating;
}
