#include "global.h"
#include "dex_variants.h"
#include "pokedex.h"
#include "pokemon.h"

// Hack: shared Pokédex numbers (see include/dex_variants.h).

struct DexVariant
{
    u16 species;
    const u8 *label; // Shown before the name on the info page.
};

// A Pokémon's place in this list is its bit in the save: only add to the end, and never remove or move one.
static const struct DexVariant sDexVariants[] =
{
    { SPECIES_LAPRAS,       COMPOUND_STRING("Kantonian") },
    { SPECIES_LAPRAS_HOENN, COMPOUND_STRING("Hoennian") },
};

#define DEX_VARIANT_NONE ARRAY_COUNT(sDexVariants)

STATIC_ASSERT(ARRAY_COUNT(sDexVariants) <= NUM_DEX_VARIANT_BYTES * 8, DexVariantsFitInTheSave);

static bool32 GetVariantBit(const u8 *bits, u32 id)
{
    return (bits[id / 8] >> (id % 8)) & 1;
}

static void SetVariantBit(u8 *bits, u32 id)
{
    bits[id / 8] |= 1 << (id % 8);
}

static void ClearVariantBit(u8 *bits, u32 id)
{
    bits[id / 8] &= ~(1 << (id % 8));
}

static bool32 VariantHasDexNum(u32 id, enum NationalDexOrder dexNum)
{
    return dexNum != NATIONAL_DEX_NONE && SpeciesToNationalPokedexNum(sDexVariants[id].species) == dexNum;
}

static bool32 IsOriginal(u32 id)
{
    return GET_BASE_SPECIES_ID(sDexVariants[id].species) == sDexVariants[id].species;
}

// Any other form of a listed Pokémon (a Gigantamax one, say) counts as the original.
static u32 GetVariantId(enum Species species)
{
    enum Species original = GET_BASE_SPECIES_ID(species);
    u32 originalId = DEX_VARIANT_NONE;

    for (u32 id = 0; id < ARRAY_COUNT(sDexVariants); id++)
    {
        if (sDexVariants[id].species == species)
            return id;
        if (sDexVariants[id].species == original)
            originalId = id;
    }
    return originalId;
}

// getCase is FLAG_GET_SEEN or FLAG_GET_CAUGHT.
static bool32 IsVariantRecorded(u32 id, u32 getCase)
{
    const u8 *bits = (getCase == FLAG_GET_SEEN) ? gSaveBlock2Ptr->pokedex.variantsSeen : gSaveBlock2Ptr->pokedex.variantsCaught;
    enum NationalDexOrder dexNum = SpeciesToNationalPokedexNum(sDexVariants[id].species);

    if (dexNum == NATIONAL_DEX_NONE || !GetSetPokedexFlag(dexNum, getCase))
        return FALSE;
    if (GetVariantBit(bits, id))
        return TRUE;

    // The number is marked but none of its Pokémon is: it's from before a variant
    // was added, when only the original had the number.
    if (!IsOriginal(id))
        return FALSE;
    for (u32 other = 0; other < ARRAY_COUNT(sDexVariants); other++)
    {
        if (VariantHasDexNum(other, dexNum) && GetVariantBit(bits, other))
            return FALSE;
    }
    return TRUE;
}

static void RecordVariant(u32 id, u32 setCase)
{
    u32 getCase = (setCase == FLAG_SET_SEEN) ? FLAG_GET_SEEN : FLAG_GET_CAUGHT;
    u8 *bits = (setCase == FLAG_SET_SEEN) ? gSaveBlock2Ptr->pokedex.variantsSeen : gSaveBlock2Ptr->pokedex.variantsCaught;
    u32 originalId = GetVariantId(GET_BASE_SPECIES_ID(sDexVariants[id].species));

    // Must be written down before another variant's bit is, see IsVariantRecorded.
    if (originalId != DEX_VARIANT_NONE && IsVariantRecorded(originalId, getCase))
        SetVariantBit(bits, originalId);
    SetVariantBit(bits, id);
    GetSetPokedexFlag(SpeciesToNationalPokedexNum(sDexVariants[id].species), setCase);
}

