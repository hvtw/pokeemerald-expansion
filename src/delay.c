#include "global.h"
#include "battle.h"
#include "battle_util.h"
#include "battle_scripts.h"
#include "ability_slots.h"
#include "delay.h"
#include "pokemon.h"
#include "constants/abilities.h"
#include "constants/battle_move_effects.h"

// HP a Pokémon pays itself as part of its own move. These are costs, not damage, so Delay doesn't
// hold them back (Substitute or Belly Drum would otherwise be free).
static bool32 IsHpCost(enum BattlerId battler)
{
    switch (GetMoveEffect(gCurrentMove))
    {
    case EFFECT_PAIN_SPLIT: // HP is shared out between both Pokémon, not taken as damage.
        return battler == gBattlerAttacker || battler == gBattlerTarget;
    case EFFECT_SUBSTITUTE:
    case EFFECT_SHED_TAIL:
    case EFFECT_BELLY_DRUM:
    case EFFECT_CURSE:
    case EFFECT_CLANGOROUS_SOUL:
    case EFFECT_STAT_CHANGE_HALF_HP: // Fillet Away.
    case EFFECT_MEMENTO:
    case EFFECT_FINAL_GAMBIT:
        return battler == gBattlerAttacker;
    default:
        return FALSE;
    }
}

bool32 ShouldDelayDamage(enum BattlerId battler, s32 damage)
{
    return damage > 0
        && !gBattleStruct->delayEndOfTurn
        && IsBattlerAlive(battler)
        && BattlerHasAbility(battler, ABILITY_DELAY)
        && !IsHpCost(battler);
}

void StoreDelayedDamage(enum BattlerId battler, s32 damage)
{
    s32 total = gBattleStruct->delayedDamage[battler] + damage;

    // It's taken through passiveHpUpdate (s16); no Pokémon has anywhere near this much HP.
    gBattleStruct->delayedDamage[battler] = min(total, INT16_MAX);
}

// Delay's pop-up and message are shown the first time it holds back a hit each turn.
bool32 ShouldAnnounceDelay(enum BattlerId battler)
{
    if (gBattleStruct->delayAnnounced & (1u << battler))
        return FALSE;

    gBattleStruct->delayAnnounced |= 1u << battler;
    gBattleScripting.battler = gBattlerAbility = battler;
    gLastUsedAbility = ABILITY_DELAY;
    return TRUE;
}

// Called for each battler at the end of the turn, with gBattlerAttacker set to it.
bool32 TryTakeDelayedDamage(enum BattlerId battler)
{
    u32 damage = gBattleStruct->delayedDamage[battler];

    gBattleStruct->delayEndOfTurn = TRUE;
    gBattleStruct->delayedDamage[battler] = 0;
    gBattleStruct->delayAnnounced &= ~(1u << battler);

    if (damage == 0 || !IsBattlerAlive(battler))
        return FALSE;

    SetPassiveDamageAmount(battler, damage);
    BattleScriptCall(BattleScript_DelayedDamage);
    return TRUE;
}

void EndDelayEndOfTurn(void)
{
    gBattleStruct->delayEndOfTurn = FALSE;
    gBattleStruct->delayAnnounced = 0;
}

// The Pokémon is leaving the field (or the battle is ending) before the end of the turn: the
// party Pokémon takes the held-back damage, and faints if it brings its HP to 0.
void TakeDelayedDamageOffField(enum BattlerId battler)
{
    u32 damage = gBattleStruct->delayedDamage[battler];

    gBattleStruct->delayedDamage[battler] = 0;
    gBattleStruct->delayAnnounced &= ~(1u << battler);
    if (damage == 0)
        return;

    struct Pokemon *mon = GetBattlerMon(battler);
    u32 hp = GetMonData(mon, MON_DATA_HP);

    hp = (hp > damage) ? hp - damage : 0;
    SetMonData(mon, MON_DATA_HP, &hp);
    gBattleMons[battler].hp = hp;
}
