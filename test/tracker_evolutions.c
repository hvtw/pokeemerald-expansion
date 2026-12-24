#include "global.h"
#include "test/test.h"
#include "pokemon.h"
#include "evolution_scene.h"
#include "ev_rules.h"
#include "party_menu.h"
#include "ability_slots.h"
#include "mp.h"
#include "rtc.h"
#include "daycare.h"
#include "pokedex.h"

// Hack: evolution methods that follow the Pokémon Tracker.

// The same threshold src/pokemon.c uses for its evolutions.
#define FRIENDSHIP_EVO_THRESHOLD ((P_FRIENDSHIP_EVO_THRESHOLD >= GEN_8) ? 160 : 220)

static enum Species EvoTarget(struct Pokemon *mon, enum EvolutionMode mode, enum Item item)
{
    return GetEvolutionTargetSpecies(mon, mode, item, NULL, NULL, CHECK_EVO);
}

TEST("Tracker evolutions: item evolutions can need a minimum level")
{
    u32 level;
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    PARAMETRIZE { level = 19; }
    PARAMETRIZE { level = 20; }
    ZeroPlayerPartyMons();
    CreateMon(mon, SPECIES_PIKACHU, level, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(EvoTarget(mon, EVO_MODE_ITEM_USE, ITEM_THUNDER_STONE), level >= 20 ? SPECIES_RAICHU : SPECIES_NONE);
}

TEST("Tracker evolutions: Machoke evolves with maxed Attack EVs")
{
    u32 evs;
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    PARAMETRIZE { evs = MAX_PER_STAT_EVS - 1; }
    PARAMETRIZE { evs = MAX_PER_STAT_EVS; }
    ZeroPlayerPartyMons();
    CreateMon(mon, SPECIES_MACHOKE, 40, 0, OTID_STRUCT_PLAYER_ID);
    SetMonEV(mon, STAT_ATK, evs);
    EXPECT_EQ(EvoTarget(mon, EVO_MODE_NORMAL, ITEM_NONE), evs >= MAX_PER_STAT_EVS ? SPECIES_MACHAMP : SPECIES_NONE);
}

TEST("Tracker evolutions: Slowpoke becomes Slowbro or Slowking depending on Shellder's party slot")
{
    enum Species expected;
    u32 slowpokeSlot, shellderSlot;
    PARAMETRIZE { slowpokeSlot = 0; shellderSlot = 1; expected = SPECIES_SLOWBRO; }
    PARAMETRIZE { slowpokeSlot = 1; shellderSlot = 0; expected = SPECIES_SLOWKING; }
    PARAMETRIZE { slowpokeSlot = 0; shellderSlot = 2; expected = SPECIES_NONE; }
    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][slowpokeSlot], SPECIES_SLOWPOKE, 30, 0, OTID_STRUCT_PLAYER_ID);
    CreateMon(&gParties[B_TRAINER_PLAYER][shellderSlot], SPECIES_SHELLDER, 30, 0, OTID_STRUCT_PLAYER_ID);
    if (shellderSlot == 2)
        CreateMon(&gParties[B_TRAINER_PLAYER][1], SPECIES_WOBBUFFET, 30, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(EvoTarget(&gParties[B_TRAINER_PLAYER][slowpokeSlot], EVO_MODE_NORMAL, ITEM_NONE), expected);
}

TEST("Tracker evolutions: Kirlia becomes Gardevoir or Gallade by comparing Sp. Atk and Attack")
{
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    u32 atkEvs, spAtkEvs;
    enum Species expected;
    PARAMETRIZE { atkEvs = 0; spAtkEvs = 252; expected = SPECIES_GARDEVOIR; }
    PARAMETRIZE { atkEvs = 252; spAtkEvs = 0; expected = SPECIES_GALLADE; }
    ZeroPlayerPartyMons();
    CreateMon(mon, SPECIES_KIRLIA, 34, 0, OTID_STRUCT_PLAYER_ID);
    SetMonData(mon, MON_DATA_ATK_EV, &atkEvs);
    SetMonData(mon, MON_DATA_SPATK_EV, &spAtkEvs);
    CalculateMonStats(mon);
    EXPECT_EQ(EvoTarget(mon, EVO_MODE_NORMAL, ITEM_NONE), expected);
}

TEST("Tracker evolutions: Magikarp evolves after learning Waterfall")
{
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    bool32 knowsWaterfall;
    enum Move move = MOVE_WATERFALL;
    PARAMETRIZE { knowsWaterfall = FALSE; }
    PARAMETRIZE { knowsWaterfall = TRUE; }
    ZeroPlayerPartyMons();
    CreateMon(mon, SPECIES_MAGIKARP, 30, 0, OTID_STRUCT_PLAYER_ID);
    if (knowsWaterfall)
        SetMonData(mon, MON_DATA_MOVE1, &move);
    EXPECT_EQ(EvoTarget(mon, EVO_MODE_NORMAL, ITEM_NONE), knowsWaterfall ? SPECIES_GYARADOS : SPECIES_NONE);
}

