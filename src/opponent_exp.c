#include "global.h"
#include "battle.h"
#include "battle_anim.h"
#include "battle_controllers.h"
#include "battle_gfx_sfx_util.h"
#include "battle_interface.h"
#include "battle_message.h"
#include "battle_script_commands.h"
#include "battle_util.h"
#include "config_changes.h"
#include "opponent_exp.h"
#include "item.h"
#include "pokemon.h"
#include "random.h"
#include "tail_bundle.h"
#include "constants/battle_anim.h"
#include "constants/battle_string_ids.h"
#include "constants/hold_effects.h"
#include "constants/items.h"

static bool32 CanOpponentGainExp(enum BattlerId battler)
{
    return !IsOnPlayerSide(battler)
        && IsBattlerAlive(battler)
        && GetMonData(GetBattlerMon(battler), MON_DATA_LEVEL) < MAX_LEVEL;
}

// Called for every battler whenever fainted Pokémon are handled. TRUE once per fainted Pokémon.
bool32 ShouldOpponentsGainExp(enum BattlerId battlerFainted)
{
    struct PartyState *state;

    if (!B_OPPONENTS_GAIN_EXP
     || !IsOnPlayerSide(battlerFainted)
     || IsGhostBattleWithoutScope() // The message would name the ghost.
     || IsAiVsAiBattle()
     || !BattleTypeAllowsExp())
        return FALSE;

    state = GetBattlerPartyState(battlerFainted);
    if (gBattleMons[battlerFainted].hp != 0)
    {
        state->gaveOpponentsExp = FALSE; // It may have been revived, and gives EXP again if it faints again.
        return FALSE;
    }

    // When the player has no Pokémon left the battle is over, so the EXP wouldn't matter.
    if (state->gaveOpponentsExp
     || gAbsentBattlerFlags & (1u << battlerFainted)
     || NoAliveMonsForPlayer())
        return FALSE;

    state->gaveOpponentsExp = TRUE;
    gBattlerFainted = battlerFainted;
    gBattleStruct->opponentExpNextBattler = 0;
    return TRUE;
}

// The same EXP the player's Pokémon would get, minus what depends on the player (traded Pokémon, EXP Charm...).
static u32 GetOpponentExp(enum BattlerId battler, enum BattlerId battlerFainted)
{
    struct Pokemon *mon = GetBattlerMon(battler);
    enum Species faintedSpecies = GetMonData(GetBattlerMon(battlerFainted), MON_DATA_SPECIES);
    u32 faintedLevel = gBattleMons[battlerFainted].level;
    s32 exp = gSpeciesInfo[faintedSpecies].expYield * faintedLevel;

    if (GetConfig(B_SCALED_EXP) >= GEN_5 && GetConfig(B_SCALED_EXP) != GEN_6)
        exp /= 5;
    else
        exp /= 7;

    if (GetConfig(B_TRAINER_EXP_MULTIPLIER) <= GEN_7)
        exp = (exp * 150) / 100;

    if (GetConfig(B_SPLIT_EXP) < GEN_6 && IsDoubleBattle() && IsBattlerAlive(GetPartnerBattler(battler)))
        exp /= 2;

    if (MonHasHeldItemEffect(mon, HOLD_EFFECT_LUCKY_EGG))
        exp = (exp * 150) / 100;
    if (GetConfig(B_UNEVOLVED_EXP_MULTIPLIER) >= GEN_6 && IsMonPastEvolutionLevel(mon))
        exp = (exp * 4915) / 4096;

    exp = ScaleExpToLevels(exp, faintedLevel, GetMonData(mon, MON_DATA_LEVEL));
    return max(exp, 1);
}

// Gives the next opposing Pokémon on the field its EXP and prepares the message. FALSE when all have theirs.
bool32 GiveExpToNextOpponent(void)
{
    while (gBattleStruct->opponentExpNextBattler < gBattlersCount)
    {
        enum BattlerId battler = gBattleStruct->opponentExpNextBattler++;
        struct Pokemon *mon = GetBattlerMon(battler);
        u32 gained, exp, maxExp;

        if (!CanOpponentGainExp(battler))
            continue;

        gained = GetOpponentExp(battler, gBattlerFainted);
        maxExp = gExperienceTables[gSpeciesInfo[GetMonData(mon, MON_DATA_SPECIES)].growthRate][MAX_LEVEL];
        exp = min(GetMonData(mon, MON_DATA_EXP) + gained, maxExp);
        SetMonData(mon, MON_DATA_EXP, &exp);

        gBattleStruct->opponentExpBattler = battler;
        gBattleStruct->opponentExpOldLevel = GetMonData(mon, MON_DATA_LEVEL);
        gBattleStruct->opponentExpLearnsetPos = 0;
        PREPARE_MON_NICK_WITH_PREFIX_BUFFER(gBattleTextBuff1, battler, gBattlerPartyIndexes[battler]);
        PREPARE_STRING_BUFFER(gBattleTextBuff2, STRINGID_EMPTYSTRING4);
        PREPARE_WORD_NUMBER_BUFFER(gBattleTextBuff3, 6, gained);
        return TRUE;
    }

    return FALSE;
}

