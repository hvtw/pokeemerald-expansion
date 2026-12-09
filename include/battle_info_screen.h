#ifndef GUARD_BATTLE_INFO_SCREEN_H
#define GUARD_BATTLE_INFO_SCREEN_H

// Hack: battle info screen. Pressing L while choosing an action opens a screen listing the field
// conditions and every Pokémon's status, effects and stat stages, with the turns they have left.

extern bool8 gBattleInfoScreenRequested;

bool32 CanOpenBattleInfoScreen(void);
void CB2_BattleInfoScreen(void);

#endif // GUARD_BATTLE_INFO_SCREEN_H
