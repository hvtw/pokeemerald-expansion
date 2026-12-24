#include "global.h"
#include "field_effect.h"
#include "fldeff.h"
#include "main.h"
#include "overworld.h"
#include "strings.h"
#include "text.h"
#include "test/test.h"

// Hack: Teleport goes to any visited city, picked on Fly's map (src/fldeff_teleport.c).

TEST("Teleport: picking a city on the map teleports there instead of flying")
{
    MainCallback savedCallback2 = gMain.callback2;
    bool8 (*fieldCallback2)(void);
    void (*fieldCallback)(void);

    gFieldCallback = NULL;
    gFieldCallback2 = NULL;
    Teleport_SetChoosing(TRUE);
    EXPECT(Teleport_IsChoosing());
    ReturnToFieldFromTeleportMapSelect();
    fieldCallback2 = gFieldCallback2;
    fieldCallback = gFieldCallback;
    gFieldCallback2 = NULL;
    SetMainCallback2(savedCallback2);

    EXPECT(fieldCallback2 != NULL); // Teleport's spin.
    EXPECT(fieldCallback == NULL); // Not Fly's bird.
    EXPECT(!Teleport_IsChoosing()); // The next Fly is a normal one.
}

TEST("Teleport: the map's prompt fits its window")
{
    EXPECT_LE(GetStringWidth(FONT_NORMAL, gText_TeleportToWhere, 0), 14 * 8);
}
