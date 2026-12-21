#include "global.h"
#include "battle.h"
#include "data.h"
#include "event_data.h"
#include "money.h"
#include "pokemon.h"
#include "random.h"
#include "random_battle.h"
#include "script_pokemon_util.h"
#include "string_util.h"
#include "tournament.h"
#include "constants/abilities.h"
#include "constants/battle_ai.h"
#include "constants/characters.h"
#include "constants/items.h"
#include "constants/moves.h"
#include "constants/opponents.h"
#include "constants/tournament.h"

// Hack: Trainer Hill tournaments, run from the Battle Hall desk. A cup is three
// matches in a row: two random trainers from the cup's regular pool, then a random
// finalist. The party is healed between matches and losing just ends the run (no
// white-out). Items can't be used in battle and SET mode is enforced (hooks in
// battle_util.c and battle_main.c). Every pool trainer is fought as
// TRAINER_TOURNAMENT, which GetTrainerStructFromId redirects to the trainer in
// VAR_TOURNAMENT_OPPONENT. VAR_TOURNAMENT_STATE holds the cup and round of the run,
// VAR_TOURNAMENT_WINS a bit per cup won and VAR_TOURNAMENT_EGG the species of a
// prize Egg the lobby attendant is holding for a player whose party was full.

static const struct Trainer sTournamentTrainers[DIFFICULTY_COUNT][TOURNAMENT_TRAINERS_COUNT] =
{
#include "data/tournament_trainers.h"
};

enum TournamentReward
{
    REWARD_POTIONS,
    REWARD_HELD_ITEM,
    REWARD_EGG,
    REWARD_RARE_ITEM,
};

struct TournamentCup
{
    const u8 *name;
    const u8 *info;
    u16 badgesNeeded;
    u16 levelCap;       // 0: no cap.
    u16 entryFee;
    u16 prizeMoney;     // Halved after the first win.
    u16 potion;
    u8 potionChance;    // Out of 100; the rest goes to the held item and the Egg.
    u8 heldItemChance;
};

static const struct TournamentCup sCups[TOURNAMENT_CUP_COUNT] =
{
    [TOURNAMENT_CUP_ROOKIE] =
    {
        .name = COMPOUND_STRING("Rookie Cup"),
        .info = COMPOUND_STRING("The Rookie Cup: single battles,\n"
                                "Pokémon up to Lv. 15. No entry fee.\p"
                                "No items in battle, and Set mode.\n"
                                "Will you enter?"),
        .badgesNeeded = 0,
        .levelCap = 15,
        .entryFee = 0,
        .prizeMoney = 2000,
        .potion = ITEM_POTION,
        .potionChance = 100,
    },
    [TOURNAMENT_CUP_CHALLENGER] =
    {
        .name = COMPOUND_STRING("Challenger Cup"),
        .info = COMPOUND_STRING("The Challenger Cup: single battles,\n"
                                "Pokémon up to Lv. 25. No entry fee.\p"
                                "No items in battle, and Set mode.\n"
                                "Will you enter?"),
        .badgesNeeded = 2,
        .levelCap = 25,
        .entryFee = 0,
        .prizeMoney = 5000,
        .potion = ITEM_SUPER_POTION,
        .potionChance = 100,
    },
    [TOURNAMENT_CUP_ACE] =
    {
        .name = COMPOUND_STRING("Ace Cup"),
        .info = COMPOUND_STRING("The Ace Cup: double battles,\n"
                                "Pokémon up to Lv. 35. Entry is ¥1000.\p"
                                "No items in battle, and Set mode.\n"
                                "Will you enter?"),
        .badgesNeeded = 4,
        .levelCap = 35,
        .entryFee = 1000,
        .prizeMoney = 7500,
        .potion = ITEM_SUPER_POTION,
        .potionChance = 60,
        .heldItemChance = 40,
    },
    [TOURNAMENT_CUP_VETERAN] =
    {
        .name = COMPOUND_STRING("Veteran Cup"),
        .info = COMPOUND_STRING("The Veteran Cup: double battles,\n"
                                "Pokémon up to Lv. 50. Entry is ¥2500.\p"
                                "No items in battle, and Set mode.\n"
                                "Will you enter?"),
        .badgesNeeded = 6,
        .levelCap = 50,
        .entryFee = 2500,
        .prizeMoney = 10000,
        .potion = ITEM_HYPER_POTION,
        .potionChance = 55,
        .heldItemChance = 35, // The last 10% is an Egg, the rarest prize.
    },
    [TOURNAMENT_CUP_OPEN] =
    {
        .name = COMPOUND_STRING("Open Cup"),
        .info = COMPOUND_STRING("The Open Cup: double battles,\n"
                                "no level limit. Entry is ¥5000.\p"
                                "No items in battle, and Set mode.\n"
                                "Will you enter?"),
        .badgesNeeded = NUM_BADGES, // Or win the Veteran Cup.
        .levelCap = 0,
        .entryFee = 5000,
        .prizeMoney = 20000,
        .potion = ITEM_NONE, // Always a rare item.
    },
};