bool32 GetSetSpeciesPokedexFlag(enum Species species, u8 caseID)
{
    u32 id = GetVariantId(species);

    if (id == DEX_VARIANT_NONE)
        return GetSetPokedexFlag(SpeciesToNationalPokedexNum(species), caseID);

    switch (caseID)
    {
    case FLAG_GET_SEEN:
    case FLAG_GET_CAUGHT:
        return IsVariantRecorded(id, caseID);
    case FLAG_SET_CAUGHT:
        // The entry only shows Pokémon that were seen, and its page opens before the battle marks the foes as seen.
        RecordVariant(id, FLAG_SET_SEEN);
        RecordVariant(id, FLAG_SET_CAUGHT);
        break;
    case FLAG_SET_SEEN:
        RecordVariant(id, FLAG_SET_SEEN);
        break;
    }
    return FALSE;
}

// The next Pokémon after the given one that has the number and was seen, going round. Can be the same one.
static u32 GetNextSeenVariant(enum NationalDexOrder dexNum, u32 id)
{
    for (u32 i = 0; i < ARRAY_COUNT(sDexVariants); i++)
    {
        id = (id + 1) % ARRAY_COUNT(sDexVariants);
        if (VariantHasDexNum(id, dexNum) && IsVariantRecorded(id, FLAG_GET_SEEN))
            return id;
    }
    return DEX_VARIANT_NONE;
}

static u32 GetShownVariant(enum NationalDexOrder dexNum)
{
    for (u32 id = 0; id < ARRAY_COUNT(sDexVariants); id++)
    {
        if (VariantHasDexNum(id, dexNum) && GetVariantBit(gSaveBlock2Ptr->pokedex.variantsShown, id) && IsVariantRecorded(id, FLAG_GET_SEEN))
            return id;
    }
    return GetNextSeenVariant(dexNum, ARRAY_COUNT(sDexVariants) - 1);
}

enum Species GetShownDexSpecies(enum NationalDexOrder dexNum)
{
    u32 id = GetShownVariant(dexNum);

    if (id == DEX_VARIANT_NONE)
        return NationalPokedexNumToSpecies(dexNum);
    return sDexVariants[id].species;
}

void ShowDexVariant(enum Species species)
{
    u32 id = GetVariantId(species);

    if (id == DEX_VARIANT_NONE)
        return;
    for (u32 other = 0; other < ARRAY_COUNT(sDexVariants); other++)
    {
        if (VariantHasDexNum(other, SpeciesToNationalPokedexNum(species)))
            ClearVariantBit(gSaveBlock2Ptr->pokedex.variantsShown, other);
    }
    SetVariantBit(gSaveBlock2Ptr->pokedex.variantsShown, id);
}

// Returns whether there was another one to show.
bool32 ShowNextDexVariant(enum NationalDexOrder dexNum)
{
    if (!HasSeenSeveralDexVariants(dexNum))
        return FALSE;
    ShowDexVariant(sDexVariants[GetNextSeenVariant(dexNum, GetShownVariant(dexNum))].species);
    return TRUE;
}

bool32 HasSeenSeveralDexVariants(enum NationalDexOrder dexNum)
{
    u32 shown = GetShownVariant(dexNum);

    return shown != DEX_VARIANT_NONE && GetNextSeenVariant(dexNum, shown) != shown;
}

const u8 *GetDexVariantLabel(enum Species species)
{
    u32 id = GetVariantId(species);

    if (id == DEX_VARIANT_NONE)
        return NULL;
    // The original's label would give away that there's a variant to be found.
    if (IsOriginal(id) && !HasSeenSeveralDexVariants(SpeciesToNationalPokedexNum(species)))
        return NULL;
    return sDexVariants[id].label;
}

void ResetDexVariants(void)
{
    memset(gSaveBlock2Ptr->pokedex.variantsSeen, 0, sizeof(gSaveBlock2Ptr->pokedex.variantsSeen));
    memset(gSaveBlock2Ptr->pokedex.variantsCaught, 0, sizeof(gSaveBlock2Ptr->pokedex.variantsCaught));
    memset(gSaveBlock2Ptr->pokedex.variantsShown, 0, sizeof(gSaveBlock2Ptr->pokedex.variantsShown));
}

// For the debug menu.
void SetAllDexVariantFlags(void)
{
    for (u32 id = 0; id < ARRAY_COUNT(sDexVariants); id++)
        GetSetSpeciesPokedexFlag(sDexVariants[id].species, FLAG_SET_CAUGHT);
}
