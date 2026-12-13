RandomDungeon_FieryPath_MapScripts::
	.byte 0

@ Hack: random dungeons. The tunnels off Fiery Path are generated (src/random_dungeon.c).
@ The cave mouth in a rock face leads down a floor, or to the reward room from the
@ last floor; the cave in a lump of rock leads back up a floor, or out to Fiery
@ Path from the first. Walk into them (or press A facing the cave mouth).
RandomDungeon_FieryPath_EventScript_CaveDown::
	lockall
	special RandomDungeon_IsLastFloor
	goto_if_eq VAR_RESULT, TRUE, RandomDungeon_FieryPath_EventScript_CaveDownLast
	msgbox RandomDungeon_FieryPath_Text_CaveDown, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_FieryPath_EventScript_CaveDownCancel
	goto RandomDungeon_FieryPath_EventScript_GoDown

RandomDungeon_FieryPath_EventScript_CaveDownLast::
	msgbox RandomDungeon_FieryPath_Text_CaveDownLast, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_FieryPath_EventScript_CaveDownCancel
RandomDungeon_FieryPath_EventScript_GoDown::
	closemessage
	special RandomDungeon_AdvanceFloor
	waitstate
	releaseall
	end

RandomDungeon_FieryPath_EventScript_CaveDownCancel::
	closemessage
	applymovement OBJ_EVENT_ID_PLAYER, Common_Movement_FaceDown
	waitmovement 0
	releaseall
	end

RandomDungeon_FieryPath_EventScript_CaveBack::
	lockall
	special RandomDungeon_IsFirstFloor
	goto_if_eq VAR_RESULT, TRUE, RandomDungeon_FieryPath_EventScript_CaveOut
	msgbox RandomDungeon_FieryPath_Text_CaveBack, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_FieryPath_EventScript_CaveBackCancel
	goto RandomDungeon_FieryPath_EventScript_GoBack

RandomDungeon_FieryPath_EventScript_CaveOut::
	msgbox RandomDungeon_FieryPath_Text_CaveOut, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_FieryPath_EventScript_CaveBackCancel
RandomDungeon_FieryPath_EventScript_GoBack::
	closemessage
	special RandomDungeon_GoBack
	waitstate
	releaseall
	end

RandomDungeon_FieryPath_EventScript_CaveBackCancel::
	closemessage
	applymovement OBJ_EVENT_ID_PLAYER, Common_Movement_WalkDown
	waitmovement 0
	releaseall
	end

@ The sight check reads this too, so trainerbattle must come first.
RandomDungeon_FieryPath_EventScript_Trainer::
	trainerbattle_single TRAINER_RANDOM_DUNGEON, RandomDungeon_FieryPath_Text_TrainerIntro, RandomDungeon_FieryPath_Text_TrainerDefeat
	msgbox RandomDungeon_FieryPath_Text_TrainerPostBattle, MSGBOX_AUTOCLOSE
	end

RandomDungeon_FieryPath_Text_CaveDown:
	.string "Hot air blows up out of this cave.\n"
	.string "It leads deeper into the mountain.\p"
	.string "Go down?$"

RandomDungeon_FieryPath_Text_CaveDownLast:
	.string "Hot air blows up out of this cave.\n"
	.string "Something glows red at the bottom!\p"
	.string "Go down?$"

RandomDungeon_FieryPath_Text_CaveBack:
	.string "This cave leads back the way\n"
	.string "you came.\p"
	.string "Go back up?$"

RandomDungeon_FieryPath_Text_CaveOut:
	.string "This cave leads back up to\n"
	.string "Fiery Path.\p"
	.string "Leave the tunnels?$"

RandomDungeon_FieryPath_Text_TrainerIntro:
	.string "Whew, it's hot down here!\n"
	.string "Let's see if your battling is too!$"

RandomDungeon_FieryPath_Text_TrainerDefeat:
	.string "I got burned!$"

RandomDungeon_FieryPath_Text_TrainerPostBattle:
	.string "These tunnels run different every\n"
	.string "day. The mountain must be shifting…$"

@ Stepping onto a steam vent in a puzzle room: the player is blasted on in the
@ way they were walking until something stops them (the slides are filled in by
@ src/random_dungeon.c).
RandomDungeon_EventScript_VentBlast::
	lockall
	playse SE_M_MIST
	applymovement LOCALID_PLAYER, gRandomDungeonVentMovement
	waitmovement 0
	releaseall
	end

@ Standing on crust as it melts: a hop off the heat, back to the way in.
RandomDungeon_EventScript_CrustMelt::
	lockall
	playse SE_M_FLAME_WHEEL
	applymovement LOCALID_PLAYER, RandomDungeon_Movement_LavaHop
	waitmovement 0
	special RandomDungeon_FallThroughFloor
	waitstate
	end

RandomDungeon_Movement_LavaHop:
	jump_in_place_down
	jump_in_place_down
	step_end
