#ifndef GUARD_MUTATION_H
#define GUARD_MUTATION_H

// Hack: the Mutation ability (Deoxys, per the Pokémon Tracker). Deoxys enters battle in its
// Normal Forme and goes back to it when it switches out. Before it uses a move it changes Forme
// to match: Attack Forme for damaging moves, Defense Forme for status moves that target itself
// and Speed Forme for every other status move. The Formes are changed by Deoxys's form change
// tables (FORM_CHANGE_BATTLE_SWITCH_IN, _SWITCH_OUT, _BEFORE_MOVE_CATEGORY and
// _BEFORE_STATUS_MOVE); engine code calls into these with small "Hack: Mutation" hooks.

// Whether the status move `move` used by `battler` targets the user itself (Swords Dance,
// Protect, Reflect, a non-Ghost's Curse...).
bool32 IsStatusMoveTargetingUser(enum BattlerId battler, enum Move move);

#endif // GUARD_MUTATION_H
