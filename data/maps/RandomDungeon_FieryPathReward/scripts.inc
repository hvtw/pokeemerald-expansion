@ Hack: random dungeons. The reward room at the end of the Fiery Path dungeon: a fixed
@ chamber with today's prize, an item or a Pokémon (src/random_dungeon.c).
RandomDungeon_FieryPathReward_MapScripts::
	map_script MAP_SCRIPT_ON_TRANSITION, RandomDungeon_FieryPathReward_OnTransition
	.byte 0

RandomDungeon_FieryPathReward_OnTransition:
	special RandomDungeon_SetupRewardRoom
	end

RandomDungeon_FieryPathReward_EventScript_Item::
	special RandomDungeon_SetRewardItem
	callstd STD_FIND_ITEM
	goto_if_eq VAR_0x8007, FALSE, RandomDungeon_FieryPathReward_EventScript_ItemEnd
	special RandomDungeon_MarkRewardClaimed
RandomDungeon_FieryPathReward_EventScript_ItemEnd::
	end

@ Caught, it's claimed for the day; knocked out or run from, it's back the next
@ time the dungeon is cleared.
RandomDungeon_FieryPathReward_EventScript_Mon::
	lock
	faceplayer
	bufferspeciesname STR_VAR_1, VAR_TEMP_2
	playmoncry VAR_TEMP_2, CRY_MODE_ENCOUNTER
	msgbox RandomDungeon_FieryPathReward_Text_Mon, MSGBOX_DEFAULT
	waitmoncry
	closemessage
	@ The placeholder only makes the battle a single one; the special swaps in the reward.
	setwildbattle SPECIES_WOBBUFFET, 2
	special RandomDungeon_CreateRewardMon
	dowildbattle
	specialvar VAR_RESULT, GetBattleOutcome
	goto_if_eq VAR_RESULT, B_OUTCOME_CAUGHT, RandomDungeon_FieryPathReward_EventScript_MonCaught
	setflag FLAG_TEMP_3
	fadescreenswapbuffers FADE_TO_BLACK
	removeobject VAR_LAST_TALKED
	fadescreenswapbuffers FADE_FROM_BLACK
	msgbox RandomDungeon_FieryPathReward_Text_MonGone, MSGBOX_DEFAULT
	release
	end

RandomDungeon_FieryPathReward_EventScript_MonCaught::
	special RandomDungeon_MarkRewardClaimed
	removeobject VAR_LAST_TALKED
	release
	end

@ The way the player came in: back up to the last floor, at its way down.
RandomDungeon_FieryPathReward_EventScript_BackUp::
	lockall
	msgbox RandomDungeon_FieryPathReward_Text_BackUp, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_FieryPathReward_EventScript_BackUpCancel
	closemessage
	special RandomDungeon_ReturnFromRewardRoom
	waitstate
	releaseall
	end

RandomDungeon_FieryPathReward_EventScript_BackUpCancel::
	closemessage
	applymovement OBJ_EVENT_ID_PLAYER, Common_Movement_WalkDown
	waitmovement 0
	releaseall
	end

@ The room's own way out of the dungeon.
RandomDungeon_FieryPathReward_EventScript_Exit::
	lockall
	msgbox RandomDungeon_FieryPathReward_Text_Exit, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_FieryPathReward_EventScript_ExitCancel
	closemessage
	special RandomDungeon_LeaveRewardRoom
	waitstate
	releaseall
	end

RandomDungeon_FieryPathReward_EventScript_ExitCancel::
	closemessage
	applymovement OBJ_EVENT_ID_PLAYER, Common_Movement_WalkDown
	waitmovement 0
	releaseall
	end

RandomDungeon_FieryPathReward_Text_Mon:
	.string "A wild {STR_VAR_1} is basking in\n"
	.string "the heat of the deepest chamber!$"

RandomDungeon_FieryPathReward_Text_MonGone:
	.string "The {STR_VAR_1} vanished into\n"
	.string "the heat haze…$"

RandomDungeon_FieryPathReward_Text_BackUp:
	.string "This cave leads back up into\n"
	.string "the tunnels.\p"
	.string "Go back up?$"

RandomDungeon_FieryPathReward_Text_Exit:
	.string "This cave leads back up to\n"
	.string "Fiery Path.\p"
	.string "Leave the tunnels?$"
