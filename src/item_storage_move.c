#include "global.h"
#include "item.h"
#include "international_string_util.h"
#include "item_storage_move.h"
#include "main.h"
#include "malloc.h"
#include "menu.h"
#include "menu_helpers.h"
#include "sound.h"
#include "string_util.h"
#include "strings.h"
#include "task.h"
#include "text.h"
#include "window.h"
#include "constants/items.h"
#include "constants/songs.h"

// Hack: PC Item Storage's MOVE ITEMS screen, like Move Pokémon for items: the PC's items
// are listed on the left and one Bag pocket on the right. Left/Right switches side,
// L/R changes the Bag pocket, A moves the item under the cursor to the other side
// (asking how many when there's more than one) and B goes back to the Item Storage menu.

#define VISIBLE_ROWS    5
#define ROW_HEIGHT      16
#define LIST_WIDTH      13
#define LIST_HEIGHT     (1 + VISIBLE_ROWS) * 2 // Title row plus the item rows.
#define MAX_LIST_ITEMS  max(PC_ITEMS_COUNT, BAG_TMHM_COUNT)

enum
{
    SIDE_PC,
    SIDE_BAG,
    SIDE_COUNT
};

enum
{
    MODE_BROWSE,
    MODE_QUANTITY,
    MODE_MESSAGE,
};

struct ItemStorageMove
{
    TaskFunc returnFunc;
    u8 windowIds[SIDE_COUNT];
    u8 side;
    u8 mode;
    enum Pocket pocket;
    u8 cursor[SIDE_COUNT];
    u8 scroll[SIDE_COUNT];
    u8 count[SIDE_COUNT];
    u8 slots[SIDE_COUNT][MAX_LIST_ITEMS]; // PC slot or Bag pocket slot of each listed item.
    s16 quantity;
    u16 maxQuantity;
};

static EWRAM_DATA struct ItemStorageMove *sMove = NULL;

static const struct WindowTemplate sListWindowTemplates[SIDE_COUNT] =
{
    [SIDE_PC] = {
        .bg = 0,
        .tilemapLeft = 1,
        .tilemapTop = 1,
        .width = LIST_WIDTH,
        .height = LIST_HEIGHT,
        .paletteNum = 15,
        .baseBlock = 0x0001,
    },
    [SIDE_BAG] = {
        .bg = 0,
        .tilemapLeft = 16,
        .tilemapTop = 1,
        .width = LIST_WIDTH,
        .height = LIST_HEIGHT,
        .paletteNum = 15,
        .baseBlock = 0x0001 + LIST_WIDTH * LIST_HEIGHT,
    },
};

static const u8 sText_PCTitle[] = _("PC");
static const u8 sText_Help[] = _("{A_BUTTON} Move  {L_BUTTON}{R_BUTTON} Pocket  {B_BUTTON} Back\n{DPAD_LEFTRIGHT} Switch between PC and BAG");
static const u8 sText_HowMany[] = _("Move how many\n{STR_VAR_1}?  {STR_VAR_2}");
static const u8 sText_NoRoomInBag[] = _("There is no more room in the BAG.");
static const u8 sText_NoRoomInPC[] = _("There's no room to store items.");
static const u8 sText_CantStoreImportant[] = _("Important items can't be stored\nin the PC!");
static const u8 sText_Times[] = _("×");
static const u8 sText_PocketTitle[] = _("{LEFT_ARROW}{STR_VAR_1}{RIGHT_ARROW}");

static void Task_MoveItems_Browse(u8 taskId);
static void Task_MoveItems_Quantity(u8 taskId);
static void Task_MoveItems_Message(u8 taskId);

static enum Item GetListedItem(u32 side, u32 index)
{
    if (side == SIDE_PC)
        return gSaveBlock1Ptr->pcItems[sMove->slots[side][index]].itemId;
    return GetBagItemId(sMove->pocket, sMove->slots[side][index]);
}

static u16 GetListedQuantity(u32 side, u32 index)
{
    if (side == SIDE_PC)
        return gSaveBlock1Ptr->pcItems[sMove->slots[side][index]].quantity;
    return GetBagItemQuantity(sMove->pocket, sMove->slots[side][index]);
}

