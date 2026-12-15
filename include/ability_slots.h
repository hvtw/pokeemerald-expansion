#ifndef GUARD_ABILITY_SLOTS_H
#define GUARD_ABILITY_SLOTS_H

#include "constants/battle_util.h"

// Ability slots: a Pokémon has up to NUM_ABILITY_SLOTS abilities (slots I-III,
// the species' .abilities array) and every one of them is active at the same
// time. Empty slots are ABILITY_NONE. See src/ability_slots.c.

bool32 SpeciesHasAbility(enum Species species, enum Ability ability);
bool32 MonHasAbility(struct Pokemon *mon, enum Ability ability);
bool32 BoxMonHasAbility(struct BoxPokemon *boxMon, enum Ability ability);
bool32 MonHasAnyAbility(struct Pokemon *mon, const enum Ability *abilities);

// In battle. gBattleMons[battler].abilities[] holds the slots.
void SetBattlerAbilitiesFromSpecies(enum BattlerId battler, enum Species species);
void SetBattlerOnlyAbility(enum BattlerId battler, enum Ability ability);
enum Ability GetBattlerAbilityInSlot(enum BattlerId battler, u32 slot);
bool32 BattlerHasAbility(enum BattlerId battler, enum Ability ability);
bool32 BattlerHasAbilityIgnoreMoldBreaker(enum BattlerId battler, enum Ability ability);
bool32 BattlerHasAbilityNoAbilityShield(enum BattlerId battler, enum Ability ability);
bool32 BattlerHasAnyAbility(enum BattlerId battler, const enum Ability *abilities);

// Abilities changing during battle (Trace, Skill Swap, ...). Changing a slot
// marks it so the switchinabilities script command activates only the new
// ability, not the battler's other abilities a second time.
void SetBattlerAbilityInSlot(enum BattlerId battler, u32 slot, enum Ability ability);
void MarkBattlerAbilitySlotChanged(enum BattlerId battler, u32 slot);
// Which slot holds `ability` (ignoring suppression), or NUM_ABILITY_SLOTS if none.
u32 GetBattlerAbilitySlot(enum BattlerId battler, enum Ability ability);

// The ability an ability pop-up should name: the one that is activating
// (gLastUsedAbility) if the battler has it, otherwise its first ability.
enum Ability GetBattlerAbilityForPopUp(enum BattlerId battler);

// For the summary screen: if a Pokémon with this personality is on the
// player's side of the field in the current battle, copies its current
// abilities (e.g. what Trace copied) into `abilities` and returns TRUE.
bool32 GetMonAbilitiesInBattle(u32 personality, enum Ability *abilities);

// For code that was handed a single ability value for a battler (often a
// prediction by the AI): true if that value is `ability`, or if the battler
// really has `ability` in any slot.
#define HAS_ABILITY(battler, abilityValue, ability) ((abilityValue) == (ability) || BattlerHasAbility((battler), (ability)))

// For code that handles one ability value at a time (e.g. a switch over
// ability effects): loop slot from 0 to NUM_ABILITY_SLOTS - 1 and handle
// GetAbilityForSlot(battler, firstAbility, slot) each time. Slot I uses
// firstAbility, the value the caller already has (it may be a prediction or
// ABILITY_NONE if suppressed); the other slots use the battler's own abilities,
// skipping any that equal firstAbility.
enum Ability GetAbilityForSlot(enum BattlerId battler, enum Ability firstAbility, u32 slot);

// Triggered abilities: run AbilityBattleEffects for each of the battler's
// abilities, one slot per call, in slot order. Returns the effect of the slot
// that triggered; call again with the same caseID to continue with the next
// slot. Returns 0 once every slot has been tried. `filter` (ending in
// ABILITY_NONE) limits which abilities are tried; NULL tries them all.
u32 AbilityBattleEffectsEachSlot(enum AbilityEffect caseID, enum BattlerId battler, enum Move move, bool32 shouldAbilityTrigger, const enum Ability *filter);
void ResetAbilitySlotTriggers(enum BattlerId battler);

// Role Play and Skill Swap (see src/ability_slots.c). Each returns FALSE if the
// move fails, and otherwise fills in the slots and abilities it picked at random;
// the battle command then changes the slots.
struct AbilityCopy
{
    u8 userSlot;             // The user's slot that receives the ability.
    u8 targetSlot;           // Skill Swap: the target's slot that receives the user's ability.
    enum Ability userOld;    // What userSlot held (ABILITY_NONE if it was empty).
    enum Ability userNew;
    enum Ability targetOld;  // Skill Swap only.
    enum Ability targetNew;  // Skill Swap only.
};
// Without picking: the slots of `from` that Role Play (forSwap FALSE) or Skill Swap
// (TRUE) could pick to give to `to`, and the user's slot Role Play would fill.
u32 GetPickableAbilitySlots(enum BattlerId from, enum BattlerId to, bool32 forSwap, u8 *slots);
u32 GetRolePlayUserSlot(enum BattlerId user);
// Trace: whether `target` has an ability `user` could trace, and a random pick.
bool32 CanTraceAbilityFrom(enum BattlerId user, enum BattlerId target);
enum Ability PickTraceAbility(enum BattlerId user, enum BattlerId target);
bool32 TryPickRolePlayAbility(enum BattlerId user, enum BattlerId target, struct AbilityCopy *copy);
bool32 TryPickSkillSwapAbilities(enum BattlerId user, enum BattlerId target, struct AbilityCopy *copy);

// The trainer AI. A battler's abilities come from its species and are all
// active, so the AI knows all of them, not just one it has seen or guessed.
// gAiLogicData->abilities[battler] holds slot I (or an ability the AI is
// assuming for a calculation); these also check the battler's other slots.
bool32 AI_BattlerHasAbility(enum BattlerId battler, enum Ability ability);
// The ability in each slot, as the AI sees it: like GetAbilityForSlot with
// gAiLogicData->abilities[battler] as slot I. Loop slot over NUM_ABILITY_SLOTS.
enum Ability AI_GetBattlerAbilityInSlot(enum BattlerId battler, u32 slot);
bool32 AI_BattlerHasAnyAbility(enum BattlerId battler, const enum Ability *abilities);
// True if `check` is true for any of the battler's abilities (as the AI sees them).
bool32 AI_AnyBattlerAbility(enum BattlerId battler, bool32 (*check)(enum Ability ability));
// The sum of the AI ratings of the battler's abilities (how much they're worth having).
s32 AI_GetBattlerAbilitiesRating(enum BattlerId battler);

#endif // GUARD_ABILITY_SLOTS_H