TEST("Tracker evolutions: Gloom no longer evolves with a Sun Stone, Oddish does")
{
    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_GLOOM, 30, 0, OTID_STRUCT_PLAYER_ID);
    CreateMon(&gParties[B_TRAINER_PLAYER][1], SPECIES_ODDISH, 10, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(EvoTarget(&gParties[B_TRAINER_PLAYER][0], EVO_MODE_ITEM_USE, ITEM_SUN_STONE), SPECIES_NONE);
    EXPECT_EQ(EvoTarget(&gParties[B_TRAINER_PLAYER][1], EVO_MODE_ITEM_USE, ITEM_SUN_STONE), SPECIES_BELLOSSOM);
}

TEST("Tracker evolutions: Diglett evolves only with two more Diglett at Lv. 20+")
{
    u32 partnerLevel, partners;
    PARAMETRIZE { partners = 1; partnerLevel = 20; }
    PARAMETRIZE { partners = 2; partnerLevel = 19; }
    PARAMETRIZE { partners = 2; partnerLevel = 20; }
    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_DIGLETT, 20, 0, OTID_STRUCT_PLAYER_ID);
    for (u32 i = 0; i < partners; i++)
        CreateMon(&gParties[B_TRAINER_PLAYER][1 + i], SPECIES_DIGLETT, partnerLevel, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(EvoTarget(&gParties[B_TRAINER_PLAYER][0], EVO_MODE_NORMAL, ITEM_NONE),
              (partners == 2 && partnerLevel >= 20) ? SPECIES_DUGTRIO : SPECIES_NONE);
}

TEST("Tracker evolutions: merging Magnemite leave the party and mix their moves")
{
    enum Species species = SPECIES_MAGNETON;
    enum Move moves[] = { MOVE_THUNDER_SHOCK, MOVE_SUPERSONIC, MOVE_SONIC_BOOM };
    ZeroPlayerPartyMons();
    for (u32 i = 0; i < 3; i++)
    {
        CreateMon(&gParties[B_TRAINER_PLAYER][i], SPECIES_MAGNEMITE, 20, 0, OTID_STRUCT_PLAYER_ID);
        for (u32 j = 0; j < MAX_MON_MOVES; j++)
        {
            enum Move move = j == 0 ? moves[i] : MOVE_NONE;
            SetMonData(&gParties[B_TRAINER_PLAYER][i], MON_DATA_MOVE1 + j, &move);
        }
    }
    CreateMon(&gParties[B_TRAINER_PLAYER][3], SPECIES_WOBBUFFET, 20, 0, OTID_STRUCT_PLAYER_ID);
    CalculatePlayerPartyCount();
    // The evolution scene has already turned the first one into Magneton.
    SetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_SPECIES, &species);
    MergeEvolutionPartners(SPECIES_MAGNEMITE, SPECIES_MAGNETON, &gParties[B_TRAINER_PLAYER][0]);
    EXPECT_EQ(gPartiesCount[B_TRAINER_PLAYER], 2);
    EXPECT_EQ(GetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_SPECIES), SPECIES_MAGNETON);
    EXPECT_EQ(GetMonData(&gParties[B_TRAINER_PLAYER][1], MON_DATA_SPECIES), SPECIES_WOBBUFFET);
    // All three different moves end up on Magneton (there's room for four).
    for (u32 i = 0; i < 3; i++)
        EXPECT(MonKnowsMove(&gParties[B_TRAINER_PLAYER][0], moves[i]));
}

TEST("Tracker evolutions: a merged Magneton is shiny if any merging Magnemite is")
{
    enum Species species = SPECIES_MAGNETON;
    u32 shinySlot, isShiny = TRUE;
    PARAMETRIZE { shinySlot = 0; }
    PARAMETRIZE { shinySlot = 1; }
    PARAMETRIZE { shinySlot = 2; }
    ZeroPlayerPartyMons();
    for (u32 i = 0; i < 3; i++)
    {
        u32 shiny = (i == shinySlot);
        CreateMon(&gParties[B_TRAINER_PLAYER][i], SPECIES_MAGNEMITE, 20, 0, OTID_STRUCT_PLAYER_ID);
        SetMonData(&gParties[B_TRAINER_PLAYER][i], MON_DATA_IS_SHINY, &shiny);
    }
    CalculatePlayerPartyCount();
    SetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_SPECIES, &species);
    MergeEvolutionPartners(SPECIES_MAGNEMITE, SPECIES_MAGNETON, &gParties[B_TRAINER_PLAYER][0]);
    EXPECT_EQ(GetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_IS_SHINY), isShiny);
}

