#include "global.h"
#include "battle.h"
#include "battle_controllers.h"
#include "battle_script_commands.h"
#include "battle_scripts.h"
#include "battle_stat_change.h"
#include "battle_util.h"
#include "ability_slots.h"
#include "support_abilities.h"
#include "constants/abilities.h"

// Hack: support abilities. See include/support_abilities.h.

enum Species GetSupportAbilityPartner(enum Ability ability)
{
    switch (ability)
    {
    case ABILITY_DIRECTOR:
        return SPECIES_VOLBEAT;
    case ABILITY_SIDE_MOUNTING:
        return SPECIES_MANTINE;
    case ABILITY_REEF_REFUGE:
        return SPECIES_CORSOLA; // Polypolony in the tracker, which isn't in the game yet.
    default:
        return SPECIES_NONE;
    }
}

// Side-Mounting gives Mantine Sharpshooter and Sniper, in its empty ability slots.
static void GiveSideMountingAbilities(enum BattlerId battler)
{
    static const enum Ability abilities[] = {ABILITY_SHARPSHOOTER, ABILITY_SNIPER};

    for (u32 i = 0; i < ARRAY_COUNT(abilities); i++)
    {
        if (GetBattlerAbilitySlot(battler, abilities[i]) != NUM_ABILITY_SLOTS)
            continue;
        for (u32 slot = 0; slot < NUM_ABILITY_SLOTS; slot++)
        {
            if (gBattleMons[battler].abilities[slot] == ABILITY_NONE)
            {
                // Set directly rather than with SetBattlerAbilityInSlot: neither ability does
                // anything on entry, so there's nothing for switchinabilities to activate.
                gBattleMons[battler].abilities[slot] = abilities[i];
                break;
            }
        }
    }
}

bool32 TryActivateSupportAbility(enum BattlerId battler, enum Ability ability)
{
    enum Species partnerSpecies = GetSupportAbilityPartner(ability);
    enum BattlerId partner = GetPartnerBattler(battler);

    if (partnerSpecies == SPECIES_NONE
     || !IsDoubleBattle()
     || !IsBattlerAlive(partner)
     || HasPartnerTrainer(battler)
     || gBattleMons[battler].volatiles.semiInvulnerable == STATE_COMMANDER
     || gBattleStruct->battlerState[partner].commanderSpecies != SPECIES_NONE
     || gBattleMons[partner].species != partnerSpecies
     || (gChosenActionByBattler[battler] == B_ACTION_SWITCH && !HasBattlerActedThisTurn(battler))
     || (gChosenActionByBattler[partner] == B_ACTION_SWITCH && !HasBattlerActedThisTurn(partner)))
        return FALSE;

    // The same state as Commander: the user hides and the partner is marked as supported.
    gBattleScripting.battler = battler;
    gEffectBattler = partner;
    gLastUsedAbility = ability;
    PREPARE_MON_NICK_BUFFER(gBattleTextBuff1, partner, gBattlerPartyIndexes[partner]);
    gBattleStruct->battlerState[battler].commandingDondozo = TRUE;
    gBattleStruct->battlerState[partner].commanderSpecies = gBattleMons[battler].species;
    gBattleMons[battler].volatiles.semiInvulnerable = STATE_COMMANDER;
    BtlController_EmitSpriteInvisibility(battler, B_COMM_TO_CONTROLLER, TRUE);
    MarkBattlerForControllerExec(battler);

    switch (ability)
    {
    case ABILITY_DIRECTOR:
        SetStatChange(partner, STAT_ATK, 1);
        SetStatChange(partner, STAT_DEF, 1);
        SetStatChange(partner, STAT_SPATK, 1);
        SetStatChange(partner, STAT_SPDEF, 1);
        SetStatChange(partner, STAT_SPEED, 1);
        BattleScriptCall(BattleScript_DirectorActivates);
        break;
    case ABILITY_SIDE_MOUNTING:
        SetStatChange(partner, STAT_SPATK, 1);
        GiveSideMountingAbilities(partner);
        BattleScriptCall(BattleScript_SideMountingActivates);
        break;
    case ABILITY_REEF_REFUGE:
    default:
        SetStatChange(partner, STAT_DEF, 2);
        SetStatChange(partner, STAT_SPDEF, 2);
        BattleScriptCall(BattleScript_ReefRefugeActivates);
        break;
    }
    return TRUE;
}

// The support ability of the hidden ally supporting `battler`. If checkSpecies is FALSE, the
// battler's species isn't checked (when it's leaving, gBattleMons may already hold its replacement).
static enum Ability GetSupportingAbilityInternal(enum BattlerId battler, bool32 checkSpecies)
{
    static const enum Ability supportAbilities[] = {ABILITY_DIRECTOR, ABILITY_SIDE_MOUNTING, ABILITY_REEF_REFUGE};
    enum BattlerId partner;

    if (!IsDoubleBattle() || gBattleStruct->battlerState[battler].commanderSpecies == SPECIES_NONE)
        return ABILITY_NONE;
    partner = GetPartnerBattler(battler);
    if (gBattleMons[partner].volatiles.semiInvulnerable != STATE_COMMANDER)
        return ABILITY_NONE;

    for (u32 i = 0; i < ARRAY_COUNT(supportAbilities); i++)
    {
        if (GetBattlerAbilitySlot(partner, supportAbilities[i]) != NUM_ABILITY_SLOTS
         && (!checkSpecies || gBattleMons[battler].species == GetSupportAbilityPartner(supportAbilities[i])))
            return supportAbilities[i];
    }
    return ABILITY_NONE;
}

enum Ability GetSupportingAbility(enum BattlerId battler)
{
    return GetSupportingAbilityInternal(battler, TRUE);
}

uq4_12_t GetSupportAbilityPowerModifier(enum BattlerId battlerAtk, enum Type moveType)
{
    switch (GetSupportingAbility(battlerAtk))
    {
    case ABILITY_SIDE_MOUNTING:
    case ABILITY_REEF_REFUGE:
        if (moveType == TYPE_WATER)
            return UQ_4_12(1.5);
        break;
    default:
        break;
    }
    return UQ_4_12(1.0);
}

bool32 CanSupportedBattlerSwitch(enum BattlerId battler)
{
    return GetSupportingAbility(battler) == ABILITY_DIRECTOR;
}

void EndSupportOnLeave(enum BattlerId battler)
{
    // Called when the supported Pokémon faints or (Director's Volbeat) switches out. Unlike
    // Commander's own release, this also lets the supporter choose an action next turn.
    if (GetSupportingAbilityInternal(battler, FALSE) == ABILITY_NONE)
        return;

    enum BattlerId partner = GetPartnerBattler(battler);
    gBattleStruct->battlerState[battler].commanderSpecies = SPECIES_NONE;
    gBattleStruct->battlerState[partner].commandingDondozo = FALSE;
    gBattleMons[partner].volatiles.semiInvulnerable = STATE_NONE;
    if (IsBattlerAlive(partner))
    {
        BtlController_EmitSpriteInvisibility(partner, B_COMM_TO_CONTROLLER, FALSE);
        MarkBattlerForControllerExec(partner);
    }
}