#define TOURNAMENT_POTION_COUNT 3

// The lobby clerk's held items, unlocking with badges on the same tiers.
static const struct { u16 item; u8 badges; } sHeldItemPrizes[] =
{
    { ITEM_SILK_SCARF, 0 }, { ITEM_CHARCOAL, 0 }, { ITEM_MYSTIC_WATER, 0 },
    { ITEM_MIRACLE_SEED, 0 }, { ITEM_MAGNET, 0 },
    { ITEM_SILVER_POWDER, 3 }, { ITEM_SHARP_BEAK, 3 }, { ITEM_NEVER_MELT_ICE, 3 },
    { ITEM_BLACK_BELT, 3 }, { ITEM_POISON_BARB, 3 }, { ITEM_SOFT_SAND, 3 },
    { ITEM_TWISTED_SPOON, 3 }, { ITEM_HARD_STONE, 3 }, { ITEM_SPELL_TAG, 3 },
    { ITEM_DRAGON_FANG, 3 }, { ITEM_BLACK_GLASSES, 3 }, { ITEM_METAL_COAT, 3 },
    { ITEM_SEA_INCENSE, 3 }, { ITEM_WHITE_HERB, 3 }, { ITEM_MENTAL_HERB, 3 },
    { ITEM_QUICK_CLAW, 4 }, { ITEM_KINGS_ROCK, 4 }, { ITEM_FOCUS_BAND, 4 }, { ITEM_LAX_INCENSE, 4 },
    { ITEM_BRIGHT_POWDER, 5 }, { ITEM_SCOPE_LENS, 5 }, { ITEM_SHELL_BELL, 5 },
    { ITEM_LEFTOVERS, 6 },
    { ITEM_CHOICE_BAND, 8 }, { ITEM_CHOICE_SPECS, 8 },
};

// Open Cup prizes. Only the Hoenn fossils, since Devon can only revive those.
static const u16 sRareItemPrizes[] =
{
    ITEM_LEFTOVERS,
    ITEM_CHOICE_BAND,
    ITEM_CHOICE_SPECS,
    ITEM_LUM_BERRY,
    ITEM_KINGS_ROCK,
    ITEM_BRIGHT_POWDER,
    ITEM_PP_MAX,     // PP Min.
    ITEM_MAX_ELIXIR, // MP Max.
    ITEM_ROOT_FOSSIL,
    ITEM_CLAW_FOSSIL,
};

// A mix of rare and strong Pokémon.
static const u16 sEggPrizes[] =
{
    SPECIES_PICHU, SPECIES_ABRA, SPECIES_MACHOP, SPECIES_GROWLITHE, SPECIES_VULPIX,
    SPECIES_HORSEA, SPECIES_SMOOCHUM, SPECIES_MAGBY, SPECIES_ELEKID, SPECIES_LAPRAS,
    SPECIES_SNORLAX, SPECIES_TYROGUE, SPECIES_EEVEE, SPECIES_DITTO, SPECIES_DRATINI,
    SPECIES_PINSIR, SPECIES_HERACROSS, SPECIES_DELIBIRD, SPECIES_LARVITAR, SPECIES_RALTS,
    SPECIES_ARON, SPECIES_ABSOL, SPECIES_BAGON, SPECIES_BELDUM,
};

#define STATE_CUP(state)    ((state) / TOURNAMENT_ROUNDS)
#define STATE_ROUND(state)  ((state) % TOURNAMENT_ROUNDS)

const struct Trainer *GetTournamentTrainer(void)
{
    u32 opponent = VarGet(VAR_TOURNAMENT_OPPONENT);

    if (opponent >= TOURNAMENT_TRAINERS_COUNT)
        opponent = 0;
    return &sTournamentTrainers[DIFFICULTY_NORMAL][opponent];
}

bool32 IsTournamentTrainer(u32 trainerId)
{
    return trainerId == TRAINER_TOURNAMENT;
}

bool32 IsTournamentCupOpen(u32 cup, u32 badges, u32 cupsWon)
{
    if (cup >= TOURNAMENT_CUP_COUNT)
        return FALSE;
    if (cup == TOURNAMENT_CUP_OPEN && (cupsWon & (1 << TOURNAMENT_CUP_VETERAN)))
        return TRUE;
    return badges >= sCups[cup].badgesNeeded;
}

