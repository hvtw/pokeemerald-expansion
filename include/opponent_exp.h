#ifndef GUARD_OPPONENT_EXP_H
#define GUARD_OPPONENT_EXP_H

// Hack: opposing Pokémon, wild and Trainers', gain EXP in battle like the player's. When one of the
// player's Pokémon faints, every opposing Pokémon on the field gains EXP, and can grow a level (or
// more) and learn a move on the spot. It lasts for that battle (Trainers' parties are made anew every
// time), except for wild Pokémon that are caught and roaming ones, which keep their new level.
// Battles that give the player no EXP (link, Battle Frontier...) don't give any to opponents either.
// Engine code calls into these with small "Hack: opponents gain EXP" hooks.

bool32 ShouldOpponentsGainExp(enum BattlerId battlerFainted);
bool32 GiveExpToNextOpponent(void);
bool32 TryOpponentLevelUp(void);
bool32 TryOpponentLearnMove(void);
void OpponentHandleExpUpdate(enum BattlerId battler);

// Wild and Trainers' Pokémon are created part of the way to their next level (B_WILD_EXP_PROGRESS_MAX
// and B_TRAINER_EXP_PROGRESS_MAX), instead of with the least EXP their level can have.
void RandomizeExpProgress(struct Pokemon *mon, u32 maxPercent);
void SetExpProgress(struct Pokemon *mon, u32 percent);

#endif // GUARD_OPPONENT_EXP_H
