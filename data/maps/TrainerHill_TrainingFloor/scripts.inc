TrainerHill_TrainingFloor_MapScripts::
	.byte 0

@ Hack: each coach trains one stat. After you pay, the coach turns around and
@ walks into the archway at the back of the room (its tiles are drawn over
@ objects, so the coach disappears), the screen goes black while they train,
@ and the coach walks back out.
TrainerHill_TrainingFloor_EventScript_CoachHP::
	lock
	faceplayer
	setvar VAR_0x8008, STAT_HP
	setvar VAR_0x8009, LOCALID_TRAINING_COACH_HP
	msgbox TrainerHill_TrainingFloor_Text_CoachHP, MSGBOX_DEFAULT
	goto TrainerHill_TrainingFloor_EventScript_Coach

TrainerHill_TrainingFloor_EventScript_CoachAttack::
	lock
	faceplayer
	setvar VAR_0x8008, STAT_ATK
	setvar VAR_0x8009, LOCALID_TRAINING_COACH_ATTACK
	msgbox TrainerHill_TrainingFloor_Text_CoachAttack, MSGBOX_DEFAULT
	goto TrainerHill_TrainingFloor_EventScript_Coach

TrainerHill_TrainingFloor_EventScript_CoachDefense::
	lock
	faceplayer
	setvar VAR_0x8008, STAT_DEF
	setvar VAR_0x8009, LOCALID_TRAINING_COACH_DEFENSE
	msgbox TrainerHill_TrainingFloor_Text_CoachDefense, MSGBOX_DEFAULT
	goto TrainerHill_TrainingFloor_EventScript_Coach

TrainerHill_TrainingFloor_EventScript_CoachSpAtk::
	lock
	faceplayer
	setvar VAR_0x8008, STAT_SPATK
	setvar VAR_0x8009, LOCALID_TRAINING_COACH_SPATK
	msgbox TrainerHill_TrainingFloor_Text_CoachSpAtk, MSGBOX_DEFAULT
	goto TrainerHill_TrainingFloor_EventScript_Coach

TrainerHill_TrainingFloor_EventScript_CoachSpDef::
	lock
	faceplayer
	setvar VAR_0x8008, STAT_SPDEF
	setvar VAR_0x8009, LOCALID_TRAINING_COACH_SPDEF
	msgbox TrainerHill_TrainingFloor_Text_CoachSpDef, MSGBOX_DEFAULT
	goto TrainerHill_TrainingFloor_EventScript_Coach

TrainerHill_TrainingFloor_EventScript_CoachSpeed::
	lock
	faceplayer
	setvar VAR_0x8008, STAT_SPEED
	setvar VAR_0x8009, LOCALID_TRAINING_COACH_SPEED
	msgbox TrainerHill_TrainingFloor_Text_CoachSpeed, MSGBOX_DEFAULT
	goto TrainerHill_TrainingFloor_EventScript_Coach

TrainerHill_TrainingFloor_EventScript_Coach::
	msgbox TrainerHill_TrainingFloor_Text_TrainingRoomIntro, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, TrainerHill_TrainingFloor_EventScript_CoachEnd
	msgbox TrainerHill_TrainingFloor_Text_TrainingRoomWhichMon, MSGBOX_DEFAULT
	special ChoosePartyMon
	goto_if_ge VAR_0x8004, PARTY_SIZE, TrainerHill_TrainingFloor_EventScript_CoachEnd
	copyvar VAR_0x8005, VAR_0x8008
	message TrainerHill_TrainingFloor_Text_TrainingRoomHowMany
	waitmessage
	dynmultipush TrainerHill_TrainingFloor_Text_Amount4, 4
	dynmultipush TrainerHill_TrainingFloor_Text_Amount10, 10
	dynmultipush TrainerHill_TrainingFloor_Text_Amount25, 25
	dynmultipush TrainerHill_TrainingFloor_Text_Amount50, 50
	dynmultipush TrainerHill_TrainingFloor_Text_Amount100, 100
	dynmultipush TrainerHill_TrainingFloor_Text_AmountMax, EV_TRAINING_AMOUNT_MAX
	dynmultistack 0, 0, FALSE, 6, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	goto_if_eq VAR_RESULT, MULTI_B_PRESSED, TrainerHill_TrainingFloor_EventScript_CoachEnd
	copyvar VAR_0x8006, VAR_RESULT
	special EVTraining_Prepare
	switch VAR_RESULT
	case EV_TRAINING_EGG, TrainerHill_TrainingFloor_EventScript_CoachEgg
	case EV_TRAINING_LEVEL_TOO_LOW, TrainerHill_TrainingFloor_EventScript_CoachLevel
	case EV_TRAINING_TOTAL_FULL, TrainerHill_TrainingFloor_EventScript_CoachFull
	case EV_TRAINING_NO_MONEY, TrainerHill_TrainingFloor_EventScript_CoachNoMoney
	showmoneybox 0, 0
	@ The money box writes its amount into STR_VAR_1, so buffer the name again.
	bufferpartymonnick STR_VAR_1, VAR_0x8004
	msgbox TrainerHill_TrainingFloor_Text_TrainingRoomConfirm, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, TrainerHill_TrainingFloor_EventScript_CoachCancel
	special EVTraining_Apply
	updatemoneybox
	bufferpartymonnick STR_VAR_1, VAR_0x8004
	playse SE_SHOP
	waitse
	hidemoneybox
	msgbox TrainerHill_TrainingFloor_Text_LeaveItToMe, MSGBOX_DEFAULT
	closemessage
	applymovement VAR_0x8009, TrainerHill_TrainingFloor_Movement_CoachWalkIn
	waitmovement 0
	fadescreen FADE_TO_BLACK
	delay 20
	playse SE_M_COMET_PUNCH
	waitse
	delay 12
	playse SE_M_MEGA_KICK
	waitse
	delay 12
	playse SE_M_VITAL_THROW
	waitse
	delay 30
	applymovement VAR_0x8009, TrainerHill_TrainingFloor_Movement_CoachWalkOut
	waitmovement 0
	fadescreen FADE_FROM_BLACK
	msgbox TrainerHill_TrainingFloor_Text_TrainingRoomDone, MSGBOX_DEFAULT
	release
	end

