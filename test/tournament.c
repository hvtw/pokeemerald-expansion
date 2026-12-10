#include "global.h"
#include "test/test.h"
#include "battle_setup.h"
#include "data.h"
#include "event_data.h"
#include "money.h"
#include "pokemon.h"
#include "tournament.h"
#include "constants/battle.h"
#include "constants/tournament.h"

// Hack: Trainer Hill tournaments (src/tournament.c).

static void GivePartyMon(u32 slot, u32 level)
{
    CreateMon(&gParties[B_TRAINER_PLAYER][slot], SPECIES_WOBBUFFET, level, 0, OTID_STRUCT_PLAYER_ID);
}

TEST("Tournament: cups open with badges, the Open Cup also with a Veteran Cup win")
{
    EXPECT(IsTournamentCupOpen(TOURNAMENT_CUP_ROOKIE, 0, 0));
    EXPECT(!IsTournamentCupOpen(TOURNAMENT_CUP_CHALLENGER, 1, 0));
    EXPECT(IsTournamentCupOpen(TOURNAMENT_CUP_CHALLENGER, 2, 0));
    EXPECT(!IsTournamentCupOpen(TOURNAMENT_CUP_ACE, 3, 0));
    EXPECT(IsTournamentCupOpen(TOURNAMENT_CUP_ACE, 4, 0));
    EXPECT(!IsTournamentCupOpen(TOURNAMENT_CUP_VETERAN, 5, 0));
    EXPECT(IsTournamentCupOpen(TOURNAMENT_CUP_VETERAN, 6, 0));
    EXPECT(!IsTournamentCupOpen(TOURNAMENT_CUP_OPEN, 7, 0));
    EXPECT(IsTournamentCupOpen(TOURNAMENT_CUP_OPEN, 8, 0));
    EXPECT(IsTournamentCupOpen(TOURNAMENT_CUP_OPEN, 6, 1 << TOURNAMENT_CUP_VETERAN));
}

TEST("Tournament: level caps, entry fees and prize money")
{
    EXPECT_EQ(GetTournamentLevelCap(TOURNAMENT_CUP_ROOKIE), 15);
    EXPECT_EQ(GetTournamentLevelCap(TOURNAMENT_CUP_CHALLENGER), 25);
    EXPECT_EQ(GetTournamentLevelCap(TOURNAMENT_CUP_ACE), 35);
    EXPECT_EQ(GetTournamentLevelCap(TOURNAMENT_CUP_VETERAN), 50);
    EXPECT_EQ(GetTournamentLevelCap(TOURNAMENT_CUP_OPEN), 0);
    EXPECT_EQ(GetTournamentEntryFee(TOURNAMENT_CUP_ROOKIE), 0);
    EXPECT_EQ(GetTournamentEntryFee(TOURNAMENT_CUP_CHALLENGER), 0);
    EXPECT_GT(GetTournamentEntryFee(TOURNAMENT_CUP_ACE), 0);
    EXPECT_EQ(GetTournamentPrizeMoney(TOURNAMENT_CUP_ROOKIE, FALSE), 2000);
    EXPECT_EQ(GetTournamentPrizeMoney(TOURNAMENT_CUP_ROOKIE, TRUE), 1000);
    EXPECT_EQ(GetTournamentPrizeMoney(TOURNAMENT_CUP_OPEN, FALSE), 20000);
}

TEST("Tournament: two different regular trainers, then a finalist")
{
    for (u32 cup = 0; cup < TOURNAMENT_CUP_COUNT; cup++)
    {
        u32 first = cup * TOURNAMENT_TRAINERS_PER_CUP;
        for (u32 i = 0; i < 20; i++)
        {
            u32 round1 = PickTournamentOpponent(cup, 0, 0);
            u32 round2 = PickTournamentOpponent(cup, 1, round1);
            u32 final = PickTournamentOpponent(cup, 2, round2);
            EXPECT_GE(round1, first);
            EXPECT_LT(round1, first + TOURNAMENT_REGULARS_PER_CUP);
            EXPECT_GE(round2, first);
            EXPECT_LT(round2, first + TOURNAMENT_REGULARS_PER_CUP);
            EXPECT_NE(round1, round2);
            EXPECT_GE(final, first + TOURNAMENT_REGULARS_PER_CUP);
            EXPECT_LT(final, first + TOURNAMENT_TRAINERS_PER_CUP);
        }
    }
}

