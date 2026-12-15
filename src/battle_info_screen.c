#include "global.h"
#include "battle.h"
#include "tracker_moves.h"
#include "battle_info_screen.h"
#include "battle_util.h"
#include "bg.h"
#include "gpu_regs.h"
#include "graphics.h"
#include "main.h"
#include "malloc.h"
#include "menu.h"
#include "menu_helpers.h"
#include "palette.h"
#include "reshow_battle_screen.h"
#include "scanline_effect.h"
#include "sound.h"
#include "sprite.h"
#include "string_util.h"
#include "task.h"
#include "text.h"
#include "window.h"
#include "constants/abilities.h"
#include "constants/battle.h"
#include "constants/rgb.h"
#include "constants/songs.h"

// Hack: battle info screen (see include/battle_info_screen.h). Page 1 shows the field: weather, terrain,
// field effects and each side's effects. Then each Pokémon on the field gets a page with its HP, MP,
// current types, status, stat stages and effects. Every timer shows the turns it has left.

bool8 gBattleInfoScreenRequested = FALSE;

#define LINE_HEIGHT   12
#define COLUMN_TOP    18
#define COLUMN_LINES  ((DISPLAY_HEIGHT - COLUMN_TOP) / LINE_HEIGHT)
#define COLUMN_WIDTH  (DISPLAY_WIDTH / 2)
#define STAGE_VALUE_X 62

enum
{
    COLOR_NORMAL,
    COLOR_HEADING,
    COLOR_UP,
    COLOR_DOWN,
    COLOR_FADED,
};

static const u8 sTextColors[][3] =
{
    [COLOR_NORMAL]  = {TEXT_COLOR_WHITE, TEXT_COLOR_DARK_GRAY, TEXT_COLOR_LIGHT_GRAY},
    [COLOR_HEADING] = {TEXT_COLOR_WHITE, TEXT_COLOR_GREEN,     TEXT_COLOR_LIGHT_GREEN},
    [COLOR_UP]      = {TEXT_COLOR_WHITE, TEXT_COLOR_RED,       TEXT_COLOR_LIGHT_RED},
    [COLOR_DOWN]    = {TEXT_COLOR_WHITE, TEXT_COLOR_BLUE,      TEXT_COLOR_LIGHT_BLUE},
    [COLOR_FADED]   = {TEXT_COLOR_WHITE, TEXT_COLOR_LIGHT_GRAY, TEXT_COLOR_WHITE},
};

static const struct BgTemplate sBgTemplates[] =
{
    {
        .bg = 0,
        .charBaseIndex = 0,
        .mapBaseIndex = 31,
        .screenSize = 0,
        .paletteMode = 0,
        .priority = 0,
        .baseTile = 0,
    },
};

static const struct WindowTemplate sWindowTemplate =
{
    .bg = 0,
    .tilemapLeft = 0,
    .tilemapTop = 0,
    .width = DISPLAY_TILE_WIDTH,
    .height = DISPLAY_TILE_HEIGHT,
    .paletteNum = 15,
    .baseBlock = 1,
};

static const u16 sBgColor[] = {RGB_WHITE};

struct BattleInfoScreen
{
    u8 windowId;
    u8 page;
    u8 pageCount;
    u8 battlers[MAX_BATTLERS_COUNT]; // Page 1 + i shows battlers[i].
    u8 lines[2];                     // Lines used in each column.
    u8 overflow[2];
};

static EWRAM_DATA struct BattleInfoScreen *sInfo = NULL;

static void Task_BattleInfoFadeIn(u8 taskId);
static void Task_BattleInfoInput(u8 taskId);
static void Task_BattleInfoFadeOut(u8 taskId);
static void DrawPage(void);

bool32 CanOpenBattleInfoScreen(void)
{
    return !(gBattleTypeFlags & (BATTLE_TYPE_LINK | BATTLE_TYPE_RECORDED_LINK | BATTLE_TYPE_RECORDED));
}

static void MainCB2(void)
{
    RunTasks();
    AnimateSprites();
    BuildOamBuffer();
    UpdatePaletteFade();
}

static void VBlankCB(void)
{
    LoadOam();
    ProcessSpriteCopyRequests();
    TransferPlttBuffer();
}

