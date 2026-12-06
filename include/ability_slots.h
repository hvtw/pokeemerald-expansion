#ifndef GUARD_ABILITY_SLOTS_H
#define GUARD_ABILITY_SLOTS_H

// Ability slots: a Pokémon has up to NUM_ABILITY_SLOTS abilities (slots I-III,
// the species' .abilities array) and every one of them is active at the same
// time. Empty slots are ABILITY_NONE. See src/ability_slots.c.

bool32 SpeciesHasAbility(enum Species species, enum Ability ability);
bool32 MonHasAbility(struct Pokemon *mon, enum Ability ability);
bool32 BoxMonHasAbility(struct BoxPokemon *boxMon, enum Ability ability);
bool32 MonHasAnyAbility(struct Pokemon *mon, const enum Ability *abilities);

#endif // GUARD_ABILITY_SLOTS_H