static void BuildLists(void)
{
    u32 i, n;

    CompactPCItems();
    for (i = 0, n = 0; i < PC_ITEMS_COUNT; i++)
    {
        if (gSaveBlock1Ptr->pcItems[i].itemId != ITEM_NONE && gSaveBlock1Ptr->pcItems[i].quantity != 0)
            sMove->slots[SIDE_PC][n++] = i;
    }
    sMove->count[SIDE_PC] = n;

    CompactItemsInBagPocket(sMove->pocket);
    for (i = 0, n = 0; i < gBagPockets[sMove->pocket].capacity && n < MAX_LIST_ITEMS; i++)
    {
        if (GetBagItemId(sMove->pocket, i) != ITEM_NONE && GetBagItemQuantity(sMove->pocket, i) != 0)
            sMove->slots[SIDE_BAG][n++] = i;
    }
    sMove->count[SIDE_BAG] = n;

    // Keep each cursor on the list and its row on screen.
    for (i = 0; i < SIDE_COUNT; i++)
    {
        if (sMove->count[i] == 0)
            sMove->cursor[i] = 0;
        else if (sMove->cursor[i] >= sMove->count[i])
            sMove->cursor[i] = sMove->count[i] - 1;
        if (sMove->cursor[i] < sMove->scroll[i])
            sMove->scroll[i] = sMove->cursor[i];
        if (sMove->cursor[i] >= sMove->scroll[i] + VISIBLE_ROWS)
            sMove->scroll[i] = sMove->cursor[i] - VISIBLE_ROWS + 1;
        if (sMove->count[i] <= VISIBLE_ROWS)
            sMove->scroll[i] = 0;
        else if (sMove->scroll[i] > sMove->count[i] - VISIBLE_ROWS)
            sMove->scroll[i] = sMove->count[i] - VISIBLE_ROWS;
    }
}

static void DrawList(u32 side)
{
    u32 windowId = sMove->windowIds[side];
    u32 widthPx = LIST_WIDTH * 8;
    const u8 *title;
    u32 row, x;

    FillWindowPixelBuffer(windowId, PIXEL_FILL(1));
    if (side == SIDE_PC)
    {
        title = sText_PCTitle;
    }
    else
    {
        StringCopy(gStringVar1, gPocketNamesStringsTable[sMove->pocket]);
        StringExpandPlaceholders(gStringVar4, sText_PocketTitle);
        title = gStringVar4;
    }
    AddTextPrinterParameterized(windowId, FONT_NORMAL, title, GetStringCenterAlignXOffset(FONT_NORMAL, title, widthPx), 1, TEXT_SKIP_DRAW, NULL);

    if (sMove->count[side] == 0)
        AddTextPrinterParameterized(windowId, FONT_NARROW, gText_NoItems, 8, 1 + ROW_HEIGHT, TEXT_SKIP_DRAW, NULL);

    for (row = 0; row < VISIBLE_ROWS && sMove->scroll[side] + row < sMove->count[side]; row++)
    {
        u32 index = sMove->scroll[side] + row;
        u32 y = 1 + ROW_HEIGHT * (row + 1);
        u32 quantityWidth;

        if (index == sMove->cursor[side] && side == sMove->side)
            AddTextPrinterParameterized(windowId, FONT_NORMAL, gText_SelectorArrow3, 0, y, TEXT_SKIP_DRAW, NULL);

        ConvertIntToDecimalStringN(gStringVar1, GetListedQuantity(side, index), STR_CONV_MODE_LEFT_ALIGN, MAX_ITEM_DIGITS);
        StringExpandPlaceholders(gStringVar4, gText_xVar1);
        quantityWidth = GetStringWidth(FONT_NARROW, gStringVar4, 0);
        AddTextPrinterParameterized(windowId, FONT_NARROW, gStringVar4, widthPx - quantityWidth - 2, y, TEXT_SKIP_DRAW, NULL);

        CopyItemName(GetListedItem(side, index), gStringVar1);
        x = 8;
        AddTextPrinterParameterized(windowId, GetFontIdToFit(gStringVar1, FONT_NARROW, 0, widthPx - x - quantityWidth - 4), gStringVar1, x, y, TEXT_SKIP_DRAW, NULL);
    }
    CopyWindowToVram(windowId, COPYWIN_FULL);
}