void CB2_BattleInfoScreen(void)
{
    switch (gMain.state)
    {
    default:
    case 0:
        SetVBlankCallback(NULL);
        gMain.state++;
        break;
    case 1:
        ResetVramOamAndBgCntRegs();
        SetGpuReg(REG_OFFSET_DISPCNT, 0);
        ResetBgsAndClearDma3BusyFlags(0);
        InitBgsFromTemplates(0, sBgTemplates, ARRAY_COUNT(sBgTemplates));
        ResetAllBgsCoordinates();
        CloseMainBattleScreen();
        DeactivateAllTextPrinters();
        SetGpuReg(REG_OFFSET_DISPCNT, DISPCNT_OBJ_ON | DISPCNT_OBJ_1D_MAP);
        ShowBg(0);
        gMain.state++;
        break;
    case 2:
        ResetPaletteFade();
        ScanlineEffect_Stop();
        ResetTasks();
        ResetSpriteData();
        gMain.state++;
        break;
    case 3:
        LoadPalette(sBgColor, BG_PLTT_ID(0), PLTT_SIZEOF(1));
        LoadPalette(gStandardMenuPalette, BG_PLTT_ID(15), PLTT_SIZE_4BPP);
        gMain.state++;
        break;
    case 4:
    {
        static const enum BattlerPosition sPositions[] =
        {
            B_POSITION_PLAYER_LEFT, B_POSITION_OPPONENT_LEFT, B_POSITION_PLAYER_RIGHT, B_POSITION_OPPONENT_RIGHT
        };

        sInfo = AllocZeroed(sizeof(*sInfo));
        sInfo->windowId = AddWindow(&sWindowTemplate);
        PutWindowTilemap(sInfo->windowId);
        sInfo->pageCount = 1;
        for (u32 i = 0; i < ARRAY_COUNT(sPositions); i++)
        {
            enum BattlerId battler = GetBattlerAtPosition(sPositions[i]);
            if (battler < gBattlersCount && IsBattlerAlive(battler))
                sInfo->battlers[sInfo->pageCount++ - 1] = battler;
        }
        DrawPage();
        CreateTask(Task_BattleInfoFadeIn, 0);
        gMain.state++;
        break;
    }
    case 5:
        BeginNormalPaletteFade(PALETTES_ALL, 0, 16, 0, RGB_BLACK);
        SetVBlankCallback(VBlankCB);
        SetMainCallback2(MainCB2);
        break;
    }
}

static void Task_BattleInfoFadeIn(u8 taskId)
{
    if (!gPaletteFade.active)
        gTasks[taskId].func = Task_BattleInfoInput;
}

static void Task_BattleInfoInput(u8 taskId)
{
    if (JOY_NEW(B_BUTTON | R_BUTTON | START_BUTTON))
    {
        PlaySE(SE_SELECT);
        BeginNormalPaletteFade(PALETTES_ALL, 0, 0, 16, RGB_BLACK);
        gTasks[taskId].func = Task_BattleInfoFadeOut;
    }
    else if (JOY_NEW(DPAD_RIGHT | A_BUTTON) && sInfo->pageCount > 1)
    {
        PlaySE(SE_SELECT);
        sInfo->page = (sInfo->page + 1) % sInfo->pageCount;
        DrawPage();
    }
    else if (JOY_NEW(DPAD_LEFT) && sInfo->pageCount > 1)
    {
        PlaySE(SE_SELECT);
        sInfo->page = (sInfo->page + sInfo->pageCount - 1) % sInfo->pageCount;
        DrawPage();
    }
}

static void Task_BattleInfoFadeOut(u8 taskId)
{
    if (!gPaletteFade.active)
    {
        FreeAllWindowBuffers();
        TRY_FREE_AND_SET_NULL(sInfo);
        DestroyTask(taskId);
        SetMainCallback2(ReshowBattleScreenAfterMenu);
    }
}

// Text helpers.

static void PrintAt(const u8 *text, u32 font, u32 x, u32 y, u32 color)
{
    AddTextPrinterParameterized3(sInfo->windowId, font, x, y, sTextColors[color], TEXT_SKIP_DRAW, text);
}

static bool32 NextLine(u32 column, u32 *y)
{
    if (sInfo->lines[column] >= COLUMN_LINES)
    {
        sInfo->overflow[column] = TRUE;
        return FALSE;
    }
    *y = COLUMN_TOP + sInfo->lines[column]++ * LINE_HEIGHT;
    return TRUE;
}

static void PrintLine(u32 column, const u8 *text, u32 color)
{
    u32 y;
    if (NextLine(column, &y))
        PrintAt(text, FONT_SMALL, column * COLUMN_WIDTH + 4, y, color);
}