TrainerHill_TrainingFloor_EventScript_CoachCancel::
	hidemoneybox
TrainerHill_TrainingFloor_EventScript_CoachEnd::
	msgbox TrainerHill_TrainingFloor_Text_CoachDecline, MSGBOX_DEFAULT
	release
	end

TrainerHill_TrainingFloor_EventScript_CoachEgg::
	msgbox TrainerHill_TrainingFloor_Text_TrainingRoomEgg, MSGBOX_DEFAULT
	release
	end

TrainerHill_TrainingFloor_EventScript_CoachLevel::
	msgbox TrainerHill_TrainingFloor_Text_TrainingRoomLevel, MSGBOX_DEFAULT
	release
	end

TrainerHill_TrainingFloor_EventScript_CoachFull::
	msgbox TrainerHill_TrainingFloor_Text_TrainingRoomFull, MSGBOX_DEFAULT
	release
	end

TrainerHill_TrainingFloor_EventScript_CoachNoMoney::
	msgbox TrainerHill_TrainingFloor_Text_TrainingRoomNoMoney, MSGBOX_DEFAULT
	release
	end

@ Turn around and walk through the archway into the dark.
TrainerHill_TrainingFloor_Movement_CoachWalkIn:
	face_up
	delay_16
	walk_up
	walk_up
	step_end

TrainerHill_TrainingFloor_Movement_CoachWalkOut:
	walk_down
	walk_down
	step_end

TrainerHill_TrainingFloor_Text_CoachHP:
	.string "Endurance is everything! I train\n"
	.string "Pokémon to keep going and going.\p"
	.string "I train HP.$"

TrainerHill_TrainingFloor_Text_CoachAttack:
	.string "Hiyah! A thousand punches a day\n"
	.string "makes a Pokémon hit like a truck!\p"
	.string "I train Attack.$"

TrainerHill_TrainingFloor_Text_CoachDefense:
	.string "Hauling rocks up mountains builds\n"
	.string "a body as hard as stone.\p"
	.string "I train Defense.$"

TrainerHill_TrainingFloor_Text_CoachSpAtk:
	.string "Focus the mind, and the power\n"
	.string "follows…\p"
	.string "I train Sp. Atk.$"

TrainerHill_TrainingFloor_Text_CoachSpDef:
	.string "Calm meditation lets a Pokémon\n"
	.string "shrug off any special attack.\p"
	.string "I train Sp. Def.$"

TrainerHill_TrainingFloor_Text_CoachSpeed:
	.string "Laps, laps and more laps! Nothing\n"
	.string "will outrun your Pokémon.\p"
	.string "I train Speed.$"

TrainerHill_TrainingFloor_Text_LeaveItToMe:
	.string "Leave {STR_VAR_1} to me!\n"
	.string "Back in a flash!$"

TrainerHill_TrainingFloor_Text_CoachDecline:
	.string "Come back when you're ready.$"
TrainerHill_TrainingFloor_Text_TrainingRoomIntro:
	.string "I'll train your Pokémon's EVs\n"
	.string "for ¥1000 each.\p"
	.string "Up to 100 EVs in a stat at any level,\n"
	.string "up to 199 from Lv. 20, and up to 300\l"
	.string "from Lv. 40.\p"
	.string "Want some training?$"

TrainerHill_TrainingFloor_Text_TrainingRoomWhichMon:
	.string "Which Pokémon should I train?$"

TrainerHill_TrainingFloor_Text_TrainingRoomHowMany:
	.string "How many EVs?$"

TrainerHill_TrainingFloor_Text_TrainingRoomConfirm:
	.string "{STR_VAR_2} EVs for {STR_VAR_1}.\n"
	.string "That'll be ¥{STR_VAR_3}. OK?$"

TrainerHill_TrainingFloor_Text_TrainingRoomDone:
	.string "{STR_VAR_1} is back from training!\p"
	.string "{STR_VAR_1} trained hard and gained\n"
	.string "{STR_VAR_2} EVs!$"

TrainerHill_TrainingFloor_Text_TrainingRoomEgg:
	.string "I can't train an Egg!$"

TrainerHill_TrainingFloor_Text_TrainingRoomLevel:
	.string "{STR_VAR_1} must be at least Lv. {STR_VAR_2}\n"
	.string "to train this stat any further.$"

TrainerHill_TrainingFloor_Text_TrainingRoomFull:
	.string "{STR_VAR_1} can't take any more EVs.\n"
	.string "It's at 1000 in total!$"

TrainerHill_TrainingFloor_Text_TrainingRoomNoMoney:
	.string "You don't have enough money.\n"
	.string "Training costs ¥1000 per EV.$"

TrainerHill_TrainingFloor_Text_Amount4:
	.string "4$"
TrainerHill_TrainingFloor_Text_Amount10:
	.string "10$"
TrainerHill_TrainingFloor_Text_Amount25:
	.string "25$"
TrainerHill_TrainingFloor_Text_Amount50:
	.string "50$"
TrainerHill_TrainingFloor_Text_Amount100:
	.string "100$"
TrainerHill_TrainingFloor_Text_AmountMax:
	.string "As many as I can$"
