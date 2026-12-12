FieryPath_MapScripts::
	map_script MAP_SCRIPT_ON_TRANSITION, FieryPath_OnTransition
	.byte 0

FieryPath_OnTransition:
	call_if_unset FLAG_LANDMARK_FIERY_PATH, FieryPath_EventScript_MoveScottToFallarbor
	setflag FLAG_LANDMARK_FIERY_PATH
	end

FieryPath_EventScript_MoveScottToFallarbor::
	setflag FLAG_HIDE_VERDANTURF_TOWN_SCOTT
	clearflag FLAG_HIDE_FALLARBOR_TOWN_BATTLE_TENT_SCOTT
	return


@ Hack: random dungeons. The cave in the rock face north of the south entrance
@ leads to tunnels that are generated every day (src/random_dungeon.c).
FieryPath_EventScript_RandomDungeonEntrance::
	lockall
	msgbox FieryPath_Text_RandomDungeonEntrance, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, FieryPath_EventScript_RandomDungeonStayOut
	closemessage
	special RandomDungeon_Enter
	waitstate
	releaseall
	end

FieryPath_EventScript_RandomDungeonStayOut::
	closemessage
	applymovement OBJ_EVENT_ID_PLAYER, Common_Movement_WalkDown
	waitmovement 0
	releaseall
	end

FieryPath_Text_RandomDungeonEntrance:
	.string "Hot air blows out of a side tunnel.\n"
	.string "It winds deep into the mountain…\p"
	.string "The tunnels there shift every day.\n"
	.string "It's a randomly generated area!\p"
	.string "Go in?$"
