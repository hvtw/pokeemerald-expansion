TrainerHill_Entrance_MapScripts::
	map_script MAP_SCRIPT_ON_RESUME, TrainerHill_Entrance_OnResume
	map_script MAP_SCRIPT_ON_RETURN_TO_FIELD, TrainerHill_Entrance_OnReturn
	map_script MAP_SCRIPT_ON_TRANSITION, TrainerHill_Entrance_OnTransition
	map_script MAP_SCRIPT_ON_LOAD, TrainerHill_Entrance_OnLoad
	map_script MAP_SCRIPT_ON_FRAME_TABLE, TrainerHill_Entrance_OnFrame
	.byte 0

TrainerHill_Entrance_OnTransition:
	setflag FLAG_LANDMARK_TRAINER_HILL
	getplayerxy VAR_TEMP_D, VAR_RESULT
	end

@ Unused
TrainerHill_Entrance_OnWarp:
	end

TrainerHill_Entrance_OnResume:
	trainerhill_resumetimer
	setvar VAR_TEMP_0, 0
	trainerhill_getusingereader
	goto_if_eq VAR_RESULT, FALSE, TrainerHill_Entrance_EventScript_TryFaceAttendant  @ VAR_RESULT always FALSE here
	setobjectxy LOCALID_PLAYER, 9, 6
	applymovement LOCALID_PLAYER, TrainerHill_Entrance_Movement_PlayerFaceAttendant
	end

TrainerHill_Entrance_EventScript_TryFaceAttendant::
	trainerhill_getwon
	goto_if_eq VAR_RESULT, TRUE, TrainerHill_Entrance_EventScript_PlayerDontFaceAttendant
	applymovement LOCALID_PLAYER, TrainerHill_Entrance_Movement_PlayerFaceAttendant
	end

TrainerHill_Entrance_EventScript_PlayerDontFaceAttendant::
	end

TrainerHill_Entrance_OnReturn:
	addobject LOCALID_TRAINER_HILL_NURSE
	addobject LOCALID_TRAINER_HILL_ATTENDANT
	end

TrainerHill_Entrance_OnLoad:
	call_if_eq VAR_TEMP_D, 17, TrainerHill_Entrance_EventScript_OpenCounterDoor
	end

TrainerHill_Entrance_EventScript_OpenCounterDoor::
	setmetatile 17, 10, METATILE_TrainerHill_GreenFloorTile, FALSE
	return

TrainerHill_Entrance_OnFrame:
	map_script_2 VAR_TEMP_0, 0, TrainerHill_Entrance_EventScript_ExitChallenge
	map_script_2 VAR_TEMP_D, 17, TrainerHill_Entrance_EventScript_ExitElevator
	map_script_2 VAR_TEMP_5, 1, TrainerHill_Entrance_EventScript_EntryTrigger
	map_script_2 VAR_TEMP_1, 1, TrainerHill_EventScript_WarpToEntranceCounter
	.2byte 0

TrainerHill_Entrance_EventScript_ExitElevator::
	lockall
	applymovement LOCALID_PLAYER, TrainerHill_Entrance_Movement_PlayerExitElevator
	waitmovement 0
	setmetatile 17, 10, METATILE_TrainerHill_CounterDoor, TRUE
	special DrawWholeMapView
	playse SE_CLICK
	waitse
	setvar VAR_TEMP_D, 0
	releaseall
	end

TrainerHill_Entrance_EventScript_ExitChallenge::
	setvar VAR_TEMP_0, 1
	trainerhill_getstatus
	switch VAR_RESULT
	case TRAINER_HILL_PLAYER_STATUS_LOST, TrainerHill_Entrance_EventScript_ExitChallengeLost
	case TRAINER_HILL_PLAYER_STATUS_ECARD_SCANNED, TrainerHill_Entrance_EventScript_ExitChallengeECard
	case TRAINER_HILL_PLAYER_STATUS_NORMAL, TrainerHill_Entrance_EventScript_EndExitChallenge

TrainerHill_Entrance_EventScript_ExitChallengeLost::
	lockall
	applymovement LOCALID_PLAYER, TrainerHill_Entrance_Movement_PlayerFaceAttendant
	msgbox TrainerHill_Entrance_Text_TooBadTremendousEffort, MSGBOX_DEFAULT
	goto TrainerHill_Entrance_EventScript_PlayerExitChallenge

TrainerHill_Entrance_EventScript_ExitChallengeECard::
	lockall
	applymovement LOCALID_PLAYER, TrainerHill_Entrance_Movement_PlayerFaceAttendant
	msgbox TrainerHill_Entrance_Text_MovedReceptionHereForSwitch, MSGBOX_DEFAULT
TrainerHill_Entrance_EventScript_PlayerExitChallenge::
	closemessage
	applymovement LOCALID_PLAYER, TrainerHill_Entrance_Movement_PushPlayerBackFromCounter
	waitmovement 0
	setvar VAR_TRAINER_HILL_IS_ACTIVE, 0
	special HealPlayerParty
	callnative UpdateFollowingPokemon
	releaseall
TrainerHill_Entrance_EventScript_EndExitChallenge::
	end

TrainerHill_Entrance_EventScript_Nurse::
	setvar VAR_0x800B, LOCALID_TRAINER_HILL_NURSE
	call Common_EventScript_PkmnCenterNurse
	waitmessage
	waitbuttonpress
	release
	end

TrainerHill_Entrance_EventScript_Attendant::
	lock
	faceplayer
	@ Hack: training shop.
	msgbox TrainerHill_Entrance_Text_TrainingShopWelcome, MSGBOX_DEFAULT
	release
	end

