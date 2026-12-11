RandomDungeon_Forest_MapScripts::
	.byte 0

@ Hack: random dungeons. The floor layout is generated (src/random_dungeon.c); this
@ hollow at the foot of a tree is the way down to the next floor, or out of the
@ woods from the last floor.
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
	playse SE_EXIT
	special RandomDungeon_AdvanceFloor
	waitstate
	releaseall
	end

RandomDungeon_Forest_EventScript_HollowCancel::
	closemessage
	releaseall
	end

RandomDungeon_Forest_Text_HollowDeeper:
	.string "There's a hollow at the foot of this\n"
	.string "tree. It leads deeper into the woods.\p"
	.string "Go through?$"

RandomDungeon_Forest_Text_HollowOut:
	.string "There's a hollow at the foot of this\n"
	.string "tree. Light shines through from the\l"
	.string "other side: it leads out of the woods.\p"
	.string "Go through?$"