TEST("Tracker evolutions: Kirlia with equal Sp. Atk and Attack evolves by gender")
{
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    u32 personality, stat;
    enum Species expected;
    PARAMETRIZE { personality = 0xFF; expected = SPECIES_GALLADE; }   // Male.
    PARAMETRIZE { personality = 0x00; expected = SPECIES_GARDEVOIR; } // Female.
    ZeroPlayerPartyMons();
    CreateMon(mon, SPECIES_KIRLIA, 34, personality, OTID_STRUCT_PLAYER_ID);
    stat = GetMonData(mon, MON_DATA_ATK);
    SetMonData(mon, MON_DATA_SPATK, &stat);
    EXPECT_EQ(GetMonGender(mon), expected == SPECIES_GALLADE ? MON_MALE : MON_FEMALE);
    EXPECT_EQ(EvoTarget(mon, EVO_MODE_NORMAL, ITEM_NONE), expected);
}

TEST("Tracker evolutions: Golduck (the yellow duck) evolves into Psyduck at Lv. 30")
{
    u32 level;
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    PARAMETRIZE { level = 29; }
    PARAMETRIZE { level = 30; }
    ZeroPlayerPartyMons();
    CreateMon(mon, SPECIES_GOLDUCK, level, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(EvoTarget(mon, EVO_MODE_NORMAL, ITEM_NONE), level >= 30 ? SPECIES_PSYDUCK : SPECIES_NONE);
    EXPECT_EQ(SpeciesToNationalPokedexNum(SPECIES_GOLDUCK), NATIONAL_DEX_PSYDUCK);
    EXPECT(MonHasAbility(mon, ABILITY_HEADACHE));
}

TEST("Tracker evolutions: Psyduck (the blue duck) doesn't evolve")
{
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    ZeroPlayerPartyMons();
    CreateMon(mon, SPECIES_PSYDUCK, 100, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(EvoTarget(mon, EVO_MODE_NORMAL, ITEM_NONE), SPECIES_NONE);
    EXPECT(MonHasAbility(mon, ABILITY_SWIFT_SWIM));
    EXPECT(MonHasAbility(mon, ABILITY_DRIZZLE));
}

TEST("Tracker evolutions: Shroomish evolves into Breloom at Lv. 25")
{
    u32 level;
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    PARAMETRIZE { level = 24; }
    PARAMETRIZE { level = 25; }
    ZeroPlayerPartyMons();
    CreateMon(mon, SPECIES_SHROOMISH, level, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(EvoTarget(mon, EVO_MODE_NORMAL, ITEM_NONE), level >= 25 ? SPECIES_BRELOOM : SPECIES_NONE);
}

TEST("Tracker evolutions: Persian evolves into Empurror at Lv. 40, only at night")
{
    u32 level, hour;
    enum Species expected;
    struct Time offset = gSaveBlock2Ptr->localTimeOffset;
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    PARAMETRIZE { level = 39; hour = 23; expected = SPECIES_NONE; }
    PARAMETRIZE { level = 40; hour = 12; expected = SPECIES_NONE; }
    PARAMETRIZE { level = 40; hour = 23; expected = SPECIES_EMPURROR; }
    ZeroPlayerPartyMons();
    CreateMon(mon, SPECIES_PERSIAN, level, 0, OTID_STRUCT_PLAYER_ID);
    RtcInitLocalTimeOffset(hour, 0);
    EXPECT_EQ(EvoTarget(mon, EVO_MODE_NORMAL, ITEM_NONE), expected);
    gSaveBlock2Ptr->localTimeOffset = offset;
}

TEST("Tracker evolutions: Empurror has the tracker's abilities and a fully evolved Pokémon's MP")
{
    EXPECT(SpeciesHasAbility(SPECIES_EMPURROR, ABILITY_UNNERVE));
    EXPECT(SpeciesHasAbility(SPECIES_EMPURROR, ABILITY_WICKED_POWER));
    EXPECT_EQ(GetMaxMP(SPECIES_MEOWTH, 10, 0), 100);
    EXPECT_EQ(GetMaxMP(SPECIES_PERSIAN, 10, 0), 150);
    EXPECT_EQ(GetMaxMP(SPECIES_EMPURROR, 10, 0), 200);
}

TEST("Tracker species: the male Kangaskhan is his own species with the tracker's abilities")
{
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    CreateMon(mon, SPECIES_KANGASKHAN_M, 10, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(GetMonGender(mon), MON_MALE);
    EXPECT(SpeciesHasAbility(SPECIES_KANGASKHAN_M, ABILITY_INTIMIDATE));
    EXPECT(SpeciesHasAbility(SPECIES_KANGASKHAN_M, ABILITY_INNER_FOCUS));
    EXPECT(!SpeciesHasAbility(SPECIES_KANGASKHAN_M, ABILITY_UNNERVE));
    EXPECT_EQ(GetMaxMP(SPECIES_KANGASKHAN_M, 10, 0), 200);
    EXPECT_EQ(SpeciesToNationalPokedexNum(SPECIES_KANGASKHAN_M), NATIONAL_DEX_KANGASKHAN);
    EXPECT_EQ(NationalPokedexNumToSpecies(NATIONAL_DEX_KANGASKHAN), SPECIES_KANGASKHAN);
}

TEST("Tracker evolutions: Farfetch'd evolves into Mallar'kee at Lv. 34")
{
    u32 level;
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    PARAMETRIZE { level = 33; }
    PARAMETRIZE { level = 34; }
    ZeroPlayerPartyMons();
    CreateMon(mon, SPECIES_FARFETCHD, level, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(EvoTarget(mon, EVO_MODE_NORMAL, ITEM_NONE), level >= 34 ? SPECIES_MALLARKEE : SPECIES_NONE);
}

TEST("Tracker evolutions: Mallar'kee has the tracker's abilities and a fully evolved Pokémon's MP")
{
    EXPECT(SpeciesHasAbility(SPECIES_MALLARKEE, ABILITY_HYPER_CUTTER));
    EXPECT(SpeciesHasAbility(SPECIES_MALLARKEE, ABILITY_DEFIANT));
    EXPECT_EQ(GetMaxMP(SPECIES_FARFETCHD, 10, 0), 150);
    EXPECT_EQ(GetMaxMP(SPECIES_MALLARKEE, 10, 0), 200);
}

TEST("Tracker evolutions: Shellder evolves into Shellix with a Slowpoke Tail and into Cloyster with a Water Stone")
{
    enum Item item;
    enum Species target;
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    PARAMETRIZE { item = ITEM_SLOWPOKE_TAIL; target = SPECIES_SHELLIX; }
    PARAMETRIZE { item = ITEM_WATER_STONE; target = SPECIES_CLOYSTER; }
    PARAMETRIZE { item = ITEM_MOON_STONE; target = SPECIES_NONE; }
    ZeroPlayerPartyMons();
    CreateMon(mon, SPECIES_SHELLDER, 20, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(EvoTarget(mon, EVO_MODE_ITEM_USE, item), target);
}

TEST("Tracker evolutions: Shellix has the tracker's types, abilities and a fully evolved Pokémon's MP")
{
    EXPECT_EQ(GetSpeciesType(SPECIES_SHELLIX, 0), TYPE_ROCK);
    EXPECT_EQ(GetSpeciesType(SPECIES_SHELLIX, 1), TYPE_POISON);
    EXPECT(SpeciesHasAbility(SPECIES_SHELLIX, ABILITY_SHELL_ARMOR));
    EXPECT(SpeciesHasAbility(SPECIES_SHELLIX, ABILITY_OVERCOAT));
    EXPECT(SpeciesHasAbility(SPECIES_SHELLIX, ABILITY_ROUGH_SKIN));
    EXPECT_EQ(GetMaxMP(SPECIES_SHELLDER, 10, 0), 150);
    EXPECT_EQ(GetMaxMP(SPECIES_SHELLIX, 10, 0), 200);
}

TEST("Tracker evolutions: Corsola evolves at Lv. 20 only with another Lv. 20 Corsola in the party")
{
    enum Species partner;
    u32 level, partnerLevel;
    enum Species target;
    PARAMETRIZE { level = 20; partner = SPECIES_CORSOLA; partnerLevel = 20; target = SPECIES_POLYPOLONY; }
    PARAMETRIZE { level = 20; partner = SPECIES_CORSOLA; partnerLevel = 19; target = SPECIES_NONE; }
    PARAMETRIZE { level = 19; partner = SPECIES_CORSOLA; partnerLevel = 20; target = SPECIES_NONE; }
    PARAMETRIZE { level = 20; partner = SPECIES_WOBBUFFET; partnerLevel = 20; target = SPECIES_NONE; }
    ZeroPlayerPartyMons();
    CreateMon(&gParties[B_TRAINER_PLAYER][0], SPECIES_CORSOLA, level, 0, OTID_STRUCT_PLAYER_ID);
    CreateMon(&gParties[B_TRAINER_PLAYER][1], partner, partnerLevel, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(EvoTarget(&gParties[B_TRAINER_PLAYER][0], EVO_MODE_NORMAL, ITEM_NONE), target);
}

TEST("Tracker evolutions: merging Corsola takes one partner and leaves a third Corsola in the party")
{
    enum Species species = SPECIES_POLYPOLONY;
    enum Move moves[] = { MOVE_WATER_GUN, MOVE_RECOVER, MOVE_FLAIL };
    ZeroPlayerPartyMons();
    for (u32 i = 0; i < 3; i++)
    {
        CreateMon(&gParties[B_TRAINER_PLAYER][i], SPECIES_CORSOLA, 20, 0, OTID_STRUCT_PLAYER_ID);
        for (u32 j = 0; j < MAX_MON_MOVES; j++)
        {
            enum Move move = j == 0 ? moves[i] : MOVE_NONE;
            SetMonData(&gParties[B_TRAINER_PLAYER][i], MON_DATA_MOVE1 + j, &move);
        }
    }
    CalculatePlayerPartyCount();
    // The evolution scene has already turned the first one into Polypolony.
    SetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_SPECIES, &species);
    MergeEvolutionPartners(SPECIES_CORSOLA, SPECIES_POLYPOLONY, &gParties[B_TRAINER_PLAYER][0]);
    EXPECT_EQ(gPartiesCount[B_TRAINER_PLAYER], 2);
    EXPECT_EQ(GetMonData(&gParties[B_TRAINER_PLAYER][0], MON_DATA_SPECIES), SPECIES_POLYPOLONY);
    EXPECT_EQ(GetMonData(&gParties[B_TRAINER_PLAYER][1], MON_DATA_SPECIES), SPECIES_CORSOLA);
    EXPECT(MonKnowsMove(&gParties[B_TRAINER_PLAYER][0], moves[0]));
    EXPECT(MonKnowsMove(&gParties[B_TRAINER_PLAYER][0], moves[1]));
    EXPECT(!MonKnowsMove(&gParties[B_TRAINER_PLAYER][0], moves[2]));
    EXPECT(MonKnowsMove(&gParties[B_TRAINER_PLAYER][1], moves[2]));
}

TEST("Tracker evolutions: Corsola and Polypolony have the tracker's stats, abilities and MP")
{
    enum Species species;
    u32 hp, atk, def, spAtk, spDef, speed, maxMP;
    PARAMETRIZE { species = SPECIES_CORSOLA; hp = 65; atk = 55; def = 95; spAtk = 65; spDef = 95; speed = 30; maxMP = 150; }
    PARAMETRIZE { species = SPECIES_POLYPOLONY; hp = 80; atk = 70; def = 125; spAtk = 80; spDef = 125; speed = 20; maxMP = 200; }
    EXPECT_EQ(GetSpeciesBaseHP(species), hp);
    EXPECT_EQ(GetSpeciesBaseAttack(species), atk);
    EXPECT_EQ(GetSpeciesBaseDefense(species), def);
    EXPECT_EQ(GetSpeciesBaseSpAttack(species), spAtk);
    EXPECT_EQ(GetSpeciesBaseSpDefense(species), spDef);
    EXPECT_EQ(GetSpeciesBaseSpeed(species), speed);
    EXPECT_EQ(GetSpeciesType(species, 0), TYPE_WATER);
    EXPECT_EQ(GetSpeciesType(species, 1), TYPE_ROCK);
    EXPECT(SpeciesHasAbility(species, ABILITY_ROUGH_SKIN));
    EXPECT(SpeciesHasAbility(species, ABILITY_NATURAL_CURE));
    EXPECT_EQ(GetMaxMP(species, 10, 0), maxMP);
}

TEST("Tracker species: Pengpin has the tracker's stats, types and abilities")
{
    EXPECT_EQ(GetSpeciesBaseHP(SPECIES_PENGPIN), 40);
    EXPECT_EQ(GetSpeciesBaseAttack(SPECIES_PENGPIN), 45);
    EXPECT_EQ(GetSpeciesBaseDefense(SPECIES_PENGPIN), 35);
    EXPECT_EQ(GetSpeciesBaseSpAttack(SPECIES_PENGPIN), 30);
    EXPECT_EQ(GetSpeciesBaseSpDefense(SPECIES_PENGPIN), 35);
    EXPECT_EQ(GetSpeciesBaseSpeed(SPECIES_PENGPIN), 80);
    EXPECT_EQ(GetSpeciesType(SPECIES_PENGPIN, 0), TYPE_ICE);
    EXPECT_EQ(GetSpeciesType(SPECIES_PENGPIN, 1), TYPE_NORMAL);
    EXPECT(SpeciesHasAbility(SPECIES_PENGPIN, ABILITY_WOBBLE));
    EXPECT(SpeciesHasAbility(SPECIES_PENGPIN, ABILITY_SWIFT_SWIM));
    EXPECT(SpeciesHasAbility(SPECIES_PENGPIN, ABILITY_ICE_BODY));
}

TEST("Tracker species: Pengpott has the tracker's stats, types and abilities")
{
    EXPECT_EQ(GetSpeciesBaseHP(SPECIES_PENGPOTT), 100);
    EXPECT_EQ(GetSpeciesBaseAttack(SPECIES_PENGPOTT), 110);
    EXPECT_EQ(GetSpeciesBaseDefense(SPECIES_PENGPOTT), 95);
    EXPECT_EQ(GetSpeciesBaseSpAttack(SPECIES_PENGPOTT), 60);
    EXPECT_EQ(GetSpeciesBaseSpDefense(SPECIES_PENGPOTT), 85);
    EXPECT_EQ(GetSpeciesBaseSpeed(SPECIES_PENGPOTT), 50);
    EXPECT_EQ(GetSpeciesType(SPECIES_PENGPOTT, 0), TYPE_ICE);
    EXPECT_EQ(GetSpeciesType(SPECIES_PENGPOTT, 1), TYPE_NORMAL);
    EXPECT(SpeciesHasAbility(SPECIES_PENGPOTT, ABILITY_STRONG_JAW));
    EXPECT(SpeciesHasAbility(SPECIES_PENGPOTT, ABILITY_ICE_BODY));
}

TEST("Tracker evolutions: Pengpin becomes Pengpott at level 33")
{
    u32 level;
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    PARAMETRIZE { level = 32; }
    PARAMETRIZE { level = 33; }
    ZeroPlayerPartyMons();
    CreateMon(mon, SPECIES_PENGPIN, level, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(EvoTarget(mon, EVO_MODE_NORMAL, ITEM_NONE), level >= 33 ? SPECIES_PENGPOTT : SPECIES_NONE);
}

TEST("Tracker species: Slycer has the tracker's stats, type, ability and egg group")
{
    EXPECT_EQ(GetSpeciesBaseHP(SPECIES_SLYCER), 40);
    EXPECT_EQ(GetSpeciesBaseAttack(SPECIES_SLYCER), 60);
    EXPECT_EQ(GetSpeciesBaseDefense(SPECIES_SLYCER), 40);
    EXPECT_EQ(GetSpeciesBaseSpAttack(SPECIES_SLYCER), 30);
    EXPECT_EQ(GetSpeciesBaseSpDefense(SPECIES_SLYCER), 40);
    EXPECT_EQ(GetSpeciesBaseSpeed(SPECIES_SLYCER), 60);
    EXPECT_EQ(GetSpeciesType(SPECIES_SLYCER, 0), TYPE_BUG);
    EXPECT_EQ(GetSpeciesType(SPECIES_SLYCER, 1), TYPE_BUG);
    EXPECT(SpeciesHasAbility(SPECIES_SLYCER, ABILITY_HUSTLE));
    EXPECT_EQ(gSpeciesInfo[SPECIES_SLYCER].eggGroups[0], EGG_GROUP_NO_EGGS_DISCOVERED);
    EXPECT_EQ(GetMaxMP(SPECIES_SLYCER, 10, 0), 150);
    EXPECT_EQ(GetMaxMP(SPECIES_SCYTHER, 10, 0), 200);
}

TEST("Tracker evolutions: Slycer becomes Scyther once it knows Double Team")
{
    enum Move move;
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    PARAMETRIZE { move = MOVE_SCRATCH; }
    PARAMETRIZE { move = MOVE_DOUBLE_TEAM; }
    ZeroPlayerPartyMons();
    CreateMon(mon, SPECIES_SLYCER, 20, 0, OTID_STRUCT_PLAYER_ID);
    SetMonData(mon, MON_DATA_MOVE1, &move);
    EXPECT_EQ(EvoTarget(mon, EVO_MODE_NORMAL, ITEM_NONE), move == MOVE_DOUBLE_TEAM ? SPECIES_SCYTHER : SPECIES_NONE);
}

TEST("Tracker evolutions: Scizor and Kleavor evolve from Slycer, not Scyther")
{
    enum Species species, target;
    enum Item item;
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    PARAMETRIZE { species = SPECIES_SLYCER; item = ITEM_METAL_COAT; target = SPECIES_SCIZOR; }
    PARAMETRIZE { species = SPECIES_SLYCER; item = ITEM_BLACK_AUGURITE; target = SPECIES_KLEAVOR; }
    PARAMETRIZE { species = SPECIES_SCYTHER; item = ITEM_METAL_COAT; target = SPECIES_NONE; }
    PARAMETRIZE { species = SPECIES_SCYTHER; item = ITEM_BLACK_AUGURITE; target = SPECIES_NONE; }
    ZeroPlayerPartyMons();
    CreateMon(mon, species, 20, 0, OTID_STRUCT_PLAYER_ID);
    EXPECT_EQ(EvoTarget(mon, EVO_MODE_ITEM_USE, item), target);
}

TEST("Tracker species: Scyther, Scizor and Kleavor Eggs hatch into Slycer")
{
    enum Species species;
    PARAMETRIZE { species = SPECIES_SCYTHER; }
    PARAMETRIZE { species = SPECIES_SCIZOR; }
    PARAMETRIZE { species = SPECIES_KLEAVOR; }
    EXPECT_EQ(GetEggSpecies(species), SPECIES_SLYCER);
}

TEST("Tracker species: Kangaskhid has the tracker's stats, type, ability and egg group")
{
    EXPECT_EQ(GetSpeciesBaseHP(SPECIES_KANGASKHID), 60);
    EXPECT_EQ(GetSpeciesBaseAttack(SPECIES_KANGASKHID), 60);
    EXPECT_EQ(GetSpeciesBaseDefense(SPECIES_KANGASKHID), 50);
    EXPECT_EQ(GetSpeciesBaseSpAttack(SPECIES_KANGASKHID), 20);
    EXPECT_EQ(GetSpeciesBaseSpDefense(SPECIES_KANGASKHID), 50);
    EXPECT_EQ(GetSpeciesBaseSpeed(SPECIES_KANGASKHID), 50);
    EXPECT_EQ(GetSpeciesType(SPECIES_KANGASKHID, 0), TYPE_NORMAL);
    EXPECT_EQ(GetSpeciesType(SPECIES_KANGASKHID, 1), TYPE_NORMAL);
    EXPECT(SpeciesHasAbility(SPECIES_KANGASKHID, ABILITY_HUSTLE));
    EXPECT_EQ(gSpeciesInfo[SPECIES_KANGASKHID].eggGroups[0], EGG_GROUP_NO_EGGS_DISCOVERED);
    EXPECT_EQ(GetMaxMP(SPECIES_KANGASKHID, 10, 0), 150);
    EXPECT_EQ(GetMaxMP(SPECIES_KANGASKHAN, 10, 0), 200);
    EXPECT_EQ(GetMaxMP(SPECIES_KANGASKHAN_M, 10, 0), 200);
}

TEST("Tracker evolutions: Kangaskhid becomes the Kangaskhan of its gender at level 30 with high friendship")
{
    u32 level, friendship, gender, personality = 0;
    enum Species target;
    struct Pokemon *mon = &gParties[B_TRAINER_PLAYER][0];
    PARAMETRIZE { level = 30; friendship = FRIENDSHIP_EVO_THRESHOLD; gender = MON_FEMALE; target = SPECIES_KANGASKHAN; }
    PARAMETRIZE { level = 30; friendship = FRIENDSHIP_EVO_THRESHOLD; gender = MON_MALE; target = SPECIES_KANGASKHAN_M; }
    PARAMETRIZE { level = 29; friendship = FRIENDSHIP_EVO_THRESHOLD; gender = MON_FEMALE; target = SPECIES_NONE; }
    PARAMETRIZE { level = 29; friendship = FRIENDSHIP_EVO_THRESHOLD; gender = MON_MALE; target = SPECIES_NONE; }
    PARAMETRIZE { level = 30; friendship = FRIENDSHIP_EVO_THRESHOLD - 1; gender = MON_FEMALE; target = SPECIES_NONE; }
    PARAMETRIZE { level = 30; friendship = FRIENDSHIP_EVO_THRESHOLD - 1; gender = MON_MALE; target = SPECIES_NONE; }
    ZeroPlayerPartyMons();
    while (GetGenderFromSpeciesAndPersonality(SPECIES_KANGASKHID, personality) != gender)
        personality++;
    CreateMon(mon, SPECIES_KANGASKHID, level, personality, OTID_STRUCT_PLAYER_ID);
    SetMonData(mon, MON_DATA_FRIENDSHIP, &friendship);
    EXPECT_EQ(EvoTarget(mon, EVO_MODE_NORMAL, ITEM_NONE), target);
}

TEST("Tracker species: both Kangaskhan's Eggs hatch into Kangaskhid")
{
    enum Species species;
    PARAMETRIZE { species = SPECIES_KANGASKHAN; }
    PARAMETRIZE { species = SPECIES_KANGASKHAN_M; }
    EXPECT_EQ(GetEggSpecies(species), SPECIES_KANGASKHID);
}

TEST("Tracker species: Hoennian Lapras is a Flying form of Lapras with its own stats and abilities")
{
    EXPECT_EQ(GetSpeciesType(SPECIES_LAPRAS_HOENN, 0), TYPE_FLYING);
    EXPECT_EQ(GetSpeciesType(SPECIES_LAPRAS_HOENN, 1), TYPE_FLYING);
    EXPECT_EQ(GetSpeciesBaseHP(SPECIES_LAPRAS_HOENN), 130);
    EXPECT_EQ(GetSpeciesBaseAttack(SPECIES_LAPRAS_HOENN), 75);
    EXPECT_EQ(GetSpeciesBaseDefense(SPECIES_LAPRAS_HOENN), 85);
    EXPECT_EQ(GetSpeciesBaseSpAttack(SPECIES_LAPRAS_HOENN), 85);
    EXPECT_EQ(GetSpeciesBaseSpDefense(SPECIES_LAPRAS_HOENN), 120);
    EXPECT_EQ(GetSpeciesBaseSpeed(SPECIES_LAPRAS_HOENN), 65);
    EXPECT(SpeciesHasAbility(SPECIES_LAPRAS_HOENN, ABILITY_WATER_ABSORB));
    EXPECT(SpeciesHasAbility(SPECIES_LAPRAS_HOENN, ABILITY_PIGGYBACK));
    EXPECT(!SpeciesHasAbility(SPECIES_LAPRAS_HOENN, ABILITY_SHELL_ARMOR));
    EXPECT(SpeciesHasAbility(SPECIES_LAPRAS, ABILITY_SHELL_ARMOR));
    EXPECT_EQ(GetMaxMP(SPECIES_LAPRAS_HOENN, 10, 0), 200);
}

TEST("Pokédex: Hoennian Lapras shares Lapras's number")
{
    EXPECT_EQ(SpeciesToNationalPokedexNum(SPECIES_LAPRAS_HOENN), NATIONAL_DEX_LAPRAS);
    EXPECT_EQ(NationalPokedexNumToSpecies(NATIONAL_DEX_LAPRAS), SPECIES_LAPRAS);
    EXPECT_EQ(GetFormSpeciesId(SPECIES_LAPRAS, GetFormIdFromFormSpeciesId(SPECIES_LAPRAS_HOENN)), SPECIES_LAPRAS_HOENN);
}

TEST("Pokédex: Kangaskhid's number has a flag in the save")
{
    // It has the place of a switched-off Pokémon, so no other number moved.
    EXPECT_EQ(SpeciesToNationalPokedexNum(SPECIES_KANGASKHID), 1025);
    EXPECT_EQ(SpeciesToNationalPokedexNum(SPECIES_EMPURROR), 1026);
    EXPECT_EQ(SpeciesToNationalPokedexNum(SPECIES_SLYCER), NATIONAL_DEX_COUNT);
}

TEST("Pokédex flags: the last Pokémon's flags fit without moving the rest of the save")
{
    u8 seen = gSaveBlock1Ptr->dexSeen[NUM_DEX_FLAG_BYTES - 1];
    u8 caught = gSaveBlock1Ptr->dexCaught[NUM_DEX_FLAG_BYTES - 1];
    u8 nextToSeen = gSaveBlock1Ptr->dexCaught[0];
    // Growing past this moves everything after the flags, which breaks existing saves.
    EXPECT_EQ(NUM_DEX_FLAG_BYTES, 129);
    gSaveBlock1Ptr->dexSeen[NUM_DEX_FLAG_BYTES - 1] = 0;
    gSaveBlock1Ptr->dexCaught[NUM_DEX_FLAG_BYTES - 1] = 0;
    EXPECT(!GetSetPokedexFlag(NATIONAL_DEX_COUNT, FLAG_GET_SEEN));
    GetSetPokedexFlag(NATIONAL_DEX_COUNT, FLAG_SET_SEEN);
    EXPECT(GetSetPokedexFlag(NATIONAL_DEX_COUNT, FLAG_GET_SEEN));
    EXPECT(!GetSetPokedexFlag(NATIONAL_DEX_COUNT, FLAG_GET_CAUGHT));
    GetSetPokedexFlag(NATIONAL_DEX_COUNT, FLAG_SET_CAUGHT);
    EXPECT(GetSetPokedexFlag(NATIONAL_DEX_COUNT, FLAG_GET_CAUGHT));
    EXPECT_EQ(gSaveBlock1Ptr->dexCaught[0], nextToSeen);
    gSaveBlock1Ptr->dexSeen[NUM_DEX_FLAG_BYTES - 1] = seen;
    gSaveBlock1Ptr->dexCaught[NUM_DEX_FLAG_BYTES - 1] = caught;
}

TEST("Pokédex completion: Pokémon that are switched off or can't be caught don't count")
{
    u8 seen[NUM_DEX_FLAG_BYTES], caught[NUM_DEX_FLAG_BYTES];
    memcpy(seen, gSaveBlock1Ptr->dexSeen, sizeof(seen));
    memcpy(caught, gSaveBlock1Ptr->dexCaught, sizeof(caught));
    memset(gSaveBlock1Ptr->dexCaught, 0, sizeof(gSaveBlock1Ptr->dexCaught));
    for (enum Species species = SPECIES_NONE + 1; species < NUM_SPECIES; species++)
    {
        if (gSpeciesInfo[species].natDexNum != NATIONAL_DEX_NONE && !IsSpeciesUncatchable(species))
            GetSetPokedexFlag(gSpeciesInfo[species].natDexNum, FLAG_SET_CAUGHT);
    }
    EXPECT(!GetSetPokedexFlag(NATIONAL_DEX_KYOGRE, FLAG_GET_CAUGHT));
    EXPECT(HasAllMons());
    EXPECT(HasAllHoennMons());
    gSaveBlock1Ptr->dexCaught[(NATIONAL_DEX_TREECKO - 1) / 8] &= ~(1 << ((NATIONAL_DEX_TREECKO - 1) % 8));
    EXPECT(!HasAllMons());
    EXPECT(!HasAllHoennMons());
    memcpy(gSaveBlock1Ptr->dexSeen, seen, sizeof(seen));
    memcpy(gSaveBlock1Ptr->dexCaught, caught, sizeof(caught));
}