TrainerHill_Entrance_EventScript_AttendantChallenge::
	trainerhill_inchallenge
	goto_if_eq VAR_RESULT, FALSE, TrainerHill_Entrance_EventScript_ThanksForPlaying
	msgbox TrainerHill_Entrance_Text_HopeYouGiveItYourBest, MSGBOX_DEFAULT
	goto TrainerHill_Entrance_EventScript_AttendantEnd

TrainerHill_Entrance_EventScript_ThanksForPlaying::
	msgbox TrainerHill_Entrance_Text_ThankYouForPlaying, MSGBOX_DEFAULT
TrainerHill_Entrance_EventScript_AttendantEnd::
	release
	end

TrainerHill_Entrance_EventScript_EntryTrigger::
	lockall
	applymovement LOCALID_PLAYER, TrainerHill_Entrance_Movement_PlayerFaceAttendant
	@ Hack: the Hill challenge is closed while the building is a training shop.
	goto TrainerHill_Entrance_EventScript_Closed
	goto_if_unset FLAG_SYS_GAME_CLEAR, TrainerHill_Entrance_EventScript_Closed
	msgbox TrainerHill_Entrance_Text_WelcomeToTrainerHill, MSGBOX_DEFAULT
	trainerhill_getsaved
	call_if_eq VAR_RESULT, FALSE, TrainerHill_Entrance_EventScript_SaveGame
	trainerhill_allfloorsused
	goto_if_eq VAR_RESULT, TRUE, TrainerHill_Entrance_EventScript_AllFloorsUsed
	msgbox TrainerHill_Entrance_Text_TrainersUpToFloorX, MSGBOX_DEFAULT
	goto TrainerHill_Entrance_EventScript_AskChallengeTrainers

TrainerHill_Entrance_EventScript_AllFloorsUsed::
	msgbox TrainerHill_Entrance_Text_TrainersInEveryRoom, MSGBOX_DEFAULT
TrainerHill_Entrance_EventScript_AskChallengeTrainers::
	message TrainerHill_Entrance_Text_LikeToChallengeTrainers
	waitmessage
	multichoice 15, 6, MULTI_YESNOINFO, FALSE
	switch VAR_RESULT
	case 0, TrainerHill_Entrance_EventScript_ChooseChallenge
	case 1, TrainerHill_Entrance_EventScript_CancelEntry
	case 2, TrainerHill_Entrance_EventScript_Info
	case MULTI_B_PRESSED, TrainerHill_Entrance_EventScript_CancelEntry
	end

TrainerHill_Entrance_EventScript_Info::
	msgbox TrainerHill_Entrance_Text_ExplainTrainerHill, MSGBOX_DEFAULT
	goto TrainerHill_Entrance_EventScript_AskChallengeTrainers
	end

TrainerHill_Entrance_EventScript_ChooseChallenge::
	multichoice 13, 2, MULTI_TAG_MATCH_TYPE, FALSE
	switch VAR_RESULT
	case 4, TrainerHill_Entrance_EventScript_CancelEntry
	case MULTI_B_PRESSED, TrainerHill_Entrance_EventScript_CancelEntry
	trainerhill_setmode VAR_RESULT
	setvar VAR_TRAINER_HILL_IS_ACTIVE, 1
	setvar VAR_TEMP_5, 0
	special HealPlayerParty
	callnative UpdateFollowingPokemon
	msgbox TrainerHill_Entrance_Text_TimeProgessGetSetGo, MSGBOX_DEFAULT
	trainerhill_start
	releaseall
	end

TrainerHill_Entrance_EventScript_CancelEntry::
	setvar VAR_TEMP_5, 0
	msgbox TrainerHill_Entrance_Text_PleaseVisitUsAgain, MSGBOX_DEFAULT
	closemessage
	applymovement LOCALID_PLAYER, TrainerHill_Entrance_Movement_PushPlayerBackFromCounter
	waitmovement 0
	releaseall
	end

TrainerHill_Entrance_EventScript_SaveGame::
	msgbox TrainerHill_Entrance_Text_SaveGameBeforeEnter, MSGBOX_DEFAULT
	trainerhill_setsaved
	setvar VAR_TEMP_5, 1
	call Common_EventScript_SaveGame
	goto_if_eq VAR_RESULT, FALSE, TrainerHill_Entrance_EventScript_SaveFailed
	trainerhill_setsaved
	return

TrainerHill_Entrance_EventScript_SaveFailed::
	trainerhill_clearsaved
	goto TrainerHill_Entrance_EventScript_CancelEntry
	end

TrainerHill_Entrance_EventScript_Closed::
	msgbox TrainerHill_Entrance_Text_StillGettingReady, MSGBOX_DEFAULT
	closemessage
	applymovement LOCALID_PLAYER, TrainerHill_Entrance_Movement_PushPlayerBackFromCounter
	waitmovement 0
	releaseall
	end

TrainerHill_Entrance_Movement_PlayerFaceAttendant:
	face_right
	step_end

TrainerHill_Entrance_Movement_PushPlayerBackFromCounter:
	walk_down
	step_end

@ Unused
TrainerHill_Entrance_Movement_FaceUp:
	face_up
	step_end

TrainerHill_Entrance_Movement_PlayerExitElevator:
	walk_down
	walk_down
	step_end

TrainerHill_Entrance_EventScript_Records::
	lockall
	fadescreen FADE_TO_BLACK
	setvar VAR_0x8004, 0
	special ShowTrainerHillRecords
	releaseall
	end

