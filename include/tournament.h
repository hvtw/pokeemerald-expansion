#ifndef GUARD_TOURNAMENT_H
#define GUARD_TOURNAMENT_H

struct Trainer;

const struct Trainer *GetTournamentTrainer(void);
bool32 IsTournamentTrainer(u32 trainerId);
bool32 IsTournamentCupOpen(u32 cup, u32 badges, u32 cupsWon);
u32 GetTournamentLevelCap(u32 cup);
u32 GetTournamentEntryFee(u32 cup);
u32 GetTournamentPrizeMoney(u32 cup, bool32 wonBefore);
u32 PickTournamentOpponent(u32 cup, u32 round, u32 lastOpponent);
u32 GetTournamentCheckPartyResult(u32 cup);

void Tournament_IsCupOpen(void);
void Tournament_BufferCupInfo(void);
void Tournament_CheckParty(void);
void Tournament_Begin(void);
void Tournament_PickOpponent(void);
void Tournament_AdvanceRound(void);
void Tournament_GivePrize(void);
void Tournament_End(void);
void Tournament_GiveStoredEgg(void);

#endif // GUARD_TOURNAMENT_H
