RandomDungeon_Desert_MapScripts::
	.byte 0

@ Hack: random dungeons. The floors of the ruins under Route 111's desert are
@ generated (src/random_dungeon.c). The ladder into a hole leads down a floor, or
@ to the reward room from the last floor; the ladder up leads back up a floor, or
@ out to the desert from the first. Both are used by stepping onto them.
RandomDungeon_Desert_EventScript_LadderDown::
	lockall
	special RandomDungeon_IsLastFloor
	goto_if_eq VAR_RESULT, TRUE, RandomDungeon_Desert_EventScript_LadderDownLast
	msgbox RandomDungeon_Desert_Text_LadderDown, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_Desert_EventScript_LadderCancel
	goto RandomDungeon_Desert_EventScript_ClimbDown

RandomDungeon_Desert_EventScript_LadderDownLast::
	msgbox RandomDungeon_Desert_Text_LadderDownLast, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_Desert_EventScript_LadderCancel
RandomDungeon_Desert_EventScript_ClimbDown::
	closemessage
	special RandomDungeon_AdvanceFloor
	waitstate
	releaseall
	end

RandomDungeon_Desert_EventScript_LadderCancel::
	closemessage
	applymovement OBJ_EVENT_ID_PLAYER, Common_Movement_WalkDown
	waitmovement 0
	releaseall
	end

RandomDungeon_Desert_EventScript_LadderUp::
	lockall
	special RandomDungeon_IsFirstFloor
	goto_if_eq VAR_RESULT, TRUE, RandomDungeon_Desert_EventScript_LadderUpOut
	msgbox RandomDungeon_Desert_Text_LadderUp, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_Desert_EventScript_LadderCancel
	goto RandomDungeon_Desert_EventScript_ClimbUp

RandomDungeon_Desert_EventScript_LadderUpOut::
	msgbox RandomDungeon_Desert_Text_LadderUpOut, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_Desert_EventScript_LadderCancel
RandomDungeon_Desert_EventScript_ClimbUp::
	closemessage
	special RandomDungeon_GoBack
	waitstate
	releaseall
	end

@ The sight check reads this too, so trainerbattle must come first.
RandomDungeon_Desert_EventScript_Trainer::
	trainerbattle_single TRAINER_RANDOM_DUNGEON, RandomDungeon_Desert_Text_TrainerIntro, RandomDungeon_Desert_Text_TrainerDefeat
	msgbox RandomDungeon_Desert_Text_TrainerPostBattle, MSGBOX_AUTOCLOSE
	end

RandomDungeon_Desert_Text_LadderDown:
	.string "A ladder leads down through the\n"
	.string "sand into the dark.\p"
	.string "Climb down?$"

RandomDungeon_Desert_Text_LadderDownLast:
	.string "A ladder leads down. Something\n"
	.string "glitters at the bottom of the ruins!\p"
	.string "Climb down?$"

RandomDungeon_Desert_Text_LadderUp:
	.string "This ladder leads back the way\n"
	.string "you came.\p"
	.string "Go back up?$"

RandomDungeon_Desert_Text_LadderUpOut:
	.string "This ladder leads back up to the\n"
	.string "desert.\p"
	.string "Leave the ruins?$"

RandomDungeon_Desert_Text_TrainerIntro:
	.string "The sand shifted overnight and\n"
	.string "buried the way I came in!$"

RandomDungeon_Desert_Text_TrainerDefeat:
	.string "You've got sand in your shoes,\n"
	.string "but not in your eyes!$"

RandomDungeon_Desert_Text_TrainerPostBattle:
	.string "These ruins must have stood\n"
	.string "long before the desert came…$"

@ Quicksand drags the player a tile (gRandomDungeonVentMovement, built by
@ Quicksand_OnStep in src/random_dungeon.c).
RandomDungeon_EventScript_QuicksandPull::
	lockall
	playse SE_M_SAND_ATTACK
	applymovement LOCALID_PLAYER, gRandomDungeonVentMovement
	waitmovement 0
	releaseall
	end

@ Dragged into a sinkhole.
RandomDungeon_EventScript_QuicksandSink::
	lockall
	playse SE_M_SAND_ATTACK
	applymovement LOCALID_PLAYER, gRandomDungeonVentMovement
	waitmovement 0
	goto RandomDungeon_EventScript_Sink

@ Walking into a sinkhole: the player sinks and comes up where the room's
@ field is entered.
RandomDungeon_EventScript_Sink::
	lockall
	delay 8
	playse SE_M_SAND_TOMB
	applymovement LOCALID_PLAYER, RandomDungeon_Movement_SetInvisible
	waitmovement 0
	delay 40
	special RandomDungeon_FallThroughFloor
	waitstate
	end

RandomDungeon_EventScript_SandDune::
	msgbox RandomDungeon_Desert_Text_SandDune, MSGBOX_SIGN
	end

RandomDungeon_Desert_Text_SandDune:
	.string "A mound of loose, dry sand.\p"
	.string "It looks like it would slide a long\n"
	.string "way if someone walked into it.$"
