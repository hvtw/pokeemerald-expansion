// Hack: the Incubator, a key item that holds one Egg outside the party and
// hatches it as the player walks. The Egg counts steps at the normal speed (a
// party Pokémon's Flame Body doesn't reach it); the heater upgrade
// (FLAG_INCUBATOR_HEATER) gives it Flame Body's boost instead.
#include "global.h"
#include "battle_pike.h"
#include "battle_pyramid.h"
#include "event_data.h"
#include "incubator.h"
#include "party_menu.h"
#include "pokemon.h"
#include "pokemon_storage_system.h"
#include "string_util.h"
#include "strings.h"

// The save block is declared before struct BoxPokemon, so the Egg is kept as raw words there.
STATIC_ASSERT(sizeof(gSaveBlock3Ptr->incubatorEgg) == sizeof(struct BoxPokemon), IncubatorEggIsABoxPokemon);

// With a full party, the last party Pokémon waits here while the Egg hatches in its slot.
static EWRAM_DATA struct Pokemon sDisplacedMon = {0};
static EWRAM_DATA bool8 sIsMonDisplaced = FALSE;
static EWRAM_DATA bool8 sIsEggHatching = FALSE;

static const u8 sText_ReadyButNoRoom[] = _("The Egg is ready to hatch, but there's\nno room in your party or the PC!");

static struct BoxPokemon *GetIncubatorEgg(void)
{
    return (struct BoxPokemon *)gSaveBlock3Ptr->incubatorEgg;
}

static bool32 IsPartyEgg(u32 slot)
{
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][slot];

    return GetMonData(mon, MON_DATA_SPECIES) != SPECIES_NONE
        && GetMonData(mon, MON_DATA_IS_EGG)
        && !GetMonData(mon, MON_DATA_SANITY_IS_BAD_EGG);
}

bool32 Incubator_HasEgg(void)
{
    return GetBoxMonData(GetIncubatorEgg(), MON_DATA_SANITY_HAS_SPECIES);
}

// Called whenever party Eggs lose an egg cycle. Returns TRUE when the Egg is
// ready to hatch, like a party Egg, one cycle after it ran out of them.
bool32 Incubator_CountEggCycle(void)
{
    u32 eggCycles, toSub;

    sIsEggHatching = FALSE;
    if (!Incubator_HasEgg())
        return FALSE;

    eggCycles = GetBoxMonData(GetIncubatorEgg(), MON_DATA_FRIENDSHIP);
    if (eggCycles == 0)
        return TRUE;

    toSub = FlagGet(FLAG_INCUBATOR_HEATER) ? 2 : 1;
    eggCycles -= min(toSub, eggCycles);
    SetBoxMonData(GetIncubatorEgg(), MON_DATA_FRIENDSHIP, &eggCycles);
    return FALSE;
}

static bool32 IsThereRoomToHatch(void)
{
    return CalculatePlayerPartyCount() < PARTY_SIZE || CheckFreePokemonStorageSpace();
}

// If the Egg can't hatch now it waits, and tries again every egg cycle.
bool32 Incubator_TryStartHatch(void)
{
    // The party there is a temporary one, so the hatched Pokémon would be lost.
    if (InBattlePike() || InBattlePyramid())
        return FALSE;
    if (!IsThereRoomToHatch())
        return FALSE;
    sIsEggHatching = TRUE;
    return TRUE;
}

// Whether the Egg that ShouldEggHatch just found is the Incubator's.
bool32 Incubator_IsEggHatching(void)
{
    return sIsEggHatching;
}

// Special: also puts the last Egg's party slot in VAR_0x8004.
u32 Incubator_CountPartyEggs(void)
{
    u32 count = 0;

    for (u32 i = 0; i < PARTY_SIZE; i++)
    {
        if (!IsPartyEgg(i))
            continue;
        gSpecialVar_0x8004 = i;
        count++;
    }
    return count;
}

// Special: moves the Egg in party slot VAR_0x8004 into the Incubator. FALSE if it isn't one.
bool32 Incubator_PutEggIn(void)
{
    struct Pokemon *mon;

    if (gSpecialVar_0x8004 >= PARTY_SIZE || !IsPartyEgg(gSpecialVar_0x8004) || Incubator_HasEgg())
        return FALSE;

    mon = &gParties[B_TRAINER_PLAYER][gSpecialVar_0x8004];
    CopyMon(GetIncubatorEgg(), &mon->box, sizeof(struct BoxPokemon));
    ZeroMonData(mon);
    CompactPartySlots();
    CalculatePlayerPartyCount();
    return TRUE;
}

// Special: moves the Egg into the party's first free slot, which goes in VAR_0x8004.
bool32 Incubator_TakeEggOut(void)
{
    u32 slot = CalculatePlayerPartyCount();

    if (slot >= PARTY_SIZE || !Incubator_HasEgg())
        return FALSE;

    BoxMonToMon(GetIncubatorEgg(), &gParties[B_TRAINER_PLAYER][slot]);
    ZeroBoxMonData(GetIncubatorEgg());
    CalculatePlayerPartyCount();
    gSpecialVar_0x8004 = slot;
    return TRUE;
}

// Special: puts how close the Egg is to hatching in gStringVar4, in the summary screen's words.
void Incubator_BufferEggState(void)
{
    u32 eggCycles = GetBoxMonData(GetIncubatorEgg(), MON_DATA_FRIENDSHIP);
    const u8 *text;

    if (eggCycles == 0 && !IsThereRoomToHatch())
        text = sText_ReadyButNoRoom;
    else if (eggCycles <= 5)
        text = gText_EggAboutToHatch;
    else if (eggCycles <= 10)
        text = gText_EggWillHatchSoon;
    else if (eggCycles <= 40)
        text = gText_EggWillTakeSomeTime;
    else
        text = gText_EggWillTakeALongTime;
    StringCopy(gStringVar4, text);
}

// Special: the hatching scene works on a party slot (VAR_0x8004), so the Egg goes to one.
void Incubator_PrepareHatch(void)
{
    sIsEggHatching = FALSE;
    sIsMonDisplaced = FALSE;
    if (CalculatePlayerPartyCount() == PARTY_SIZE)
    {
        struct Pokemon *lastMon = &gParties[B_TRAINER_PLAYER][PARTY_SIZE - 1];

        CopyMon(&sDisplacedMon, lastMon, sizeof(struct Pokemon));
        ZeroMonData(lastMon);
        sIsMonDisplaced = TRUE;
    }
    Incubator_TakeEggOut();
}

// Special: with a full party, sends the hatched Pokémon to the PC and puts the
// party back as it was. TRUE if it was sent (nickname in STR_VAR_1, box in STR_VAR_2).
bool32 Incubator_FinishHatch(void)
{
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][PARTY_SIZE - 1];

    if (!sIsMonDisplaced)
        return FALSE;

    sIsMonDisplaced = FALSE;
    GetMonNickname(mon, gStringVar1);
    CopyMonToPC(mon);
    StringCopy(gStringVar2, GetBoxNamePtr(gSpecialVar_MonBoxId));
    CopyMon(mon, &sDisplacedMon, sizeof(struct Pokemon));
    ZeroMonData(&sDisplacedMon);
    CalculatePlayerPartyCount();
    return TRUE;
}
