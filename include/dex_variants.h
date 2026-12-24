#ifndef GUARD_DEX_VARIANTS_H
#define GUARD_DEX_VARIANTS_H

#include "constants/pokedex.h"
#include "constants/species.h"

// Hack: shared Pokédex numbers. A regional variant (Hoennian Lapras) has the
// number of its original, and the Pokédex keeps one entry for the two, but each
// is seen and caught on its own. The entry shows one of them at a time; SELECT
// on its info page switches between those the player has seen.
// To add a variant: give it the original's natDexNum and formSpeciesIdTable, and
// add it (and the original, if it's new there) to sDexVariants in src/dex_variants.c.

// Like GetSetPokedexFlag, for one Pokémon instead of its number. The number's own
// flags are set along with it, so counts and completion go by number as before.
bool32 GetSetSpeciesPokedexFlag(enum Species species, u8 caseID);

// The Pokémon that the number's entry shows.
enum Species GetShownDexSpecies(enum NationalDexOrder dexNum);
void ShowDexVariant(enum Species species);
bool32 ShowNextDexVariant(enum NationalDexOrder dexNum);
bool32 HasSeenSeveralDexVariants(enum NationalDexOrder dexNum);

// "Hoennian", or NULL for a Pokémon that has no need of a label.
const u8 *GetDexVariantLabel(enum Species species);

void ResetDexVariants(void);
void SetAllDexVariantFlags(void);

#endif // GUARD_DEX_VARIANTS_H