u32 GetTournamentLevelCap(u32 cup)
{
    return sCups[cup].levelCap;
}

u32 GetTournamentEntryFee(u32 cup)
{
    return sCups[cup].entryFee;
}

u32 GetTournamentPrizeMoney(u32 cup, bool32 wonBefore)
{
    return wonBefore ? sCups[cup].prizeMoney / 2 : sCups[cup].prizeMoney;
}

// Rounds 1 and 2 face two different regular trainers; round 3 a finalist.
u32 PickTournamentOpponent(u32 cup, u32 round, u32 lastOpponent)
{
    u32 first = cup * TOURNAMENT_TRAINERS_PER_CUP;
    u32 opponent;

    if (round == TOURNAMENT_ROUNDS - 1)
        return first + TOURNAMENT_REGULARS_PER_CUP + Random() % TOURNAMENT_FINALISTS_PER_CUP;
    do
    {
        opponent = first + Random() % TOURNAMENT_REGULARS_PER_CUP;
    } while (round != 0 && opponent == lastOpponent);
    return opponent;
}

// Everything in the party must be at or under the cap, and doubles need two Pokémon.
// Buffers the first Pokémon over the cap (STR_VAR_1) and the cap (STR_VAR_2).
u32 GetTournamentCheckPartyResult(u32 cup)
{
    u32 count = 0;
    u32 cap = sCups[cup].levelCap;

    for (u32 i = 0; i < PARTY_SIZE; i++)
    {
        struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][i];

        if (GetMonData(mon, MON_DATA_SPECIES) == SPECIES_NONE || GetMonData(mon, MON_DATA_IS_EGG))
            continue;
        count++;
        if (cap != 0 && GetMonData(mon, MON_DATA_LEVEL) > cap)
        {
            GetMonData(mon, MON_DATA_NICKNAME, gStringVar1);
            StringGet_Nickname(gStringVar1);
            ConvertIntToDecimalStringN(gStringVar2, cap, STR_CONV_MODE_LEFT_ALIGN, 3);
            return TOURNAMENT_PARTY_OVER_CAP;
        }
    }
    if (cup >= TOURNAMENT_CUP_ACE && count < 2)
        return TOURNAMENT_PARTY_TOO_FEW;
    if (!IsEnoughMoney(&gSaveBlock1Ptr->money, sCups[cup].entryFee))
        return TOURNAMENT_PARTY_NO_MONEY;
    return TOURNAMENT_PARTY_OK;
}

// Special: VAR_RESULT is whether the cup in VAR_0x8004 is open.
void Tournament_IsCupOpen(void)
{
    gSpecialVar_Result = IsTournamentCupOpen(gSpecialVar_0x8004, GetPlayerBadgeCount(), VarGet(VAR_TOURNAMENT_WINS));
}

// Special: puts the rules of the cup in VAR_0x8004 in gStringVar4.
void Tournament_BufferCupInfo(void)
{
    StringCopy(gStringVar4, sCups[gSpecialVar_0x8004].info);
}

// Special: VAR_RESULT is a TOURNAMENT_PARTY_* result for the cup in VAR_0x8004.
void Tournament_CheckParty(void)
{
    gSpecialVar_Result = GetTournamentCheckPartyResult(gSpecialVar_0x8004);
}

// Special: takes the entry fee and starts a run of the cup in VAR_0x8004.
void Tournament_Begin(void)
{
    u32 cup = gSpecialVar_0x8004;

    RemoveMoney(&gSaveBlock1Ptr->money, sCups[cup].entryFee);
    VarSet(VAR_TOURNAMENT_STATE, cup * TOURNAMENT_ROUNDS);
}

// Special: picks the opponent for this round. Buffers the round (STR_VAR_1) and
// the opponent's class and name (STR_VAR_2).
void Tournament_PickOpponent(void)
{
    u32 state = VarGet(VAR_TOURNAMENT_STATE);
    u32 round = STATE_ROUND(state);
    u32 opponent = PickTournamentOpponent(STATE_CUP(state), round, VarGet(VAR_TOURNAMENT_OPPONENT));
    const struct Trainer *trainer;
    u8 *end;

    VarSet(VAR_TOURNAMENT_OPPONENT, opponent);
    trainer = GetTournamentTrainer();
    if (round == TOURNAMENT_ROUNDS - 1)
        StringCopy(gStringVar1, COMPOUND_STRING("the Final"));
    else
        StringCopy(gStringVar1, round == 0 ? COMPOUND_STRING("Round 1") : COMPOUND_STRING("Round 2"));
    end = StringCopy(gStringVar2, gTrainerClasses[trainer->trainerClass].name);
    *end++ = CHAR_SPACE;
    StringCopy(end, trainer->trainerName);
}

