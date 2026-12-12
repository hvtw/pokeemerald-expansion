RandomDungeon_GraniteCave_MapScripts::
	.byte 0

@ Hack: random dungeons. Granite Cave's floors are generated (src/random_dungeon.c).
@ The ladder into a hole leads down a floor, or to the reward room from the last
@ floor; the ladder up leads back up a floor, or out to Steven's room from the
@ first. Both are used by stepping onto them.
RandomDungeon_GraniteCave_EventScript_LadderDown::
	lockall
	special RandomDungeon_IsLastFloor
	goto_if_eq VAR_RESULT, TRUE, RandomDungeon_GraniteCave_EventScript_LadderDownLast
	msgbox RandomDungeon_GraniteCave_Text_LadderDown, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_GraniteCave_EventScript_LadderCancel
	goto RandomDungeon_GraniteCave_EventScript_ClimbDown

RandomDungeon_GraniteCave_EventScript_LadderDownLast::
	msgbox RandomDungeon_GraniteCave_Text_LadderDownLast, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_GraniteCave_EventScript_LadderCancel
RandomDungeon_GraniteCave_EventScript_ClimbDown::
	closemessage
	special RandomDungeon_AdvanceFloor
	waitstate
	releaseall
	end

RandomDungeon_GraniteCave_EventScript_LadderCancel::
	closemessage
	applymovement OBJ_EVENT_ID_PLAYER, Common_Movement_WalkDown
	waitmovement 0
	releaseall
	end

RandomDungeon_GraniteCave_EventScript_LadderUp::
	lockall
	special RandomDungeon_IsFirstFloor
	goto_if_eq VAR_RESULT, TRUE, RandomDungeon_GraniteCave_EventScript_LadderUpOut
	msgbox RandomDungeon_GraniteCave_Text_LadderUp, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_GraniteCave_EventScript_LadderCancel
	goto RandomDungeon_GraniteCave_EventScript_ClimbUp

RandomDungeon_GraniteCave_EventScript_LadderUpOut::
	msgbox RandomDungeon_GraniteCave_Text_LadderUpOut, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_GraniteCave_EventScript_LadderCancel
RandomDungeon_GraniteCave_EventScript_ClimbUp::
	closemessage
	special RandomDungeon_GoBack
	waitstate
	releaseall
	end

@ The sight check reads this too, so trainerbattle must come first.
RandomDungeon_GraniteCave_EventScript_Trainer::
	trainerbattle_single TRAINER_RANDOM_DUNGEON, RandomDungeon_GraniteCave_Text_TrainerIntro, RandomDungeon_GraniteCave_Text_TrainerDefeat
	msgbox RandomDungeon_GraniteCave_Text_TrainerPostBattle, MSGBOX_AUTOCLOSE
	end

RandomDungeon_GraniteCave_Text_LadderDown:
	.string "A ladder leads down into the dark.\p"
	.string "Climb down?$"

RandomDungeon_GraniteCave_Text_LadderDownLast:
	.string "A ladder leads down. Something\n"
	.string "glitters at the bottom of the cave!\p"
	.string "Climb down?$"

RandomDungeon_GraniteCave_Text_LadderUp:
	.string "This ladder leads back the way\n"
	.string "you came.\p"
	.string "Go back up?$"

RandomDungeon_GraniteCave_Text_LadderUpOut:
	.string "This ladder leads back up to the\n"
	.string "room where Steven was.\p"
	.string "Leave the tunnels?$"

RandomDungeon_GraniteCave_Text_TrainerIntro:
	.string "These tunnels were different\n"
	.string "yesterday! I'm sure of it!$"

RandomDungeon_GraniteCave_Text_TrainerDefeat:
	.string "You dig deep, don't you!$"

RandomDungeon_GraniteCave_Text_TrainerPostBattle:
	.string "I'll find my way out eventually…\n"
	.string "Probably.$"

@ Every cracked tile in a puzzle room's field has been stepped on: the boulder
@ in front of the room's prize or ladder is gone (src/random_dungeon.c).
RandomDungeon_EventScript_CrackedFloorSolved::
	lockall
	playse SE_M_ROCK_THROW
	setvar VAR_0x8004, 1  @ Vertical pan
	setvar VAR_0x8005, 1  @ Horizontal pan
	setvar VAR_0x8006, 8  @ Num shakes
	setvar VAR_0x8007, 3  @ Shake delay
	special ShakeCamera
	waitstate
	msgbox RandomDungeon_GraniteCave_Text_BoulderCrumbled, MSGBOX_DEFAULT
	releaseall
	end

RandomDungeon_GraniteCave_Text_BoulderCrumbled:
	.string "The whole floor has cracked through…\p"
	.string "With a rumble, a boulder in the\n"
	.string "room crumbled away!$"