// Prints "<label>: <n> turn(s)", or just the label when turns is 0.
static void PrintTimedLine(u32 column, const u8 *label, u32 turns)
{
    u8 *str = StringCopy(gStringVar4, label);
    if (turns != 0)
    {
        str = StringCopy(str, COMPOUND_STRING(": "));
        str = ConvertIntToDecimalStringN(str, turns, STR_CONV_MODE_LEFT_ALIGN, 3);
        StringCopy(str, turns == 1 ? COMPOUND_STRING(" turn") : COMPOUND_STRING(" turns"));
    }
    PrintLine(column, gStringVar4, COLOR_NORMAL);
}

// Prints "<label>: <move>" with the turns left, e.g. "Encore: Tackle, 2 turns".
static void PrintMoveTimedLine(u32 column, const u8 *label, enum Move move, u32 turns)
{
    u8 *str = StringCopy(gStringVar4, label);
    str = StringCopy(str, COMPOUND_STRING(": "));
    str = StringCopy(str, GetMoveName(move));
    if (turns != 0)
    {
        str = StringCopy(str, COMPOUND_STRING(", "));
        str = ConvertIntToDecimalStringN(str, turns, STR_CONV_MODE_LEFT_ALIGN, 3);
        StringCopy(str, COMPOUND_STRING("t"));
    }
    PrintLine(column, gStringVar4, COLOR_NORMAL);
}

static void PrintCountLine(u32 column, const u8 *label, u32 count)
{
    u8 *str = StringCopy(gStringVar4, label);
    str = StringCopy(str, COMPOUND_STRING(" x"));
    ConvertIntToDecimalStringN(str, count, STR_CONV_MODE_LEFT_ALIGN, 2);
    PrintLine(column, gStringVar4, COLOR_NORMAL);
}

// Field page.

static const u8 *GetInfoWeatherName(void)
{
    u32 weather = gBattleWeather;

    if (weather & B_WEATHER_RAIN_PRIMAL)
        return COMPOUND_STRING("Heavy rain");
    if (weather & B_WEATHER_RAIN)
        return COMPOUND_STRING("Heavy Rain"); // Hack: tracker weather names.
    if (weather & B_WEATHER_SUN_PRIMAL)
        return COMPOUND_STRING("Extremely harsh sun");
    if (weather & B_WEATHER_SUN)
        return COMPOUND_STRING("Harsh Sunlight");
    if (weather & B_WEATHER_SANDSTORM)
        return COMPOUND_STRING("Sandstorm");
    if (weather & B_WEATHER_HAIL)
        return COMPOUND_STRING("Hail");
    if (weather & B_WEATHER_SNOW)
        return COMPOUND_STRING("Snowstorm");
    if (weather & B_WEATHER_FOG)
        return COMPOUND_STRING("Fog");
    if (weather & B_WEATHER_STRONG_WINDS)
        return COMPOUND_STRING("Strong winds");
    if (weather & B_WEATHER_THUNDERSTORM)
        return COMPOUND_STRING("Thunderstorm");
    return NULL;
}

static const u8 *GetInfoTerrainName(enum BattleTerrain terrain)
{
    switch (terrain)
    {
    case B_TERRAIN_GRASSY:     return COMPOUND_STRING("Grassy Terrain");
    case B_TERRAIN_MISTY:      return COMPOUND_STRING("Misty Terrain");
    case B_TERRAIN_ELECTRIC:   return COMPOUND_STRING("Electric Terrain");
    case B_TERRAIN_PSYCHIC:    return COMPOUND_STRING("Psychic Terrain");
    case B_TERRAIN_FIERY:      return COMPOUND_STRING("Fiery Terrain");
    case B_TERRAIN_SANDY:      return COMPOUND_STRING("Sandy Terrain");
    case B_TERRAIN_WATERY:     return COMPOUND_STRING("Watery Terrain");
    case B_TERRAIN_ICY:        return COMPOUND_STRING("Icy Terrain");
    case B_TERRAIN_UNDERWATER: return COMPOUND_STRING("Underwater Terrain");
    default:                   return NULL;
    }
}