// Special: after a win, moves on to the next round. VAR_RESULT is TRUE when that
// was the final.
void Tournament_AdvanceRound(void)
{
    u32 state = VarGet(VAR_TOURNAMENT_STATE);

    if (STATE_ROUND(state) == TOURNAMENT_ROUNDS - 1)
    {
        gSpecialVar_Result = TRUE;
        return;
    }
    VarSet(VAR_TOURNAMENT_STATE, state + 1);
    gSpecialVar_Result = FALSE;
}

static u32 PickHeldItemPrize(void)
{
    u32 badges = GetPlayerBadgeCount();
    u32 count = 0, pick;

    for (u32 i = 0; i < ARRAY_COUNT(sHeldItemPrizes); i++)
    {
        if (badges >= sHeldItemPrizes[i].badges)
            count++;
    }
    pick = Random() % count;
    for (u32 i = 0; i < ARRAY_COUNT(sHeldItemPrizes); i++)
    {
        if (badges >= sHeldItemPrizes[i].badges && pick-- == 0)
            return sHeldItemPrizes[i].item;
    }
    return sHeldItemPrizes[0].item;
}

static enum TournamentReward PickReward(u32 cup)
{
    u32 roll;

    if (sCups[cup].potion == ITEM_NONE)
        return REWARD_RARE_ITEM;
    roll = Random() % 100;
    if (roll < sCups[cup].potionChance)
        return REWARD_POTIONS;
    if (roll < sCups[cup].potionChance + sCups[cup].heldItemChance)
        return REWARD_HELD_ITEM;
    return REWARD_EGG;
}

// Special: gives the prize money and rolls the prize. Buffers the cup (STR_VAR_1)
// and the money (STR_VAR_2). VAR_RESULT is a TOURNAMENT_PRIZE_*; for an item,
// VAR_0x8005 is the item and VAR_0x8006 the amount.
void Tournament_GivePrize(void)
{
    u32 cup = STATE_CUP(VarGet(VAR_TOURNAMENT_STATE));
    u32 wins = VarGet(VAR_TOURNAMENT_WINS);
    u32 money = GetTournamentPrizeMoney(cup, wins & (1 << cup));

    AddMoney(&gSaveBlock1Ptr->money, money);
    VarSet(VAR_TOURNAMENT_WINS, wins | (1 << cup));
    StringCopy(gStringVar1, sCups[cup].name);
    ConvertIntToDecimalStringN(gStringVar2, money, STR_CONV_MODE_LEFT_ALIGN, 6);

    gSpecialVar_Result = TOURNAMENT_PRIZE_ITEM;
    gSpecialVar_0x8006 = 1;
    switch (PickReward(cup))
    {
    case REWARD_POTIONS:
        gSpecialVar_0x8005 = sCups[cup].potion;
        gSpecialVar_0x8006 = TOURNAMENT_POTION_COUNT;
        break;
    case REWARD_HELD_ITEM:
        gSpecialVar_0x8005 = PickHeldItemPrize();
        break;
    case REWARD_RARE_ITEM:
        gSpecialVar_0x8005 = sRareItemPrizes[Random() % ARRAY_COUNT(sRareItemPrizes)];
        break;
    case REWARD_EGG:
    {
        u32 species = sEggPrizes[Random() % ARRAY_COUNT(sEggPrizes)];

        if (CalculatePlayerPartyCount() < PARTY_SIZE)
        {
            ScriptGiveEgg(species);
            gSpecialVar_Result = TOURNAMENT_PRIZE_EGG;
        }
        else
        {
            // The attendant holds it until the player has room.
            VarSet(VAR_TOURNAMENT_EGG, species);
            gSpecialVar_Result = TOURNAMENT_PRIZE_EGG_STORED;
        }
        break;
    }
    }
}

// Special: ends the run, won or lost.
void Tournament_End(void)
{
    VarSet(VAR_TOURNAMENT_STATE, 0);
}

// Special (lobby attendant): gives a held prize Egg. VAR_RESULT is 0 if there is
// none, 1 if it was given and 2 if the party is still full.
void Tournament_GiveStoredEgg(void)
{
    u32 species = VarGet(VAR_TOURNAMENT_EGG);

    if (species == SPECIES_NONE)
    {
        gSpecialVar_Result = 0;
    }
    else if (CalculatePlayerPartyCount() >= PARTY_SIZE)
    {
        gSpecialVar_Result = 2;
    }
    else
    {
        ScriptGiveEgg(species);
        VarSet(VAR_TOURNAMENT_EGG, SPECIES_NONE);
        gSpecialVar_Result = 1;
    }
}