TrainerHill_Entrance_EventScript_Clerk::
	lock
	faceplayer
	message gText_HowMayIServeYou
	waitmessage
	pokemart TrainerHill_Entrance_Pokemart_Training
	msgbox gText_PleaseComeAgain, MSGBOX_DEFAULT
	release
	end

	.align 2
TrainerHill_Entrance_Pokemart_Training:
	.2byte ITEM_POWER_WEIGHT
	.2byte ITEM_POWER_BRACER
	.2byte ITEM_POWER_BELT
	.2byte ITEM_POWER_LENS
	.2byte ITEM_POWER_BAND
	.2byte ITEM_POWER_ANKLET
	.2byte ITEM_HP_UP
	.2byte ITEM_PROTEIN
	.2byte ITEM_IRON
	.2byte ITEM_CALCIUM
	.2byte ITEM_ZINC
	.2byte ITEM_CARBOS
	.2byte ITEM_POMEG_BERRY
	.2byte ITEM_KELPSY_BERRY
	.2byte ITEM_QUALOT_BERRY
	.2byte ITEM_HONDEW_BERRY
	.2byte ITEM_GREPA_BERRY
	.2byte ITEM_TAMATO_BERRY
	pokemartlistend

@ The TMs on sale grow with the player's badge count; each list includes the
@ earlier tiers so stronger TMs (Thunderbolt, Ice Beam...) wait for 6 badges.
TrainerHill_Entrance_EventScript_TMClerk::
	lock
	faceplayer
	message gText_HowMayIServeYou
	waitmessage
	goto_if_set FLAG_BADGE08_GET, TrainerHill_Entrance_EventScript_TMs8
	goto_if_set FLAG_BADGE06_GET, TrainerHill_Entrance_EventScript_TMs6
	goto_if_set FLAG_BADGE05_GET, TrainerHill_Entrance_EventScript_TMs5
	goto_if_set FLAG_BADGE04_GET, TrainerHill_Entrance_EventScript_TMs4
	goto_if_set FLAG_BADGE03_GET, TrainerHill_Entrance_EventScript_TMs3
	pokemart TrainerHill_Entrance_Pokemart_TMs0
	goto TrainerHill_Entrance_EventScript_TMClerkEnd

TrainerHill_Entrance_EventScript_TMs3::
	pokemart TrainerHill_Entrance_Pokemart_TMs3
	goto TrainerHill_Entrance_EventScript_TMClerkEnd

TrainerHill_Entrance_EventScript_TMs4::
	pokemart TrainerHill_Entrance_Pokemart_TMs4
	goto TrainerHill_Entrance_EventScript_TMClerkEnd

TrainerHill_Entrance_EventScript_TMs5::
	pokemart TrainerHill_Entrance_Pokemart_TMs5
	goto TrainerHill_Entrance_EventScript_TMClerkEnd

TrainerHill_Entrance_EventScript_TMs6::
	pokemart TrainerHill_Entrance_Pokemart_TMs6
	goto TrainerHill_Entrance_EventScript_TMClerkEnd

TrainerHill_Entrance_EventScript_TMs8::
	pokemart TrainerHill_Entrance_Pokemart_TMs8
TrainerHill_Entrance_EventScript_TMClerkEnd::
	msgbox gText_PleaseComeAgain, MSGBOX_DEFAULT
	release
	end

	.align 2
TrainerHill_Entrance_Pokemart_TMs0:
	.2byte ITEM_TM_HIDDEN_POWER
	.2byte ITEM_TM_SECRET_POWER
	.2byte ITEM_TM_PROTECT
	.2byte ITEM_TM_DOUBLE_TEAM
	.2byte ITEM_TM_REST
	.2byte ITEM_TM_ATTRACT
	.2byte ITEM_TM_ROAR
	.2byte ITEM_TM_THIEF
	.2byte ITEM_TM_WATER_PULSE
	.2byte ITEM_TM_BULLET_SEED
	.2byte ITEM_TM_ROCK_TOMB
	.2byte ITEM_TM_STEEL_WING
	.2byte ITEM_TM_SHOCK_WAVE
	pokemartlistend

	.align 2
TrainerHill_Entrance_Pokemart_TMs3:
	.2byte ITEM_TM_HIDDEN_POWER
	.2byte ITEM_TM_SECRET_POWER
	.2byte ITEM_TM_PROTECT
	.2byte ITEM_TM_DOUBLE_TEAM
	.2byte ITEM_TM_REST
	.2byte ITEM_TM_ATTRACT
	.2byte ITEM_TM_ROAR
	.2byte ITEM_TM_THIEF
	.2byte ITEM_TM_WATER_PULSE
	.2byte ITEM_TM_BULLET_SEED
	.2byte ITEM_TM_ROCK_TOMB
	.2byte ITEM_TM_STEEL_WING
	.2byte ITEM_TM_SHOCK_WAVE
	.2byte ITEM_TM_AERIAL_ACE
	.2byte ITEM_TM_BRICK_BREAK
	.2byte ITEM_TM_DIG
	.2byte ITEM_TM_FACADE
	.2byte ITEM_TM_TOXIC
	.2byte ITEM_TM_TAUNT
	.2byte ITEM_TM_TORMENT
	.2byte ITEM_TM_REFLECT
	.2byte ITEM_TM_LIGHT_SCREEN
	.2byte ITEM_TM_SAFEGUARD
	.2byte ITEM_TM_SNATCH
	.2byte ITEM_TM_SKILL_SWAP
	pokemartlistend

	.align 2