static void PrintFieldColumn(void)
{
    const u8 *name;
    u8 *str;
    u32 count = 0;

    PrintLine(0, COMPOUND_STRING("Field"), COLOR_HEADING);

    str = StringCopy(gStringVar4, COMPOUND_STRING("Turn "));
    ConvertIntToDecimalStringN(str, gBattleTurnCounter + 1, STR_CONV_MODE_LEFT_ALIGN, 3);
    PrintLine(0, gStringVar4, COLOR_NORMAL);

    name = GetInfoWeatherName();
    if (name != NULL)
    {
        count++;
        if (gBattleStruct->weatherDuration != 0)
        {
            PrintTimedLine(0, name, gBattleStruct->weatherDuration);
        }
        else if (gFieldTimers.weatherAbility != ABILITY_NONE) // Hack: tracker weathers.
        {
            PrintLine(0, name, COLOR_NORMAL);
            str = StringCopy(gStringVar4, COMPOUND_STRING("  While "));
            str = StringCopy(str, gAbilitiesInfo[gFieldTimers.weatherAbility].name);
            StringCopy(str, COMPOUND_STRING(" is in"));
            PrintLine(0, gStringVar4, COLOR_FADED);
        }
        else
        {
            PrintLine(0, name, COLOR_NORMAL);
            PrintLine(0, COMPOUND_STRING("  Until replaced"), COLOR_FADED);
        }
    }

    name = GetInfoTerrainName(gFieldTimers.terrain);
    if (name != NULL)
    {
        count++;
        if (gFieldTimers.terrainTimer != 0)
        {
            PrintTimedLine(0, name, gFieldTimers.terrainTimer);
        }
        else if (gFieldTimers.terrainSurge != ABILITY_NONE)
        {
            PrintLine(0, name, COLOR_NORMAL);
            str = StringCopy(gStringVar4, COMPOUND_STRING("  While "));
            str = StringCopy(str, gAbilitiesInfo[gFieldTimers.terrainSurge].name);
            StringCopy(str, COMPOUND_STRING(" is in"));
            PrintLine(0, gStringVar4, COLOR_FADED);
        }
        else
        {
            PrintLine(0, name, COLOR_NORMAL);
            PrintLine(0, COMPOUND_STRING("  Permanent here"), COLOR_FADED);
        }
    }

    if (gFieldStatuses & STATUS_FIELD_TRICK_ROOM)
        count++, PrintTimedLine(0, COMPOUND_STRING("Trick Room"), gFieldTimers.trickRoomTimer);
    if (gFieldStatuses & STATUS_FIELD_GRAVITY)
        count++, PrintTimedLine(0, COMPOUND_STRING("Gravity"), gFieldTimers.gravityTimer);
    if (gFieldStatuses & STATUS_FIELD_MAGIC_ROOM)
        count++, PrintTimedLine(0, COMPOUND_STRING("Magic Room"), gFieldTimers.magicRoomTimer);
    if (gFieldStatuses & STATUS_FIELD_WONDER_ROOM)
        count++, PrintTimedLine(0, COMPOUND_STRING("Wonder Room"), gFieldTimers.wonderRoomTimer);
    if (gFieldStatuses & STATUS_FIELD_MUDSPORT)
        count++, PrintTimedLine(0, COMPOUND_STRING("Mud Sport"), gFieldTimers.mudSportTimer);
    if (gFieldStatuses & STATUS_FIELD_WATERSPORT)
        count++, PrintTimedLine(0, COMPOUND_STRING("Water Sport"), gFieldTimers.waterSportTimer);
    if (gFieldStatuses & STATUS_FIELD_FAIRY_LOCK)
        count++, PrintTimedLine(0, COMPOUND_STRING("Fairy Lock"), gFieldTimers.fairyLockTimer);
    if (gFieldStatuses & STATUS_FIELD_ION_DELUGE)
        count++, PrintLine(0, COMPOUND_STRING("Ion Deluge"), COLOR_NORMAL);

    if (count == 0)
        PrintLine(0, COMPOUND_STRING("Nothing in effect"), COLOR_FADED);
}

