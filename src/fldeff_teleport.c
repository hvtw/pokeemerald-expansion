#include "global.h"
#include "field_effect.h"
#include "field_player_avatar.h"
#include "fldeff.h"
#include "main.h"
#include "follower_npc.h"
#include "party_menu.h"
#include "overworld.h"
#include "task.h"
#include "constants/field_effects.h"

static void FieldCallback_Teleport(void);
static void StartTeleportFieldEffect(void);

// Hack: Teleport goes to any city the player has visited, picked on Fly's
// region map, instead of the last healing spot. Set while that map is open for it.
static EWRAM_DATA bool8 sChoosingDestination = FALSE;

void Teleport_SetChoosing(bool32 choosing)
{
    sChoosingDestination = choosing;
}

bool32 Teleport_IsChoosing(void)
{
    return sChoosingDestination;
}

// Called when a destination is picked on the region map, which also sets the warp.
void ReturnToFieldFromTeleportMapSelect(void)
{
    sChoosingDestination = FALSE;
    SetMainCallback2(CB2_ReturnToField);
    gFieldCallback2 = FieldCallback_PrepareFadeInForTeleport;
    gPostMenuFieldCallback = FieldCallback_Teleport;
}

bool32 SetUpFieldMove_Teleport(void)
{
    if (!CheckFollowerNPCFlag(FOLLOWER_NPC_FLAG_CAN_LEAVE_ROUTE))
        return FALSE;

    return Overworld_MapTypeAllowsTeleportAndFly(gMapHeader.mapType) == TRUE;
}

static void FieldCallback_Teleport(void)
{
    Overworld_ResetStateAfterTeleport();
    FieldEffectStart(FLDEFF_USE_TELEPORT);
    gFieldEffectArguments[0] = (u32)GetCursorSelectionMonId();
}

bool8 FldEff_UseTeleport(void)
{
    u8 taskId = CreateFieldMoveTask();
    gTasks[taskId].data[8] = (u32)StartTeleportFieldEffect >> 16;
    gTasks[taskId].data[9] = (u32)StartTeleportFieldEffect;
    SetPlayerAvatarTransitionFlags(PLAYER_AVATAR_FLAG_ON_FOOT);
    return FALSE;
}

static void StartTeleportFieldEffect(void)
{
    FieldEffectActiveListRemove(FLDEFF_USE_TELEPORT);
    FldEff_TeleportWarpOut();
}