static void PrintMessage(const u8 *text)
{
    FillWindowPixelBuffer(0, PIXEL_FILL(1));
    AddTextPrinterParameterized(0, FONT_NORMAL, text, 0, 1, TEXT_SKIP_DRAW, NULL);
    CopyWindowToVram(0, COPYWIN_FULL);
}

static void RedrawAll(void)
{
    BuildLists();
    DrawList(SIDE_PC);
    DrawList(SIDE_BAG);
    PrintMessage(sText_Help);
}

// Bag pockets the player can move items into; Key Items can't be stored in the PC.
static enum Pocket NextPocket(enum Pocket pocket, s32 delta)
{
    do
        pocket = (pocket + POCKETS_COUNT + delta) % POCKETS_COUNT;
    while (pocket == POCKET_KEY_ITEMS);
    return pocket;
}

static u32 GetFreeSpaceForItemInPC(enum Item itemId)
{
    u32 i, space = 0;
    for (i = 0; i < PC_ITEMS_COUNT; i++)
    {
        if (gSaveBlock1Ptr->pcItems[i].itemId == ITEM_NONE || gSaveBlock1Ptr->pcItems[i].quantity == 0)
            space += MAX_PC_ITEM_CAPACITY;
        else if (gSaveBlock1Ptr->pcItems[i].itemId == itemId)
            space += MAX_PC_ITEM_CAPACITY - gSaveBlock1Ptr->pcItems[i].quantity;
    }
    return space;
}

static void ShowError(u8 taskId, const u8 *text)
{
    PlaySE(SE_FAILURE);
    PrintMessage(text);
    gTasks[taskId].func = Task_MoveItems_Message;
}

static void DoMove(u32 count)
{
    u32 side = sMove->side;
    u32 index = sMove->cursor[side];
    enum Item itemId = GetListedItem(side, index);

    if (side == SIDE_PC)
    {
        AddBagItem(itemId, count);
        RemovePCItem(sMove->slots[SIDE_PC][index], count);
        // Show the pocket the item went to.
        sMove->pocket = GetItemPocket(itemId);
    }
    else
    {
        AddPCItem(itemId, count);
        RemoveBagItem(itemId, count);
    }
    PlaySE(SE_SELECT);
    RedrawAll();
}

static void PrintQuantity(void)
{
    CopyItemName(GetListedItem(sMove->side, sMove->cursor[sMove->side]), gStringVar1);
    ConvertIntToDecimalStringN(gStringVar3, sMove->quantity, STR_CONV_MODE_LEADING_ZEROS, MAX_ITEM_DIGITS);
    StringCopy(gStringVar2, sText_Times);
    StringAppend(gStringVar2, gStringVar3);
    StringExpandPlaceholders(gStringVar4, sText_HowMany);
    PrintMessage(gStringVar4);
}

static void TryStartMove(u8 taskId)
{
    u32 side = sMove->side;
    u32 index = sMove->cursor[side];
    enum Item itemId;
    u32 space;

    if (sMove->count[side] == 0)
        return;
    itemId = GetListedItem(side, index);

    if (side == SIDE_PC)
    {
        space = GetFreeSpaceForItemInBag(itemId);
        if (space == 0)
            return ShowError(taskId, sText_NoRoomInBag);
    }
    else
    {
        if (GetItemImportance(itemId))
            return ShowError(taskId, sText_CantStoreImportant);
        space = GetFreeSpaceForItemInPC(itemId);
        if (space == 0)
            return ShowError(taskId, sText_NoRoomInPC);
    }

    sMove->maxQuantity = min(GetListedQuantity(side, index), space);
    if (sMove->maxQuantity == 1)
    {
        DoMove(1);
        return;
    }
    // Start at the whole stack so A, A moves everything.
    sMove->quantity = sMove->maxQuantity;
    PlaySE(SE_SELECT);
    PrintQuantity();
    gTasks[taskId].func = Task_MoveItems_Quantity;
}