TrainerHill_Entrance_Pokemart_TMs4:
	.2byte ITEM_TM_HIDDEN_POWER
	.2byte ITEM_TM_SECRET_POWER
	.2byte ITEM_TM_PROTECT
	.2byte ITEM_TM_DOUBLE_TEAM
	.2byte ITEM_TM_REST
	.2byte ITEM_TM_ATTRACT
	.2byte ITEM_TM_ROAR
	.2byte ITEM_TM_THIEF
	.2byte ITEM_TM_WATER_PULSE
	.2byte ITEM_TM_BULLET_SEED
	.2byte ITEM_TM_ROCK_TOMB
	.2byte ITEM_TM_STEEL_WING
	.2byte ITEM_TM_SHOCK_WAVE
	.2byte ITEM_TM_AERIAL_ACE
	.2byte ITEM_TM_BRICK_BREAK
	.2byte ITEM_TM_DIG
	.2byte ITEM_TM_FACADE
	.2byte ITEM_TM_TOXIC
	.2byte ITEM_TM_TAUNT
	.2byte ITEM_TM_TORMENT
	.2byte ITEM_TM_REFLECT
	.2byte ITEM_TM_LIGHT_SCREEN
	.2byte ITEM_TM_SAFEGUARD
	.2byte ITEM_TM_SNATCH
	.2byte ITEM_TM_SKILL_SWAP
	.2byte ITEM_TM_SUNNY_DAY
	.2byte ITEM_TM_RAIN_DANCE
	.2byte ITEM_TM_SANDSTORM
	.2byte ITEM_TM_HAIL
	pokemartlistend

	.align 2
TrainerHill_Entrance_Pokemart_TMs5:
	.2byte ITEM_TM_HIDDEN_POWER
	.2byte ITEM_TM_SECRET_POWER
	.2byte ITEM_TM_PROTECT
	.2byte ITEM_TM_DOUBLE_TEAM
	.2byte ITEM_TM_REST
	.2byte ITEM_TM_ATTRACT
	.2byte ITEM_TM_ROAR
	.2byte ITEM_TM_THIEF
	.2byte ITEM_TM_WATER_PULSE
	.2byte ITEM_TM_BULLET_SEED
	.2byte ITEM_TM_ROCK_TOMB
	.2byte ITEM_TM_STEEL_WING
	.2byte ITEM_TM_SHOCK_WAVE
	.2byte ITEM_TM_AERIAL_ACE
	.2byte ITEM_TM_BRICK_BREAK
	.2byte ITEM_TM_DIG
	.2byte ITEM_TM_FACADE
	.2byte ITEM_TM_TOXIC
	.2byte ITEM_TM_TAUNT
	.2byte ITEM_TM_TORMENT
	.2byte ITEM_TM_REFLECT
	.2byte ITEM_TM_LIGHT_SCREEN
	.2byte ITEM_TM_SAFEGUARD
	.2byte ITEM_TM_SNATCH
	.2byte ITEM_TM_SKILL_SWAP
	.2byte ITEM_TM_SUNNY_DAY
	.2byte ITEM_TM_RAIN_DANCE
	.2byte ITEM_TM_SANDSTORM
	.2byte ITEM_TM_HAIL
	.2byte ITEM_TM_BULK_UP
	.2byte ITEM_TM_CALM_MIND
	.2byte ITEM_TM_GIGA_DRAIN
	.2byte ITEM_TM_RETURN
	.2byte ITEM_TM_FRUSTRATION
	pokemartlistend

	.align 2
TrainerHill_Entrance_Pokemart_TMs6:
	.2byte ITEM_TM_HIDDEN_POWER
	.2byte ITEM_TM_SECRET_POWER
	.2byte ITEM_TM_PROTECT
	.2byte ITEM_TM_DOUBLE_TEAM
	.2byte ITEM_TM_REST
	.2byte ITEM_TM_ATTRACT
	.2byte ITEM_TM_ROAR
	.2byte ITEM_TM_THIEF
	.2byte ITEM_TM_WATER_PULSE
	.2byte ITEM_TM_BULLET_SEED
	.2byte ITEM_TM_ROCK_TOMB
	.2byte ITEM_TM_STEEL_WING
	.2byte ITEM_TM_SHOCK_WAVE
	.2byte ITEM_TM_AERIAL_ACE
	.2byte ITEM_TM_BRICK_BREAK
	.2byte ITEM_TM_DIG
	.2byte ITEM_TM_FACADE
	.2byte ITEM_TM_TOXIC
	.2byte ITEM_TM_TAUNT
	.2byte ITEM_TM_TORMENT
	.2byte ITEM_TM_REFLECT
	.2byte ITEM_TM_LIGHT_SCREEN
	.2byte ITEM_TM_SAFEGUARD
	.2byte ITEM_TM_SNATCH
	.2byte ITEM_TM_SKILL_SWAP
	.2byte ITEM_TM_SUNNY_DAY
	.2byte ITEM_TM_RAIN_DANCE
	.2byte ITEM_TM_SANDSTORM
	.2byte ITEM_TM_HAIL
	.2byte ITEM_TM_BULK_UP
	.2byte ITEM_TM_CALM_MIND
	.2byte ITEM_TM_GIGA_DRAIN
	.2byte ITEM_TM_RETURN
	.2byte ITEM_TM_FRUSTRATION
	.2byte ITEM_TM_THUNDERBOLT
	.2byte ITEM_TM_ICE_BEAM
	.2byte ITEM_TM_FLAMETHROWER
	.2byte ITEM_TM_PSYCHIC
	.2byte ITEM_TM_SHADOW_BALL
	.2byte ITEM_TM_SLUDGE_BOMB
	.2byte ITEM_TM_DRAGON_CLAW
	.2byte ITEM_TM_IRON_TAIL
	pokemartlistend

	.align 2