TEST("Tournament: regular trainers are under the cap, finalists reach it, Ace Cup on is doubles")
{
    for (u32 cup = 0; cup < TOURNAMENT_CUP_COUNT; cup++)
    {
        u32 cap = GetTournamentLevelCap(cup);
        for (u32 i = 0; i < TOURNAMENT_TRAINERS_PER_CUP; i++)
        {
            u32 maxLevel = 0;
            VarSet(VAR_TOURNAMENT_OPPONENT, cup * TOURNAMENT_TRAINERS_PER_CUP + i);
            const struct Trainer *trainer = GetTrainerStructFromId(TRAINER_TOURNAMENT);
            EXPECT_EQ(trainer, GetTournamentTrainer());
            EXPECT_GE((u32)trainer->partySize, 2);
            for (u32 j = 0; j < trainer->partySize; j++)
                maxLevel = max(maxLevel, trainer->party[j].lvl);
            if (cap != 0)
            {
                if (i < TOURNAMENT_REGULARS_PER_CUP)
                    EXPECT_LT(maxLevel, cap);
                else
                    EXPECT_EQ(maxLevel, cap);
            }
            EXPECT_EQ((u32)(trainer->battleType == TRAINER_BATTLE_TYPE_DOUBLES), (u32)(cup >= TOURNAMENT_CUP_ACE));
        }
    }
}

TEST("Tournament: every Pokémon in the party must be at or under the cap")
{
    ZeroPlayerPartyMons();
    SetMoney(&gSaveBlock1Ptr->money, 0);
    GivePartyMon(0, 15);
    GivePartyMon(1, 10);
    EXPECT_EQ(GetTournamentCheckPartyResult(TOURNAMENT_CUP_ROOKIE), TOURNAMENT_PARTY_OK);
    GivePartyMon(2, 16);
    EXPECT_EQ(GetTournamentCheckPartyResult(TOURNAMENT_CUP_ROOKIE), TOURNAMENT_PARTY_OVER_CAP);
    EXPECT_EQ(GetTournamentCheckPartyResult(TOURNAMENT_CUP_CHALLENGER), TOURNAMENT_PARTY_OK);
}

TEST("Tournament: doubles cups need two Pokémon and the entry fee")
{
    ZeroPlayerPartyMons();
    GivePartyMon(0, 30);
    SetMoney(&gSaveBlock1Ptr->money, 999999);
    EXPECT_EQ(GetTournamentCheckPartyResult(TOURNAMENT_CUP_ACE), TOURNAMENT_PARTY_TOO_FEW);
    GivePartyMon(1, 30);
    EXPECT_EQ(GetTournamentCheckPartyResult(TOURNAMENT_CUP_ACE), TOURNAMENT_PARTY_OK);
    SetMoney(&gSaveBlock1Ptr->money, GetTournamentEntryFee(TOURNAMENT_CUP_ACE) - 1);
    EXPECT_EQ(GetTournamentCheckPartyResult(TOURNAMENT_CUP_ACE), TOURNAMENT_PARTY_NO_MONEY);
}

TEST("Tournament: the attendant hands over a held Egg once there's room")
{
    ZeroPlayerPartyMons();
    for (u32 i = 0; i < PARTY_SIZE; i++)
        GivePartyMon(i, 10);
    VarSet(VAR_TOURNAMENT_EGG, SPECIES_BAGON);
    Tournament_GiveStoredEgg();
    EXPECT_EQ(gSpecialVar_Result, 2);
    EXPECT_EQ(VarGet(VAR_TOURNAMENT_EGG), SPECIES_BAGON);
    ZeroMonData(&gParties[B_TRAINER_PLAYER][5]);
    Tournament_GiveStoredEgg();
    EXPECT_EQ(gSpecialVar_Result, 1);
    EXPECT_EQ(VarGet(VAR_TOURNAMENT_EGG), SPECIES_NONE);
    EXPECT(GetMonData(&gParties[B_TRAINER_PLAYER][5], MON_DATA_IS_EGG));
    EXPECT_EQ(GetMonData(&gParties[B_TRAINER_PLAYER][5], MON_DATA_SPECIES), SPECIES_BAGON);
}