static void PrintSideColumn(enum BattleSide side)
{
    struct SideTimer *timers = &gSideTimers[side];
    u32 status = gSideStatuses[side];
    u32 lines = sInfo->lines[1];

    PrintLine(1, side == B_SIDE_PLAYER ? COMPOUND_STRING("Your side") : COMPOUND_STRING("Foe's side"), COLOR_HEADING);

    if (status & SIDE_STATUS_REFLECT)
        PrintTimedLine(1, COMPOUND_STRING("Reflect"), timers->reflectTimer);
    if (status & SIDE_STATUS_LIGHTSCREEN)
        PrintTimedLine(1, COMPOUND_STRING("Light Screen"), timers->lightscreenTimer);
    if (status & SIDE_STATUS_AURORA_VEIL)
        PrintTimedLine(1, COMPOUND_STRING("Aurora Veil"), timers->auroraVeilTimer);
    if (status & SIDE_STATUS_SAFEGUARD)
        PrintTimedLine(1, COMPOUND_STRING("Safeguard"), timers->safeguardTimer);
    if (status & SIDE_STATUS_MIST)
        PrintTimedLine(1, COMPOUND_STRING("Mist"), timers->mistTimer);
    if (status & SIDE_STATUS_TAILWIND)
        PrintTimedLine(1, COMPOUND_STRING("Tailwind"), timers->tailwindTimer);
    if (status & SIDE_STATUS_LUCKY_CHANT)
        PrintTimedLine(1, COMPOUND_STRING("Lucky Chant"), timers->luckyChantTimer);
    if (IsHazardOnSide(side, HAZARDS_SPIKES))
        PrintCountLine(1, COMPOUND_STRING("Spikes"), timers->spikesAmount);
    if (IsHazardOnSide(side, HAZARDS_TOXIC_SPIKES))
        PrintCountLine(1, COMPOUND_STRING("Toxic Spikes"), timers->toxicSpikesAmount);
    if (IsHazardOnSide(side, HAZARDS_STEALTH_ROCK))
        PrintLine(1, COMPOUND_STRING("Stealth Rock"), COLOR_NORMAL);
    if (IsHazardOnSide(side, HAZARDS_STICKY_WEB))
        PrintLine(1, COMPOUND_STRING("Sticky Web"), COLOR_NORMAL);
    if (IsHazardOnSide(side, HAZARDS_THORNS))
        PrintCountLine(1, COMPOUND_STRING("Thorns"), timers->thornsAmount);
    if (IsHazardOnSide(side, HAZARDS_BANANA_PEEL))
        PrintLine(1, COMPOUND_STRING("Banana Peel"), COLOR_NORMAL);

    if (sInfo->lines[1] == lines + 1)
        PrintLine(1, COMPOUND_STRING("Nothing in effect"), COLOR_FADED);
}

// Battler pages.

static const u8 *const sStageNames[] =
{
    [STAT_ATK]   = COMPOUND_STRING("Attack"),
    [STAT_DEF]   = COMPOUND_STRING("Defense"),
    [STAT_SPATK] = COMPOUND_STRING("Sp. Atk"),
    [STAT_SPDEF] = COMPOUND_STRING("Sp. Def"),
    [STAT_SPEED] = COMPOUND_STRING("Speed"),
    [STAT_ACC]   = COMPOUND_STRING("Accuracy"),
    [STAT_EVASION] = COMPOUND_STRING("Evasion"),
};

static void PrintValuePair(const u8 *label, u32 value, u32 maxValue)
{
    u8 *str = StringCopy(gStringVar4, label);
    str = ConvertIntToDecimalStringN(str, value, STR_CONV_MODE_LEFT_ALIGN, 4);
    str = StringCopy(str, COMPOUND_STRING("/"));
    ConvertIntToDecimalStringN(str, maxValue, STR_CONV_MODE_LEFT_ALIGN, 4);
    PrintLine(0, gStringVar4, COLOR_NORMAL);
}

static void PrintStatus(enum BattlerId battler)
{
    u32 status = gBattleMons[battler].status1;
    u8 *str;

    if (status & STATUS1_SLEEP)
    {
        PrintTimedLine(0, COMPOUND_STRING("Asleep"), status & STATUS1_SLEEP);
    }
    else if (status & STATUS1_TOXIC_POISON)
    {
        // The toxic counter is how many 1/16ths of max HP the next hit of poison deals.
        str = StringCopy(gStringVar4, COMPOUND_STRING("Badly poisoned: "));
        str = ConvertIntToDecimalStringN(str, ((status & STATUS1_TOXIC_COUNTER) >> 8) + 1, STR_CONV_MODE_LEFT_ALIGN, 2);
        StringCopy(str, COMPOUND_STRING("/16"));
        PrintLine(0, gStringVar4, COLOR_NORMAL);
    }
    else if (status & STATUS1_POISON)
    {
        PrintLine(0, COMPOUND_STRING("Poisoned"), COLOR_NORMAL);
    }
    else if (status & STATUS1_BURN)
    {
        PrintLine(0, COMPOUND_STRING("Burned"), COLOR_NORMAL);
    }
    else if (status & STATUS1_FREEZE)
    {
        PrintLine(0, COMPOUND_STRING("Frozen"), COLOR_NORMAL);
    }
    else if (status & STATUS1_PARALYSIS)
    {
        PrintLine(0, COMPOUND_STRING("Paralyzed"), COLOR_NORMAL);
    }
    else if (status & STATUS1_FROSTBITE)
    {
        PrintLine(0, COMPOUND_STRING("Frostbitten"), COLOR_NORMAL);
    }
    else if (status & STATUS1_DROWSY)
    {
        PrintLine(0, COMPOUND_STRING("Drowsy"), COLOR_NORMAL);
    }
    else
    {
        PrintLine(0, COMPOUND_STRING("No status"), COLOR_FADED);
    }
}