static void Exit(u8 taskId)
{
    TaskFunc returnFunc = sMove->returnFunc;
    u32 i;

    for (i = 0; i < SIDE_COUNT; i++)
    {
        ClearStdWindowAndFrameToTransparent(sMove->windowIds[i], FALSE);
        ClearWindowTilemap(sMove->windowIds[i]);
        RemoveWindow(sMove->windowIds[i]);
    }
    ScheduleBgCopyTilemapToVram(0);
    FREE_AND_SET_NULL(sMove);
    returnFunc(taskId);
}

static void MoveCursor(s32 delta)
{
    u32 side = sMove->side;
    s32 cursor = sMove->cursor[side] + delta;

    if (sMove->count[side] == 0 || cursor < 0 || cursor >= sMove->count[side])
        return;
    PlaySE(SE_SELECT);
    sMove->cursor[side] = cursor;
    BuildLists(); // Re-clamps the scroll.
    DrawList(side);
}

static void Task_MoveItems_Browse(u8 taskId)
{
    if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        Exit(taskId);
    }
    else if (JOY_NEW(A_BUTTON))
    {
        TryStartMove(taskId);
    }
    else if (JOY_REPEAT(DPAD_UP))
    {
        MoveCursor(-1);
    }
    else if (JOY_REPEAT(DPAD_DOWN))
    {
        MoveCursor(1);
    }
    else if (JOY_NEW(DPAD_LEFT | DPAD_RIGHT))
    {
        PlaySE(SE_SELECT);
        sMove->side = JOY_NEW(DPAD_LEFT) ? SIDE_PC : SIDE_BAG;
        DrawList(SIDE_PC);
        DrawList(SIDE_BAG);
    }
    else if (JOY_NEW(L_BUTTON | R_BUTTON))
    {
        PlaySE(SE_SELECT);
        sMove->pocket = NextPocket(sMove->pocket, JOY_NEW(L_BUTTON) ? -1 : 1);
        sMove->cursor[SIDE_BAG] = 0;
        sMove->scroll[SIDE_BAG] = 0;
        BuildLists();
        DrawList(SIDE_BAG);
    }
}

static void Task_MoveItems_Quantity(u8 taskId)
{
    if (AdjustQuantityAccordingToDPadInput(&sMove->quantity, sMove->maxQuantity) == TRUE)
    {
        PrintQuantity();
    }
    else if (JOY_NEW(A_BUTTON))
    {
        DoMove(sMove->quantity);
        gTasks[taskId].func = Task_MoveItems_Browse;
    }
    else if (JOY_NEW(B_BUTTON))
    {
        PlaySE(SE_SELECT);
        PrintMessage(sText_Help);
        gTasks[taskId].func = Task_MoveItems_Browse;
    }
}

static void Task_MoveItems_Message(u8 taskId)
{
    if (JOY_NEW(A_BUTTON | B_BUTTON))
    {
        PlaySE(SE_SELECT);
        PrintMessage(sText_Help);
        gTasks[taskId].func = Task_MoveItems_Browse;
    }
}

void StartItemStorageMoveItems(u8 taskId, TaskFunc returnFunc)
{
    u32 i;

    sMove = AllocZeroed(sizeof(*sMove));
    sMove->returnFunc = returnFunc;
    sMove->side = SIDE_PC;
    sMove->pocket = POCKET_ITEMS;
    for (i = 0; i < SIDE_COUNT; i++)
    {
        sMove->windowIds[i] = AddWindow(&sListWindowTemplates[i]);
        DrawStdFrameWithCustomTileAndPalette(sMove->windowIds[i], FALSE, 0x214, 0xE);
    }
    DrawDialogueFrame(0, FALSE);
    RedrawAll();
    ScheduleBgCopyTilemapToVram(0);
    gTasks[taskId].func = Task_MoveItems_Browse;
}