TrainerHill_Entrance_Pokemart_TMs8:
	.2byte ITEM_TM_HIDDEN_POWER
	.2byte ITEM_TM_SECRET_POWER
	.2byte ITEM_TM_PROTECT
	.2byte ITEM_TM_DOUBLE_TEAM
	.2byte ITEM_TM_REST
	.2byte ITEM_TM_ATTRACT
	.2byte ITEM_TM_ROAR
	.2byte ITEM_TM_THIEF
	.2byte ITEM_TM_WATER_PULSE
	.2byte ITEM_TM_BULLET_SEED
	.2byte ITEM_TM_ROCK_TOMB
	.2byte ITEM_TM_STEEL_WING
	.2byte ITEM_TM_SHOCK_WAVE
	.2byte ITEM_TM_AERIAL_ACE
	.2byte ITEM_TM_BRICK_BREAK
	.2byte ITEM_TM_DIG
	.2byte ITEM_TM_FACADE
	.2byte ITEM_TM_TOXIC
	.2byte ITEM_TM_TAUNT
	.2byte ITEM_TM_TORMENT
	.2byte ITEM_TM_REFLECT
	.2byte ITEM_TM_LIGHT_SCREEN
	.2byte ITEM_TM_SAFEGUARD
	.2byte ITEM_TM_SNATCH
	.2byte ITEM_TM_SKILL_SWAP
	.2byte ITEM_TM_SUNNY_DAY
	.2byte ITEM_TM_RAIN_DANCE
	.2byte ITEM_TM_SANDSTORM
	.2byte ITEM_TM_HAIL
	.2byte ITEM_TM_BULK_UP
	.2byte ITEM_TM_CALM_MIND
	.2byte ITEM_TM_GIGA_DRAIN
	.2byte ITEM_TM_RETURN
	.2byte ITEM_TM_FRUSTRATION
	.2byte ITEM_TM_THUNDERBOLT
	.2byte ITEM_TM_ICE_BEAM
	.2byte ITEM_TM_FLAMETHROWER
	.2byte ITEM_TM_PSYCHIC
	.2byte ITEM_TM_SHADOW_BALL
	.2byte ITEM_TM_SLUDGE_BOMB
	.2byte ITEM_TM_DRAGON_CLAW
	.2byte ITEM_TM_IRON_TAIL
	.2byte ITEM_TM_EARTHQUAKE
	.2byte ITEM_TM_THUNDER
	.2byte ITEM_TM_BLIZZARD
	.2byte ITEM_TM_FIRE_BLAST
	.2byte ITEM_TM_OVERHEAT
	.2byte ITEM_TM_SOLAR_BEAM
	.2byte ITEM_TM_FOCUS_PUNCH
	.2byte ITEM_TM_HYPER_BEAM
	pokemartlistend

TrainerHill_Entrance_EventScript_EVTrainerHP::
	lock
	faceplayer
	msgbox TrainerHill_Entrance_Text_EVTrainerHP, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, TrainerHill_Entrance_EventScript_EVTrainerDecline
	@ Clear the flag first so this trainer can be fought again and again.
	cleartrainerflag TRAINER_EV_HP
	trainerbattle_no_intro TRAINER_EV_HP, TrainerHill_Entrance_Text_EVTrainerDefeat
	msgbox TrainerHill_Entrance_Text_EVTrainerComeBack, MSGBOX_DEFAULT
	release
	end

TrainerHill_Entrance_EventScript_EVTrainerAttack::
	lock
	faceplayer
	msgbox TrainerHill_Entrance_Text_EVTrainerAttack, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, TrainerHill_Entrance_EventScript_EVTrainerDecline
	@ Clear the flag first so this trainer can be fought again and again.
	cleartrainerflag TRAINER_EV_ATTACK
	trainerbattle_no_intro TRAINER_EV_ATTACK, TrainerHill_Entrance_Text_EVTrainerDefeat
	msgbox TrainerHill_Entrance_Text_EVTrainerComeBack, MSGBOX_DEFAULT
	release
	end

TrainerHill_Entrance_EventScript_EVTrainerDefense::
	lock
	faceplayer
	msgbox TrainerHill_Entrance_Text_EVTrainerDefense, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, TrainerHill_Entrance_EventScript_EVTrainerDecline
	@ Clear the flag first so this trainer can be fought again and again.
	cleartrainerflag TRAINER_EV_DEFENSE
	trainerbattle_no_intro TRAINER_EV_DEFENSE, TrainerHill_Entrance_Text_EVTrainerDefeat
	msgbox TrainerHill_Entrance_Text_EVTrainerComeBack, MSGBOX_DEFAULT
	release
	end

TrainerHill_Entrance_EventScript_EVTrainerSpAttack::
	lock
	faceplayer
	msgbox TrainerHill_Entrance_Text_EVTrainerSpAttack, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, TrainerHill_Entrance_EventScript_EVTrainerDecline
	@ Clear the flag first so this trainer can be fought again and again.
	cleartrainerflag TRAINER_EV_SP_ATTACK
	trainerbattle_no_intro TRAINER_EV_SP_ATTACK, TrainerHill_Entrance_Text_EVTrainerDefeat
	msgbox TrainerHill_Entrance_Text_EVTrainerComeBack, MSGBOX_DEFAULT
	release
	end

