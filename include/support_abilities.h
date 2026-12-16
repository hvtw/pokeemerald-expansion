#ifndef GUARD_SUPPORT_ABILITIES_H
#define GUARD_SUPPORT_ABILITIES_H

// Hack: support abilities (per the Pokémon Tracker), which work like Commander. In a double battle,
// a Pokémon with one of them that's next to the right ally stops battling and hides (it can't be hit
// and doesn't act) to make that ally stronger, until the ally faints:
// - Director (Illumise): ally Volbeat gets +1 Attack, Defense, Sp. Atk, Sp. Def and Speed. Unlike the
//   others, Volbeat can still switch out, which also ends it.
// - Side-Mounting (Remoraid): ally Mantine gets +1 Sp. Atk, Water moves x1.5, and Sharpshooter and
//   Sniper (in its empty ability slots).
// - Reef Refuge (Luvdisc): ally Corsola gets +2 Defense and Sp. Def, Water moves x1.5, and heals 1/16
//   of its max HP at the end of each turn. The tracker's partner is Polypolony, which isn't in the
//   game; Corsola stands in for it (and has Polypolony's stats).
// Engine code calls into these with small "Hack: support abilities" hooks; the hiding itself is
// Commander's (STATE_COMMANDER and commanderSpecies).

// The ally species a support ability works with, or SPECIES_NONE if `ability` isn't one.
enum Species GetSupportAbilityPartner(enum Ability ability);
// ABILITYEFFECT_DEPENDS_ON_ALLY: starts supporting the ally if it can. Returns TRUE if it did.
bool32 TryActivateSupportAbility(enum BattlerId battler, enum Ability ability);
// The support ability of the hidden ally supporting `battler`, or ABILITY_NONE.
enum Ability GetSupportingAbility(enum BattlerId battler);
// Move power multiplier for a move of `moveType` used by `battlerAtk`.
uq4_12_t GetSupportAbilityPowerModifier(enum BattlerId battlerAtk, enum Type moveType);
// Whether a supported battler can still choose to switch out (Director's Volbeat can).
bool32 CanSupportedBattlerSwitch(enum BattlerId battler);
// When a supported Pokémon faints or switches out, the Pokémon supporting it comes back out.
void EndSupportOnLeave(enum BattlerId battler);

#endif // GUARD_SUPPORT_ABILITIES_H
