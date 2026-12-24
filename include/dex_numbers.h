#ifndef GUARD_DEX_NUMBERS_H
#define GUARD_DEX_NUMBERS_H

#include "constants/pokedex.h"

// Hack: the National Pokédex numbers the player sees are the Pokémon Tracker's (src/data/pokemon/dex_numbers.h).
// The NATIONAL_DEX_ constants keep their values: they're a Pokémon's place in the save's seen and caught flags, so
// changing them would mix up existing saves. Use these functions wherever a number is shown or put in order.

#define DEX_NUMBER_DIGITS 3

u32 GetDexNumber(enum NationalDexOrder dexNum);
enum NationalDexOrder GetDexNumberOrder(u32 position);
u8 *CopyDexNumberText(u8 *dst, u32 number);

#endif // GUARD_DEX_NUMBERS_H