TrainerHill_Entrance_EventScript_EVTrainerSpDefense::
	lock
	faceplayer
	msgbox TrainerHill_Entrance_Text_EVTrainerSpDefense, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, TrainerHill_Entrance_EventScript_EVTrainerDecline
	@ Clear the flag first so this trainer can be fought again and again.
	cleartrainerflag TRAINER_EV_SP_DEFENSE
	trainerbattle_no_intro TRAINER_EV_SP_DEFENSE, TrainerHill_Entrance_Text_EVTrainerDefeat
	msgbox TrainerHill_Entrance_Text_EVTrainerComeBack, MSGBOX_DEFAULT
	release
	end

TrainerHill_Entrance_EventScript_EVTrainerSpeed::
	lock
	faceplayer
	msgbox TrainerHill_Entrance_Text_EVTrainerSpeed, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, TrainerHill_Entrance_EventScript_EVTrainerDecline
	@ Clear the flag first so this trainer can be fought again and again.
	cleartrainerflag TRAINER_EV_SPEED
	trainerbattle_no_intro TRAINER_EV_SPEED, TrainerHill_Entrance_Text_EVTrainerDefeat
	msgbox TrainerHill_Entrance_Text_EVTrainerComeBack, MSGBOX_DEFAULT
	release
	end

@ Hack: paid EV training (src/ev_training.c). VAR_0x8004 = party slot,
@ VAR_0x8005 = stat, VAR_0x8006 = EVs requested, then EVs bought.
TrainerHill_Entrance_EventScript_TrainingRoom::
	lock
	faceplayer
	msgbox TrainerHill_Entrance_Text_TrainingRoomIntro, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, TrainerHill_Entrance_EventScript_TrainingRoomEnd
	msgbox TrainerHill_Entrance_Text_TrainingRoomWhichMon, MSGBOX_DEFAULT
	special ChoosePartyMon
	goto_if_ge VAR_0x8004, PARTY_SIZE, TrainerHill_Entrance_EventScript_TrainingRoomEnd
	message TrainerHill_Entrance_Text_TrainingRoomWhichStat
	waitmessage
	dynmultipush TrainerHill_Entrance_Text_StatHP, STAT_HP
	dynmultipush TrainerHill_Entrance_Text_StatAttack, STAT_ATK
	dynmultipush TrainerHill_Entrance_Text_StatDefense, STAT_DEF
	dynmultipush TrainerHill_Entrance_Text_StatSpAtk, STAT_SPATK
	dynmultipush TrainerHill_Entrance_Text_StatSpDef, STAT_SPDEF
	dynmultipush TrainerHill_Entrance_Text_StatSpeed, STAT_SPEED
	dynmultistack 0, 0, FALSE, 6, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	goto_if_eq VAR_RESULT, MULTI_B_PRESSED, TrainerHill_Entrance_EventScript_TrainingRoomEnd
	copyvar VAR_0x8005, VAR_RESULT
	message TrainerHill_Entrance_Text_TrainingRoomHowMany
	waitmessage
	dynmultipush TrainerHill_Entrance_Text_Amount4, 4
	dynmultipush TrainerHill_Entrance_Text_Amount10, 10
	dynmultipush TrainerHill_Entrance_Text_Amount25, 25
	dynmultipush TrainerHill_Entrance_Text_Amount50, 50
	dynmultipush TrainerHill_Entrance_Text_Amount100, 100
	dynmultipush TrainerHill_Entrance_Text_AmountMax, EV_TRAINING_AMOUNT_MAX
	dynmultistack 0, 0, FALSE, 6, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	goto_if_eq VAR_RESULT, MULTI_B_PRESSED, TrainerHill_Entrance_EventScript_TrainingRoomEnd
	copyvar VAR_0x8006, VAR_RESULT
	special EVTraining_Prepare
	switch VAR_RESULT
	case EV_TRAINING_EGG, TrainerHill_Entrance_EventScript_TrainingRoomEgg
	case EV_TRAINING_LEVEL_TOO_LOW, TrainerHill_Entrance_EventScript_TrainingRoomLevel
	case EV_TRAINING_NEEDS_ITEM, TrainerHill_Entrance_EventScript_TrainingRoomItem
	case EV_TRAINING_TOTAL_FULL, TrainerHill_Entrance_EventScript_TrainingRoomFull
	case EV_TRAINING_NO_MONEY, TrainerHill_Entrance_EventScript_TrainingRoomNoMoney
	showmoneybox 0, 0
	msgbox TrainerHill_Entrance_Text_TrainingRoomConfirm, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, TrainerHill_Entrance_EventScript_TrainingRoomCancel
	special EVTraining_Apply
	updatemoneybox
	playse SE_SHOP
	waitse
	msgbox TrainerHill_Entrance_Text_TrainingRoomDone, MSGBOX_DEFAULT
	hidemoneybox
	release
	end

TrainerHill_Entrance_EventScript_TrainingRoomCancel::
	hidemoneybox
TrainerHill_Entrance_EventScript_TrainingRoomEnd::
	msgbox TrainerHill_Entrance_Text_EVTrainerDecline, MSGBOX_DEFAULT
	release
	end

TrainerHill_Entrance_EventScript_TrainingRoomEgg::
	msgbox TrainerHill_Entrance_Text_TrainingRoomEgg, MSGBOX_DEFAULT
	release
	end

TrainerHill_Entrance_EventScript_TrainingRoomLevel::
	msgbox TrainerHill_Entrance_Text_TrainingRoomLevel, MSGBOX_DEFAULT
	release
	end

TrainerHill_Entrance_EventScript_TrainingRoomItem::
	msgbox TrainerHill_Entrance_Text_TrainingRoomItem, MSGBOX_DEFAULT
	release
	end

