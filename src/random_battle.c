#include "global.h"
#include "battle.h"
#include "battle_setup.h"
#include "data.h"
#include "event_data.h"
#include "money.h"
#include "random.h"
#include "random_battle.h"
#include "string_util.h"
#include "trainer_pools.h"
#include "constants/abilities.h"
#include "constants/battle_ai.h"
#include "constants/items.h"
#include "constants/moves.h"
#include "constants/opponents.h"
#include "constants/random_battle.h"

// Hack: Trainer Hill random battles. At the Battle Hall desk the player wagers money
// on a match against a trainer picked at random from a pool; winning pays back twice
// the wager, losing only costs the wager (no white-out). The pool has tiers that
// follow the player's badges; a high-stakes match is one tier above, for a bigger
// wager. Every pool trainer is fought as TRAINER_RANDOM_BATTLE, which
// GetTrainerStructFromId redirects to the trainer in VAR_RANDOM_BATTLE_OPPONENT.

static const struct Trainer sRandomBattleTrainers[DIFFICULTY_COUNT][RANDOM_BATTLE_TRAINERS_COUNT] =
{
#include "data/random_battle_trainers.h"
};

static const u16 sWagers[RANDOM_BATTLE_TIER_COUNT] =
{
    RANDOM_BATTLE_WAGER_T0,
    RANDOM_BATTLE_WAGER_T1,
    RANDOM_BATTLE_WAGER_T2,
    RANDOM_BATTLE_WAGER_T3,
    RANDOM_BATTLE_WAGER_T4,
    RANDOM_BATTLE_WAGER_T5,
};

const struct Trainer *GetRandomBattleTrainer(void)
{
    u32 opponent = VarGet(VAR_RANDOM_BATTLE_OPPONENT);

    if (opponent >= RANDOM_BATTLE_TRAINERS_COUNT)
        opponent = 0;
    return &sRandomBattleTrainers[DIFFICULTY_NORMAL][opponent];
}

bool32 IsRandomBattleTrainer(u32 trainerId)
{
    return trainerId == TRAINER_RANDOM_BATTLE;
}

// 0-1 badges: tier 0, 2-3: tier 1, 4-5: tier 2, 6-7: tier 3, 8: tier 4.
u32 GetRandomBattleBadgeTier(u32 badges)
{
    u32 tier = badges / 2;

    return min(tier, RANDOM_BATTLE_TOP_BADGE_TIER);
}

u32 GetRandomBattleWager(u32 tier)
{
    return sWagers[min(tier, RANDOM_BATTLE_TIER_COUNT - 1)];
}

u32 GetRandomBattleTier(u32 opponent)
{
    return min(opponent / RANDOM_BATTLE_TRAINERS_PER_TIER, RANDOM_BATTLE_TIER_COUNT - 1);
}

// Never the same trainer twice in a row.
u32 PickRandomBattleOpponent(u32 tier, u32 lastOpponent)
{
    u32 opponent;

    do
    {
        opponent = tier * RANDOM_BATTLE_TRAINERS_PER_TIER + Random() % RANDOM_BATTLE_TRAINERS_PER_TIER;
    } while (opponent == lastOpponent);
    return opponent;
}

// Winning pays the wager back plus the same again.
u32 GetRandomBattlePrize(void)
{
    return 2 * GetRandomBattleWager(GetRandomBattleTier(VarGet(VAR_RANDOM_BATTLE_OPPONENT)));
}

// Also used by the tournaments (src/tournament.c).
u32 GetPlayerBadgeCount(void)
{
    u32 count = 0;

    for (u32 flag = FLAG_BADGE01_GET; flag < FLAG_BADGE01_GET + NUM_BADGES; flag++)
    {
        if (FlagGet(flag))
            count++;
    }
    return count;
}

static u32 GetStakeTier(u32 stakes)
{
    u32 tier = GetRandomBattleBadgeTier(GetPlayerBadgeCount());

    if (stakes == RANDOM_BATTLE_HIGH_STAKES)
        tier++;
    return min(tier, RANDOM_BATTLE_TIER_COUNT - 1);
}

// Special: buffers the standard wager (STR_VAR_1) and the high-stakes wager (STR_VAR_2).
void RandomBattle_BufferWagers(void)
{
    ConvertIntToDecimalStringN(gStringVar1, GetRandomBattleWager(GetStakeTier(RANDOM_BATTLE_STANDARD)), STR_CONV_MODE_LEFT_ALIGN, 6);
    ConvertIntToDecimalStringN(gStringVar2, GetRandomBattleWager(GetStakeTier(RANDOM_BATTLE_HIGH_STAKES)), STR_CONV_MODE_LEFT_ALIGN, 6);
}

// Special: takes the wager for the stakes in VAR_0x8004 and picks the opponent.
// VAR_RESULT is FALSE if the player can't afford it.
void RandomBattle_Start(void)
{
    u32 tier = GetStakeTier(gSpecialVar_0x8004);
    u32 wager = GetRandomBattleWager(tier);
    u32 opponent;

    if (!IsEnoughMoney(&gSaveBlock1Ptr->money, wager))
    {
        gSpecialVar_Result = FALSE;
        return;
    }
    RemoveMoney(&gSaveBlock1Ptr->money, wager);
    opponent = PickRandomBattleOpponent(tier, VarGet(VAR_RANDOM_BATTLE_OPPONENT));
    VarSet(VAR_RANDOM_BATTLE_OPPONENT, opponent);
    gSpecialVar_Result = TRUE;
}

// Special: buffers the opponent's class (STR_VAR_1), name (STR_VAR_2) and the prize
// (STR_VAR_3). Separate from RandomBattle_Start because redrawing the money box
// overwrites STR_VAR_1, so this must run after updatemoneybox.
void RandomBattle_BufferOpponent(void)
{
    const struct Trainer *trainer = GetRandomBattleTrainer();

    StringCopy(gStringVar1, gTrainerClasses[trainer->trainerClass].name);
    StringCopy(gStringVar2, trainer->trainerName);
    ConvertIntToDecimalStringN(gStringVar3, GetRandomBattlePrize(), STR_CONV_MODE_LEFT_ALIGN, 6);
}
