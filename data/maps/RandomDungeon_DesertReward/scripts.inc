@ Hack: random dungeons. The reward room at the end of the Route 111 desert dungeon: a fixed
@ chamber with today's prize, an item or a Pokémon (src/random_dungeon.c).
RandomDungeon_DesertReward_MapScripts::
	map_script MAP_SCRIPT_ON_TRANSITION, RandomDungeon_DesertReward_OnTransition
	.byte 0

RandomDungeon_DesertReward_OnTransition:
	special RandomDungeon_SetupRewardRoom
	end

RandomDungeon_DesertReward_EventScript_Item::
	special RandomDungeon_SetRewardItem
	callstd STD_FIND_ITEM
	goto_if_eq VAR_0x8007, FALSE, RandomDungeon_DesertReward_EventScript_ItemEnd
	special RandomDungeon_MarkRewardClaimed
RandomDungeon_DesertReward_EventScript_ItemEnd::
	end

@ Caught, it's claimed for the day; knocked out or run from, it's back the next
@ time the dungeon is cleared.
RandomDungeon_DesertReward_EventScript_Mon::
	lock
	faceplayer
	bufferspeciesname STR_VAR_1, VAR_TEMP_2
	playmoncry VAR_TEMP_2, CRY_MODE_ENCOUNTER
	msgbox RandomDungeon_DesertReward_Text_Mon, MSGBOX_DEFAULT
	waitmoncry
	closemessage
	@ The placeholder only makes the battle a single one; the special swaps in the reward.
	setwildbattle SPECIES_WOBBUFFET, 2
	special RandomDungeon_CreateRewardMon
	dowildbattle
	specialvar VAR_RESULT, GetBattleOutcome
	goto_if_eq VAR_RESULT, B_OUTCOME_CAUGHT, RandomDungeon_DesertReward_EventScript_MonCaught
	setflag FLAG_TEMP_3
	fadescreenswapbuffers FADE_TO_BLACK
	removeobject VAR_LAST_TALKED
	fadescreenswapbuffers FADE_FROM_BLACK
	msgbox RandomDungeon_DesertReward_Text_MonGone, MSGBOX_DEFAULT
	release
	end

RandomDungeon_DesertReward_EventScript_MonCaught::
	special RandomDungeon_MarkRewardClaimed
	removeobject VAR_LAST_TALKED
	release
	end

@ The way the player came in: back up to the last floor, at its way down.
RandomDungeon_DesertReward_EventScript_BackUp::
	lockall
	msgbox RandomDungeon_DesertReward_Text_BackUp, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_DesertReward_EventScript_BackUpCancel
	closemessage
	special RandomDungeon_ReturnFromRewardRoom
	waitstate
	releaseall
	end

RandomDungeon_DesertReward_EventScript_BackUpCancel::
	closemessage
	applymovement OBJ_EVENT_ID_PLAYER, Common_Movement_WalkDown
	waitmovement 0
	releaseall
	end

@ The room's own way out of the dungeon.
RandomDungeon_DesertReward_EventScript_Exit::
	lockall
	msgbox RandomDungeon_DesertReward_Text_Exit, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, RandomDungeon_DesertReward_EventScript_ExitCancel
	closemessage
	special RandomDungeon_LeaveRewardRoom
	waitstate
	releaseall
	end

RandomDungeon_DesertReward_EventScript_ExitCancel::
	closemessage
	applymovement OBJ_EVENT_ID_PLAYER, Common_Movement_WalkUp
	waitmovement 0
	releaseall
	end

RandomDungeon_DesertReward_Text_Mon:
	.string "A wild {STR_VAR_1} lurks in the\n"
	.string "deepest chamber of the ruins!$"

RandomDungeon_DesertReward_Text_MonGone:
	.string "The {STR_VAR_1} vanished into\n"
	.string "the sand…$"

RandomDungeon_DesertReward_Text_BackUp:
	.string "This ladder leads back up into\n"
	.string "the ruins.\p"
	.string "Go back up?$"

RandomDungeon_DesertReward_Text_Exit:
	.string "Daylight shines in. This passage\n"
	.string "leads back out to the desert.\p"
	.string "Leave the ruins?$"