static void PrintTypes(enum BattlerId battler)
{
    enum Type types[3];
    u8 *str = gStringVar4;
    bool32 first = TRUE;

    GetBattlerTypes(battler, FALSE, types);
    for (u32 i = 0; i < ARRAY_COUNT(types); i++)
    {
        if (types[i] == TYPE_MYSTERY || types[i] == TYPE_NONE)
            continue;
        if (i > 0 && types[i] == types[i - 1])
            continue;
        if (!first)
            str = StringCopy(str, COMPOUND_STRING("/"));
        str = StringCopy(str, gTypesInfo[types[i]].name);
        first = FALSE;
    }
    if (first)
        StringCopy(str, COMPOUND_STRING("Typeless"));
    PrintLine(0, gStringVar4, COLOR_NORMAL);
}

static void PrintStatStages(enum BattlerId battler)
{
    for (enum Stat stat = STAT_ATK; stat < NUM_BATTLE_STATS; stat++)
    {
        s32 stage = gBattleMons[battler].statStages[stat] - DEFAULT_STAT_STAGE;
        u32 y, color;
        u8 *str = gStringVar4;

        if (!NextLine(0, &y))
            return;
        PrintAt(sStageNames[stat], FONT_SMALL, 4, y, COLOR_NORMAL);
        if (stage > 0)
        {
            *str++ = CHAR_PLUS;
            color = COLOR_UP;
        }
        else if (stage < 0)
        {
            *str++ = CHAR_HYPHEN;
            color = COLOR_DOWN;
        }
        else
        {
            color = COLOR_FADED;
        }
        ConvertIntToDecimalStringN(str, stage < 0 ? -stage : stage, STR_CONV_MODE_LEFT_ALIGN, 1);
        PrintAt(gStringVar4, FONT_SMALL, STAGE_VALUE_X, y, color);
    }
}