// Raises the Pokémon that just gained EXP to its new level, if it has one, and prepares the message.
bool32 TryOpponentLevelUp(void)
{
    enum BattlerId battler = gBattleStruct->opponentExpBattler;
    struct Pokemon *mon = GetBattlerMon(battler);
    u32 level = GetLevelFromMonExp(mon);

    if (level <= gBattleStruct->opponentExpOldLevel)
        return FALSE;

    CalculateMonStats(mon);
    if (gBattleMons[battler].volatiles.transformed)
    {
        gBattleMons[battler].level = GetMonData(mon, MON_DATA_LEVEL);
        gBattleMons[battler].hp = GetMonData(mon, MON_DATA_HP);
        gBattleMons[battler].maxHP = GetMonData(mon, MON_DATA_MAX_HP);
    }
    else
    {
        CopyMonLevelAndBaseStatsToBattleMon(battler, mon, TRUE);
        if (gBattleMons[battler].volatiles.powerTrick)
        {
            u32 temp;
            SWAP(gBattleMons[battler].attack, gBattleMons[battler].defense, temp);
        }
    }

    PREPARE_BYTE_NUMBER_BUFFER(gBattleTextBuff2, 3, level);
    BtlController_EmitExpUpdate(battler, B_COMM_TO_CONTROLLER, gBattlerPartyIndexes[battler], 0);
    MarkBattlerForControllerExec(battler);
    return TRUE;
}

// Teaches it the next move of the levels it just grew, only while it has an empty move slot: a
// Trainer's chosen moves are never replaced.
bool32 TryOpponentLearnMove(void)
{
    enum BattlerId battler = gBattleStruct->opponentExpBattler;
    struct Pokemon *mon = GetBattlerMon(battler);
    const struct LevelUpMove *learnset = GetSpeciesLevelUpLearnset(GetMonData(mon, MON_DATA_SPECIES));
    u32 level = GetMonData(mon, MON_DATA_LEVEL);

    while (learnset[gBattleStruct->opponentExpLearnsetPos].move != LEVEL_UP_MOVE_END)
    {
        const struct LevelUpMove *entry = &learnset[gBattleStruct->opponentExpLearnsetPos++];

        if (entry->level <= gBattleStruct->opponentExpOldLevel || entry->level > level)
            continue;
        if (GiveMoveToMon(mon, entry->move) != entry->move)
            continue;

        if (!gBattleMons[battler].volatiles.transformed)
            GiveMoveToBattleMon(&gBattleMons[battler], entry->move);
        PREPARE_MOVE_BUFFER(gBattleTextBuff2, entry->move);
        return TRUE;
    }

    return FALSE;
}

static void CompleteOnLevelUpAnimDone(enum BattlerId battler)
{
    if (!gBattleSpritesDataPtr->healthBoxesData[battler].specialAnimActive)
    {
        UpdateHealthboxAttribute(gHealthboxSpriteIds[battler], GetBattlerMon(battler), HEALTHBOX_ALL);
        BtlController_Complete(battler);
    }
}

// The opponents' controllers get this only for a level-up, as they have no EXP bar to fill.
void OpponentHandleExpUpdate(enum BattlerId battler)
{
    InitAndLaunchSpecialAnimation(battler, battler, battler, B_ANIM_LVL_UP);
    gBattlerControllerFuncs[battler] = CompleteOnLevelUpAnimDone;
}

// Puts the Pokémon exactly this % of the way from its level to the next, rounded down.
void SetExpProgress(struct Pokemon *mon, u32 percent)
{
    const u32 *expTable = gExperienceTables[gSpeciesInfo[GetMonData(mon, MON_DATA_SPECIES)].growthRate];
    u32 level = GetMonData(mon, MON_DATA_LEVEL);
    u32 toNextLevel, exp;

    if (level >= MAX_LEVEL)
        return;

    toNextLevel = expTable[level + 1] - expTable[level];
    exp = expTable[level] + min(toNextLevel * percent / 100, toNextLevel - 1);
    SetMonData(mon, MON_DATA_EXP, &exp);
}

void RandomizeExpProgress(struct Pokemon *mon, u32 maxPercent)
{
    const u32 *expTable = gExperienceTables[gSpeciesInfo[GetMonData(mon, MON_DATA_SPECIES)].growthRate];
    u32 level = GetMonData(mon, MON_DATA_LEVEL);
    u32 toNextLevel, exp;

    if (level >= MAX_LEVEL || maxPercent == 0)
        return;

    toNextLevel = expTable[level + 1] - expTable[level];
    exp = expTable[level] + Random32() % min(toNextLevel * maxPercent / 100 + 1, toNextLevel);
    SetMonData(mon, MON_DATA_EXP, &exp);
}
