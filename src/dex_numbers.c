#include "global.h"
#include "dex_numbers.h"
#include "string_util.h"
#include "strings.h"

static const u16 sDexNumbers[NATIONAL_DEX_COUNT + 1] =
{
#define DEX_NUMBER(name, number) [NATIONAL_DEX_##name] = number,
#include "data/pokemon/dex_numbers.h"
#undef DEX_NUMBER
};

static const u16 sDexNumberOrder[] =
{
#define DEX_NUMBER(name, number) NATIONAL_DEX_##name,
#include "data/pokemon/dex_numbers.h"
#undef DEX_NUMBER
};

STATIC_ASSERT(ARRAY_COUNT(sDexNumberOrder) == NATIONAL_DEX_COUNT, EveryNationalDexConstantIsInDexNumbers);

// The number the player sees, or 0 if the tracker has none for this Pokémon.
u32 GetDexNumber(enum NationalDexOrder dexNum)
{
    if (dexNum > NATIONAL_DEX_COUNT)
        return 0;
    return sDexNumbers[dexNum];
}

// The Pokémon at this place (from 0) of the National list. Those without a number come last.
enum NationalDexOrder GetDexNumberOrder(u32 position)
{
    if (position >= ARRAY_COUNT(sDexNumberOrder))
        return NATIONAL_DEX_NONE;
    return sDexNumberOrder[position];
}

// Writes a number as the Pokédex shows it, "???" if there's none. Returns the end of the text.
u8 *CopyDexNumberText(u8 *dst, u32 number)
{
    if (number == 0)
        return StringCopy(dst, gText_ThreeQuestionMarks);
    return ConvertIntToDecimalStringN(dst, number, STR_CONV_MODE_LEADING_ZEROS, DEX_NUMBER_DIGITS);
}