TrainerHill_Entrance_EventScript_TrainingRoomFull::
	msgbox TrainerHill_Entrance_Text_TrainingRoomFull, MSGBOX_DEFAULT
	release
	end

TrainerHill_Entrance_EventScript_TrainingRoomNoMoney::
	msgbox TrainerHill_Entrance_Text_TrainingRoomNoMoney, MSGBOX_DEFAULT
	release
	end

TrainerHill_Entrance_EventScript_EVTrainerDecline::
	msgbox TrainerHill_Entrance_Text_EVTrainerDecline, MSGBOX_DEFAULT
	release
	end

TrainerHill_Entrance_Text_StillGettingReady:
	.string "Sorry, the TRAINER HILL challenge is\n"
	.string "closed for now.\p"
	.string "Please enjoy our training shop\n"
	.string "instead!$"

TrainerHill_Entrance_Text_WelcomeToTrainerHill:
	.string "Welcome!\p"
	.string "This is the TRAINER HILL where\n"
	.string "you may enjoy tag battles with many\l"
	.string "TRAINERS!$"

TrainerHill_Entrance_Text_SaveGameBeforeEnter:
	.string "Is this your first visit here?\p"
	.string "Before you enter, please save\n"
	.string "your game.$"

TrainerHill_Entrance_Text_TrainersUpToFloorX:
	.string "Let's see…\n"
	.string "The TRAINERS here now are…\p"
	.string "Up to floor no. {STR_VAR_1}.$"

TrainerHill_Entrance_Text_TrainersInEveryRoom:
	.string "Let's see…\n"
	.string "The TRAINERS here now are…\p"
	.string "There appear to be TRAINERS gathered\n"
	.string "in every room.$"

TrainerHill_Entrance_Text_LikeToChallengeTrainers:
	.string "Would you like to challenge the\n"
	.string "waiting TRAINERS?$"

TrainerHill_Entrance_Text_TimeProgessGetSetGo:
	.string "I will time your progress.\n"
	.string "Best of luck!\p"
	.string "On your marks…\p"
	.string "Get set…\p"
	.string "Go!$"

TrainerHill_Entrance_Text_PleaseVisitUsAgain:
	.string "Please do visit us again!$"

TrainerHill_Entrance_Text_TooBadTremendousEffort:
	.string "That was too bad.\p"
	.string "I think you put in a tremendous\n"
	.string "effort in your battling.\p"
	.string "Please come back and try again!$"

TrainerHill_Entrance_Text_HopeYouGiveItYourBest:
	.string "I hope you give it your best.$"

TrainerHill_Entrance_Text_MovedReceptionHereForSwitch:
	.string "When the TRAINERS switch places,\n"
	.string "the movement can be hectic.\p"
	.string "To avoid the stampede, we moved\n"
	.string "the reception counter here.\p"
	.string "I'm sorry for the inconvenience.$"

TrainerHill_Entrance_Text_ThankYouForPlaying:
	.string "Thank you for playing!$"

TrainerHill_Entrance_Text_ExplainTrainerHill:
	.string "Here at the TRAINER HILL, we conduct\n"
	.string "an event called the Time Attack.\p"
	.string "It is a race that measures how long\n"
	.string "you take to reach our owner on\l"
	.string "the rooftop from this counter.\p"
	.string "The fastest times are posted on\n"
	.string "the Time Board--try competing with\l"
	.string "your friends.\p"
	.string "In TRAINER battles along the way,\n"
	.string "neither Exp. Points nor money will\l"
	.string "be awarded.$"

@ Unused
TrainerHill_Entrance_Text_NeedAtLeastTwoPokemon:
	.string "Oh, I'm sorry, but you appear to have\n"
	.string "only one POKéMON with you.\p"
	.string "You will need at least two POKéMON\n"
	.string "to enter this event.$"

TrainerHill_Roof_Text_YouFinallyCameBravo:
	.string "Hm! Hm!\p"
	.string "You finally came!\n"
	.string "Yes, you have arrived!\p"
	.string "Wait! Don't say it!\n"
	.string "I know why you came all the way\l"
	.string "here by yourself!\p"
	.string "You wanted to see me, the owner\n"
	.string "of the TRAINER HILL, because…\p"
	.string "You want to form a tag team with me!\n"
	.string "Wa-hoo!\p"
	.string "…Uh?\n"
	.string "That's not it?\p"
	.string "Anyway, I watched you on your way up.\n"
	.string "Marvelous battling! Bravo, indeed!$"

TrainerHill_Roof_Text_HaveTheMostMarvelousGift:
	.string "For a marvelous someone like you,\n"
	.string "I have the most marvelous gift!$"

TrainerHill_Roof_Text_FullUpBeBackLaterForThis:
	.string "Oh, no, full up with things!\n"
	.string "You'll be back later for this!$"

TrainerHill_Roof_Text_GotHereMarvelouslyQuickly:
	.string "Oh, hold on here! Did you possibly get\n"
	.string "here marvelously quickly?\p"
	.string "How splendid! You needn't have\n"
	.string "hurried so to see me!\p"
	.string "That is so delightful. I'll have the Time\n"
	.string "Board at the reception updated!$"

TrainerHill_Roof_Text_YouWerentVeryQuick:
	.string "But, oh…\n"
	.string "You weren't very quick getting here.$"

TrainerHill_Roof_Text_ArriveZippierNextTime:
	.string "Perhaps it would please me more if you\n"
	.string "arrived zippier next time.\p"
	.string "Then, I should be pleased to form\n"
	.string "a tag team with you!\p"
	.string "Until we meet again, amigo!$"

