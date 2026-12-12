RandomDungeon_Forest_MapScripts::
	.byte 0

@ Hack: random dungeons. The floor layout is generated (src/random_dungeon.c); this
@ hollow at the foot of a tree is the way down to the next floor, or to the
@ reward room (RandomDungeon_ForestReward) from the last floor. Walk into it (or press A facing it).
RandomDungeon_Forest_EventScript_Hollow::
	lockall
	special RandomDungeon_IsLastFloor
	goto_if_eq VAR_RESULT, TRUE, RandomDungeon_Forest_EventScript_HollowOut
	msgbox RandomDungeon_Forest_Text_HollowDeeper, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_Forest_EventScript_HollowCancel
	goto RandomDungeon_Forest_EventScript_GoThroughHollow

RandomDungeon_Forest_EventScript_HollowOut::
	msgbox RandomDungeon_Forest_Text_HollowOut, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_Forest_EventScript_HollowCancel
RandomDungeon_Forest_EventScript_GoThroughHollow::
	closemessage
	special RandomDungeon_AdvanceFloor
	waitstate
	releaseall
	end

RandomDungeon_Forest_EventScript_HollowCancel::
	closemessage
	applymovement OBJ_EVENT_ID_PLAYER, Common_Movement_FaceDown
	waitmovement 0
	releaseall
	end

RandomDungeon_Forest_Text_HollowDeeper:
	.string "There's a hollow at the foot of this\n"
	.string "tree. It leads deeper into the woods.\p"
	.string "Go through?$"

RandomDungeon_Forest_Text_HollowOut:
	.string "There's a hollow at the foot of this\n"
	.string "tree. Light shines through from the\l"
	.string "other side: it's the heart of the woods!\p"
	.string "Go through?$"

@ The cave in the rock is the way back: up a floor, arriving at that floor's
@ hollow, or out of the woods from the first floor.
RandomDungeon_Forest_EventScript_Cave::
	lockall
	special RandomDungeon_IsFirstFloor
	goto_if_eq VAR_RESULT, TRUE, RandomDungeon_Forest_EventScript_CaveOut
	msgbox RandomDungeon_Forest_Text_CaveBack, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_Forest_EventScript_CaveCancel
	goto RandomDungeon_Forest_EventScript_GoThroughCave

RandomDungeon_Forest_EventScript_CaveOut::
	msgbox RandomDungeon_Forest_Text_CaveOut, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_Forest_EventScript_CaveCancel
RandomDungeon_Forest_EventScript_GoThroughCave::
	closemessage
	special RandomDungeon_GoBack
	waitstate
	releaseall
	end

RandomDungeon_Forest_EventScript_CaveCancel::
	closemessage
	applymovement OBJ_EVENT_ID_PLAYER, Common_Movement_WalkDown
	waitmovement 0
	releaseall
	end

RandomDungeon_Forest_Text_CaveBack:
	.string "This cave leads back the way you came.\p"
	.string "Go back?$"

RandomDungeon_Forest_Text_CaveOut:
	.string "This cave leads back out of the woods.\p"
	.string "Leave the woods?$"

@ Walking into a hole in a cracked floor puzzle: the player drops out of the
@ room's field and lands back where they walked onto it, with the puzzle reset.
RandomDungeon_EventScript_PuzzleFall::
	lockall
	delay 16
	applymovement LOCALID_PLAYER, RandomDungeon_Movement_SetInvisible
	waitmovement 0
	playse SE_FALL
	delay 60
	special RandomDungeon_FallThroughFloor
	waitstate
	end

RandomDungeon_Movement_SetInvisible:
	set_invisible
	step_end

@ Item balls are generated with the floor; their items come from the dungeon's
@ table, and stay gone for the rest of the day once picked up.
RandomDungeon_EventScript_ItemBall::
	special RandomDungeon_SetItemFromLastTalked
	callstd STD_FIND_ITEM
	goto_if_eq VAR_0x8007, FALSE, RandomDungeon_EventScript_ItemBallEnd
	special RandomDungeon_MarkItemTaken
RandomDungeon_EventScript_ItemBallEnd::
	end

@ Trainers are generated with the floor; TRAINER_RANDOM_DUNGEON stands for whichever
@ one this is. The sight check uses this script too, so trainerbattle must come first.
RandomDungeon_EventScript_Trainer::
	trainerbattle_single TRAINER_RANDOM_DUNGEON, RandomDungeon_Forest_Text_TrainerIntro, RandomDungeon_Forest_Text_TrainerDefeat
	msgbox RandomDungeon_Forest_Text_TrainerPostBattle, MSGBOX_AUTOCLOSE
	end

RandomDungeon_Forest_Text_TrainerIntro:
	.string "These woods change every day, but I\n"
	.string "always find someone to battle!$"

RandomDungeon_Forest_Text_TrainerDefeat:
	.string "You know your way around\n"
	.string "the deep woods!$"

RandomDungeon_Forest_Text_TrainerPostBattle:
	.string "I'll try a new path tomorrow.\n"
	.string "Maybe it'll lead somewhere better.$"
