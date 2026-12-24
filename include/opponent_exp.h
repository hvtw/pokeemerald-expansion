#ifndef GUARD_OPPONENT_EXP_H
#define GUARD_OPPONENT_EXP_H

// Hack: opposing Trainers' Pokémon gain EXP in battle, like the player's. When one of the player's
// Pokémon faints, every opposing Pokémon on the field gains EXP, and can grow a level (or more) and
// learn a move on the spot. It lasts for that battle: Trainers' parties are made anew every time.
// Battles that give the player no EXP (link, Battle Frontier...) don't give any to opponents either.
// Engine code calls into these with small "Hack: opponents gain EXP" hooks.

bool32 ShouldOpponentsGainExp(enum BattlerId battlerFainted);
bool32 GiveExpToNextOpponent(void);
bool32 TryOpponentLevelUp(void);
bool32 TryOpponentLearnMove(void);
void OpponentHandleExpUpdate(enum BattlerId battler);

#endif // GUARD_OPPONENT_EXP_H
