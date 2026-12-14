RandomDungeon_NewMauville_MapScripts::
	.byte 0

@ Hack: random dungeons. The floors of the tunnels under New Mauville are
@ generated (src/random_dungeon.c). The hatch with a ladder leads down a floor,
@ or to the reward room from the last floor; the ladder up leads back up a
@ floor, or out to New Mauville from the first. Both are used by stepping onto them.
RandomDungeon_NewMauville_EventScript_HatchDown::
	lockall
	special RandomDungeon_IsLastFloor
	goto_if_eq VAR_RESULT, TRUE, RandomDungeon_NewMauville_EventScript_HatchDownLast
	msgbox RandomDungeon_NewMauville_Text_HatchDown, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_NewMauville_EventScript_LadderCancel
	goto RandomDungeon_NewMauville_EventScript_ClimbDown

RandomDungeon_NewMauville_EventScript_HatchDownLast::
	msgbox RandomDungeon_NewMauville_Text_HatchDownLast, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_NewMauville_EventScript_LadderCancel
RandomDungeon_NewMauville_EventScript_ClimbDown::
	closemessage
	special RandomDungeon_AdvanceFloor
	waitstate
	releaseall
	end

RandomDungeon_NewMauville_EventScript_LadderCancel::
	closemessage
	applymovement OBJ_EVENT_ID_PLAYER, Common_Movement_WalkDown
	waitmovement 0
	releaseall
	end

RandomDungeon_NewMauville_EventScript_LadderUp::
	lockall
	special RandomDungeon_IsFirstFloor
	goto_if_eq VAR_RESULT, TRUE, RandomDungeon_NewMauville_EventScript_LadderUpOut
	msgbox RandomDungeon_NewMauville_Text_LadderUp, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_NewMauville_EventScript_LadderCancel
	goto RandomDungeon_NewMauville_EventScript_ClimbUp

RandomDungeon_NewMauville_EventScript_LadderUpOut::
	msgbox RandomDungeon_NewMauville_Text_LadderUpOut, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_NewMauville_EventScript_LadderCancel
RandomDungeon_NewMauville_EventScript_ClimbUp::
	closemessage
	special RandomDungeon_GoBack
	waitstate
	releaseall
	end

@ The sight check reads this too, so trainerbattle must come first.
RandomDungeon_NewMauville_EventScript_Trainer::
	trainerbattle_single TRAINER_RANDOM_DUNGEON, RandomDungeon_NewMauville_Text_TrainerIntro, RandomDungeon_NewMauville_Text_TrainerDefeat
	msgbox RandomDungeon_NewMauville_Text_TrainerPostBattle, MSGBOX_AUTOCLOSE
	end

RandomDungeon_NewMauville_Text_HatchDown:
	.string "A hatch in the floor. A ladder\n"
	.string "leads down into the dark.\p"
	.string "Climb down?$"

RandomDungeon_NewMauville_Text_HatchDownLast:
	.string "A hatch in the floor. Something\n"
	.string "hums loudly down below!\p"
	.string "Climb down?$"

RandomDungeon_NewMauville_Text_LadderUp:
	.string "This ladder leads back the way\n"
	.string "you came.\p"
	.string "Go back up?$"

RandomDungeon_NewMauville_Text_LadderUpOut:
	.string "This ladder leads back up to\n"
	.string "NEW MAUVILLE.\p"
	.string "Leave the tunnels?$"

RandomDungeon_NewMauville_Text_TrainerIntro:
	.string "These halls weren't here yesterday.\n"
	.string "I'm sure of it!$"

RandomDungeon_NewMauville_Text_TrainerDefeat:
	.string "Bzzt! That one shorted me out!$"

RandomDungeon_NewMauville_Text_TrainerPostBattle:
	.string "No wonder they stopped building\n"
	.string "up top. Who knows how deep it goes…$"

@ HM obstacles: heavy crates Strength pushes.
RandomDungeon_EventScript_HeavyCrate::
	lockall
	goto_if_set FLAG_SYS_USE_STRENGTH, RandomDungeon_EventScript_HeavyCrateStrengthOn
	checkfieldmove FIELD_MOVE_STRENGTH, TRUE
	goto_if_eq VAR_RESULT, PARTY_SIZE, RandomDungeon_EventScript_CantPushCrate
	setfieldeffectargument 0, VAR_RESULT
	msgbox RandomDungeon_Text_WantToPushCrate, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, EventScript_CancelStrength
	closemessage
	dofieldeffect FLDEFF_USE_STRENGTH
	waitstate
	goto EventScript_ActivateStrength

RandomDungeon_EventScript_CantPushCrate::
	msgbox RandomDungeon_Text_CantPushCrate, MSGBOX_DEFAULT
	releaseall
	end

RandomDungeon_EventScript_HeavyCrateStrengthOn::
	msgbox RandomDungeon_Text_StrengthOnCrate, MSGBOX_DEFAULT
	releaseall
	end

RandomDungeon_Text_WantToPushCrate:
	.string "It's a heavy steel crate, but a\n"
	.string "POKéMON may be able to push it aside.\p"
	.string "Would you like to use STRENGTH?$"

RandomDungeon_Text_CantPushCrate:
	.string "It's a heavy steel crate, but a\n"
	.string "POKéMON may be able to push it aside.$"

RandomDungeon_Text_StrengthOnCrate:
	.string "STRENGTH made it possible to move\n"
	.string "the crate around.$"