@ Unused
TrainerHill_Roof_Text_BuiltTrainerHillToFindPartner:
	.string "I had the TRAINER HILL built for but\n"
	.string "one reason and one only!\p"
	.string "To find the most suitable partner\n"
	.string "with whom I may form a tag team!$"

TrainerHill_Entrance_Text_ChallengeTime:
	.string "{STR_VAR_1} min. {STR_VAR_2}.{STR_VAR_3} sec.$"

TrainerHill_Elevator_Text_ReturnToReception:
	.string "Would you like to return to\n"
	.string "the reception counter?$"

TrainerHill_Entrance_Text_TrainingShopWelcome:
	.string "Welcome! The TRAINER HILL is closed\n"
	.string "for now, so this is a training shop.\p"
	.string "The clerk on the right sells POWER\n"
	.string "items, vitamins and EV-lowering\l"
	.string "BERRIES.\p"
	.string "The clerk on the left sells TMs.\n"
	.string "Stronger TMs go on sale as you\l"
	.string "earn more GYM BADGES.\p"
	.string "The coach on the right trains EVs\n"
	.string "for a fee.\p"
	.string "The TRAINERS in the lobby will battle\n"
	.string "you as often as you like. Each one\l"
	.string "trains a single stat's EVs.$"

TrainerHill_Entrance_Text_EVTrainerDefeat:
	.string "Good training!$"

TrainerHill_Entrance_Text_EVTrainerComeBack:
	.string "Come back whenever you want\n"
	.string "to train some more!$"

TrainerHill_Entrance_Text_EVTrainerDecline:
	.string "Come back when you're ready.$"

TrainerHill_Entrance_Text_EVTrainerHP:
	.string "My POKéMON build up HP EVs.\n"
	.string "Want to train with us?$"

TrainerHill_Entrance_Text_EVTrainerAttack:
	.string "My POKéMON build up ATTACK EVs.\n"
	.string "Want to train with us?$"

TrainerHill_Entrance_Text_EVTrainerDefense:
	.string "My POKéMON build up DEFENSE EVs.\n"
	.string "Want to train with us?$"

TrainerHill_Entrance_Text_EVTrainerSpAttack:
	.string "My POKéMON build up SP. ATK EVs.\n"
	.string "Want to train with us?$"

TrainerHill_Entrance_Text_EVTrainerSpDefense:
	.string "My POKéMON build up SP. DEF EVs.\n"
	.string "Want to train with us?$"

TrainerHill_Entrance_Text_EVTrainerSpeed:
	.string "My POKéMON build up SPEED EVs.\n"
	.string "Want to train with us?$"

TrainerHill_Entrance_Text_TrainingRoomIntro:
	.string "This is the training room! I'll train\n"
	.string "your POKéMON's EVs for ¥1000 each.\p"
	.string "Up to 100 EVs in a stat at any level,\n"
	.string "up to 199 from Lv. 20, and up to 300\l"
	.string "from Lv. 40.\p"
	.string "Past 100, a POKéMON must hold that\n"
	.string "stat's POWER item.\p"
	.string "Want some training?$"

TrainerHill_Entrance_Text_TrainingRoomWhichMon:
	.string "Which POKéMON should I train?$"

TrainerHill_Entrance_Text_TrainingRoomWhichStat:
	.string "Which stat?$"

TrainerHill_Entrance_Text_TrainingRoomHowMany:
	.string "How many EVs?$"

TrainerHill_Entrance_Text_TrainingRoomConfirm:
	.string "{STR_VAR_2} EVs for {STR_VAR_1}.\n"
	.string "That'll be ¥{STR_VAR_3}. OK?$"

TrainerHill_Entrance_Text_TrainingRoomDone:
	.string "{STR_VAR_1} trained hard and gained\n"
	.string "{STR_VAR_2} EVs!$"

TrainerHill_Entrance_Text_TrainingRoomEgg:
	.string "I can't train an EGG!$"

TrainerHill_Entrance_Text_TrainingRoomLevel:
	.string "{STR_VAR_1} must be at least Lv. {STR_VAR_2}\n"
	.string "to train this stat any further.$"

TrainerHill_Entrance_Text_TrainingRoomItem:
	.string "{STR_VAR_1} must hold this stat's\n"
	.string "POWER item to train it past 100.$"

TrainerHill_Entrance_Text_TrainingRoomFull:
	.string "{STR_VAR_1} can't take any more EVs.\n"
	.string "It's at 1000 in total!$"

TrainerHill_Entrance_Text_TrainingRoomNoMoney:
	.string "You don't have enough money.\n"
	.string "Training costs ¥1000 per EV.$"

TrainerHill_Entrance_Text_StatHP:
	.string "HP$"
TrainerHill_Entrance_Text_StatAttack:
	.string "ATTACK$"
TrainerHill_Entrance_Text_StatDefense:
	.string "DEFENSE$"
TrainerHill_Entrance_Text_StatSpAtk:
	.string "SP. ATK$"
TrainerHill_Entrance_Text_StatSpDef:
	.string "SP. DEF$"
TrainerHill_Entrance_Text_StatSpeed:
	.string "SPEED$"
TrainerHill_Entrance_Text_Amount4:
	.string "4$"
TrainerHill_Entrance_Text_Amount10:
	.string "10$"
TrainerHill_Entrance_Text_Amount25:
	.string "25$"
TrainerHill_Entrance_Text_Amount50:
	.string "50$"
TrainerHill_Entrance_Text_Amount100:
	.string "100$"
TrainerHill_Entrance_Text_AmountMax:
	.string "As many as I can$"