static void PrintEffects(enum BattlerId battler)
{
    struct Volatiles *v = &gBattleMons[battler].volatiles;
    u32 lines = sInfo->lines[1];
    u8 *str;

    PrintLine(1, COMPOUND_STRING("Effects"), COLOR_HEADING);

    if (v->confusionTimer != 0)
        PrintTimedLine(1, COMPOUND_STRING("Confused"), v->confusionTimer == PERMANENT_VOLATILE ? 0 : v->confusionTimer);
    if (v->infatuation)
        PrintLine(1, COMPOUND_STRING("Infatuated"), COLOR_NORMAL);
    if (v->leechSeed)
        PrintLine(1, COMPOUND_STRING("Leech Seed"), COLOR_NORMAL);
    if (v->cursed)
        PrintLine(1, COMPOUND_STRING("Cursed"), COLOR_NORMAL);
    if (v->nightmare)
        PrintLine(1, COMPOUND_STRING("Nightmare"), COLOR_NORMAL);
    if (v->yawn)
        PrintTimedLine(1, COMPOUND_STRING("Yawn"), v->yawn);
    if (v->perishSong)
        PrintTimedLine(1, COMPOUND_STRING("Perish count"), v->perishSongTimer);
    if (v->wrapped)
        PrintMoveTimedLine(1, COMPOUND_STRING("Trapped"), v->wrappedMove, v->wrapTurns);
    if (v->escapePrevention || v->anchorShotTrapped)
        PrintLine(1, COMPOUND_STRING("Can't escape"), COLOR_NORMAL);
    if (v->substitute)
    {
        str = StringCopy(gStringVar4, COMPOUND_STRING("Substitute: "));
        str = ConvertIntToDecimalStringN(str, v->substituteHP, STR_CONV_MODE_LEFT_ALIGN, 3);
        StringCopy(str, COMPOUND_STRING(" HP"));
        PrintLine(1, gStringVar4, COLOR_NORMAL);
    }
    if (v->tauntTimer)
        PrintTimedLine(1, COMPOUND_STRING("Taunt"), v->tauntTimer);
    if (v->torment)
        PrintTimedLine(1, COMPOUND_STRING("Torment"), v->tormentTimer);
    if (v->encoreTimer)
        PrintMoveTimedLine(1, COMPOUND_STRING("Encore"), v->encoredMove, v->encoreTimer);
    if (v->disableTimer)
        PrintMoveTimedLine(1, COMPOUND_STRING("Disable"), v->disabledMove, v->disableTimer);
    if (v->uproarTurns)
        PrintTimedLine(1, COMPOUND_STRING("Uproar"), v->uproarTurns);
    if (v->rampageTurns)
        PrintTimedLine(1, COMPOUND_STRING("Rampaging"), v->rampageTurns);
    if (v->bideTurns)
        PrintTimedLine(1, COMPOUND_STRING("Bide"), v->bideTurns);
    if (v->rechargeTimer)
        PrintLine(1, COMPOUND_STRING("Must recharge"), COLOR_NORMAL);
    if (v->chargeTimer)
        PrintLine(1, COMPOUND_STRING("Charged"), COLOR_NORMAL);
    if (v->focusEnergy || v->dragonCheer)
        PrintLine(1, COMPOUND_STRING("Focus Energy"), COLOR_NORMAL);
    if (v->stockpileCounter)
        PrintCountLine(1, COMPOUND_STRING("Stockpile"), v->stockpileCounter);
    if (v->root)
        PrintLine(1, COMPOUND_STRING("Ingrain"), COLOR_NORMAL);
    if (v->aquaRing)
        PrintLine(1, COMPOUND_STRING("Aqua Ring"), COLOR_NORMAL);
    if (v->defenseCurl)
        PrintLine(1, COMPOUND_STRING("Defense Curl"), COLOR_NORMAL);
    if (v->minimize)
        PrintLine(1, COMPOUND_STRING("Minimized"), COLOR_NORMAL);
    if (v->foresight || v->miracleEye)
        PrintLine(1, COMPOUND_STRING("Identified"), COLOR_NORMAL);
    if (v->lockOn)
        PrintLine(1, COMPOUND_STRING("Locked on"), COLOR_NORMAL);
    if (v->destinyBond)
        PrintLine(1, COMPOUND_STRING("Destiny Bond"), COLOR_NORMAL);
    if (v->imprison)
        PrintLine(1, COMPOUND_STRING("Imprison"), COLOR_NORMAL);
    if (v->rage)
        PrintLine(1, COMPOUND_STRING("Rage"), COLOR_NORMAL);
    if (v->transformed)
        PrintLine(1, COMPOUND_STRING("Transformed"), COLOR_NORMAL);
    if (v->mudSport)
        PrintLine(1, COMPOUND_STRING("Mud Sport"), COLOR_NORMAL);
    if (v->waterSport)
        PrintLine(1, COMPOUND_STRING("Water Sport"), COLOR_NORMAL);
    if (v->gastroAcid)
        PrintLine(1, COMPOUND_STRING("Abilities suppressed"), COLOR_NORMAL);
    if (v->smackDown)
        PrintLine(1, COMPOUND_STRING("Grounded"), COLOR_NORMAL);
    if (v->magnetRiseTimer)
        PrintTimedLine(1, COMPOUND_STRING("Magnet Rise"), v->magnetRiseTimer);
    if (v->embargoTimer)
        PrintTimedLine(1, COMPOUND_STRING("Embargo"), v->embargoTimer);
    if (v->healBlockTimer)
        PrintTimedLine(1, COMPOUND_STRING("Heal Block"), v->healBlockTimer);
    if (v->slowStartTimer)
        PrintTimedLine(1, COMPOUND_STRING("Slow Start"), v->slowStartTimer);
    if (v->flashFireBoosted)
        PrintLine(1, COMPOUND_STRING("Flash Fire boost"), COLOR_NORMAL);
    if (v->lightningRodBoosted)
        PrintLine(1, COMPOUND_STRING("Lightning Rod boost"), COLOR_NORMAL);
    if (v->headacheTurns)
        PrintTimedLine(1, COMPOUND_STRING("Headache"), v->headacheTurns);
    if (v->smellingSaltsTurns)
        PrintTimedLine(1, COMPOUND_STRING("Smelling Salts"), v->smellingSaltsTurns);
    if (v->muddyWaterTurns)
        PrintTimedLine(1, COMPOUND_STRING("Muddy Water"), v->muddyWaterTurns);
    if (v->withdrawn)
        PrintLine(1, COMPOUND_STRING("Withdrawn"), COLOR_NORMAL);
    if (v->sharpenLevel)
        PrintCountLine(1, COMPOUND_STRING("Sharpen"), v->sharpenLevel);
    if (v->semiInvulnerable)
        PrintLine(1, COMPOUND_STRING("Out of reach"), COLOR_NORMAL);
    if (gBattleStruct->futureSight[battler].counter)
        PrintMoveTimedLine(1, COMPOUND_STRING("Incoming"), gBattleStruct->futureSight[battler].move, gBattleStruct->futureSight[battler].counter);
    if (gBattleStruct->wish[battler].counter)
        PrintTimedLine(1, COMPOUND_STRING("Wish"), gBattleStruct->wish[battler].counter);
    if (TrackerFutureGuardTurnsLeft(battler) > 0)
        PrintTimedLine(1, COMPOUND_STRING("Future Guard"), TrackerFutureGuardTurnsLeft(battler));
    else if (TrackerFutureGuardTurnsLeft(battler) == 0)
        PrintLine(1, COMPOUND_STRING("Future Guard: protected"), COLOR_NORMAL);

    if (sInfo->lines[1] == lines + 1)
        PrintLine(1, COMPOUND_STRING("None"), COLOR_FADED);
}

static void PrintBattlerPage(enum BattlerId battler)
{
    u8 *str = StringCopy(gStringVar4, gBattleMons[battler].nickname);
    str = StringCopy(str, COMPOUND_STRING(" Lv."));
    str = ConvertIntToDecimalStringN(str, gBattleMons[battler].level, STR_CONV_MODE_LEFT_ALIGN, 3);
    StringCopy(str, IsOnPlayerSide(battler) ? COMPOUND_STRING("  (yours)") : COMPOUND_STRING("  (foe)"));
    PrintAt(gStringVar4, FONT_NORMAL, 4, 1, IsOnPlayerSide(battler) ? COLOR_DOWN : COLOR_UP);

    PrintValuePair(COMPOUND_STRING("HP "), gBattleMons[battler].hp, gBattleMons[battler].maxHP);
    PrintValuePair(COMPOUND_STRING("MP "), gBattleMons[battler].mp, gBattleMons[battler].maxMP);
    PrintTypes(battler);
    PrintStatus(battler);
    PrintStatStages(battler);
    PrintEffects(battler);
}

static void DrawPage(void)
{
    u8 *str;

    FillWindowPixelBuffer(sInfo->windowId, PIXEL_FILL(TEXT_COLOR_WHITE));
    sInfo->lines[0] = sInfo->lines[1] = 0;
    sInfo->overflow[0] = sInfo->overflow[1] = FALSE;

    if (sInfo->page == 0)
    {
        PrintAt(COMPOUND_STRING("Battle conditions"), FONT_NORMAL, 4, 1, COLOR_NORMAL);
        PrintFieldColumn();
        PrintSideColumn(B_SIDE_PLAYER);
        PrintSideColumn(B_SIDE_OPPONENT);
    }
    else
    {
        PrintBattlerPage(sInfo->battlers[sInfo->page - 1]);
    }

    // Page number and controls, top right.
    str = StringCopy(gStringVar4, COMPOUND_STRING("{DPAD_LEFTRIGHT} "));
    str = ConvertIntToDecimalStringN(str, sInfo->page + 1, STR_CONV_MODE_LEFT_ALIGN, 1);
    str = StringCopy(str, COMPOUND_STRING("/"));
    ConvertIntToDecimalStringN(str, sInfo->pageCount, STR_CONV_MODE_LEFT_ALIGN, 1);
    PrintAt(gStringVar4, FONT_SMALL, DISPLAY_WIDTH - 4 - GetStringWidth(FONT_SMALL, gStringVar4, 0), 3, COLOR_FADED);

    for (u32 column = 0; column < 2; column++)
    {
        if (sInfo->overflow[column])
            PrintAt(COMPOUND_STRING("…"), FONT_SMALL, column * COLUMN_WIDTH + COLUMN_WIDTH - 10, DISPLAY_HEIGHT - LINE_HEIGHT, COLOR_FADED);
    }

    CopyWindowToVram(sInfo->windowId, COPYWIN_FULL);
}
