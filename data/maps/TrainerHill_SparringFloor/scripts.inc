TrainerHill_SparringFloor_MapScripts::
	.byte 0

TrainerHill_SparringFloor_EventScript_EVTrainerHP::
	lock
	faceplayer
	msgbox TrainerHill_SparringFloor_Text_EVTrainerHP, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, TrainerHill_SparringFloor_EventScript_EVTrainerDecline
	@ Clear the flag first so this trainer can be fought again and again.
	cleartrainerflag TRAINER_EV_HP
	trainerbattle_no_intro TRAINER_EV_HP, TrainerHill_SparringFloor_Text_EVTrainerDefeat
	msgbox TrainerHill_SparringFloor_Text_EVTrainerComeBack, MSGBOX_DEFAULT
	release
	end

TrainerHill_SparringFloor_EventScript_EVTrainerAttack::
	lock
	faceplayer
	msgbox TrainerHill_SparringFloor_Text_EVTrainerAttack, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, TrainerHill_SparringFloor_EventScript_EVTrainerDecline
	@ Clear the flag first so this trainer can be fought again and again.
	cleartrainerflag TRAINER_EV_ATTACK
	trainerbattle_no_intro TRAINER_EV_ATTACK, TrainerHill_SparringFloor_Text_EVTrainerDefeat
	msgbox TrainerHill_SparringFloor_Text_EVTrainerComeBack, MSGBOX_DEFAULT
	release
	end

TrainerHill_SparringFloor_EventScript_EVTrainerDefense::
	lock
	faceplayer
	msgbox TrainerHill_SparringFloor_Text_EVTrainerDefense, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, TrainerHill_SparringFloor_EventScript_EVTrainerDecline
	@ Clear the flag first so this trainer can be fought again and again.
	cleartrainerflag TRAINER_EV_DEFENSE
	trainerbattle_no_intro TRAINER_EV_DEFENSE, TrainerHill_SparringFloor_Text_EVTrainerDefeat
	msgbox TrainerHill_SparringFloor_Text_EVTrainerComeBack, MSGBOX_DEFAULT
	release
	end

TrainerHill_SparringFloor_EventScript_EVTrainerSpAttack::
	lock
	faceplayer
	msgbox TrainerHill_SparringFloor_Text_EVTrainerSpAttack, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, TrainerHill_SparringFloor_EventScript_EVTrainerDecline
	@ Clear the flag first so this trainer can be fought again and again.
	cleartrainerflag TRAINER_EV_SP_ATTACK
	trainerbattle_no_intro TRAINER_EV_SP_ATTACK, TrainerHill_SparringFloor_Text_EVTrainerDefeat
	msgbox TrainerHill_SparringFloor_Text_EVTrainerComeBack, MSGBOX_DEFAULT
	release
	end

TrainerHill_SparringFloor_EventScript_EVTrainerSpDefense::
	lock
	faceplayer
	msgbox TrainerHill_SparringFloor_Text_EVTrainerSpDefense, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, TrainerHill_SparringFloor_EventScript_EVTrainerDecline
	@ Clear the flag first so this trainer can be fought again and again.
	cleartrainerflag TRAINER_EV_SP_DEFENSE
	trainerbattle_no_intro TRAINER_EV_SP_DEFENSE, TrainerHill_SparringFloor_Text_EVTrainerDefeat
	msgbox TrainerHill_SparringFloor_Text_EVTrainerComeBack, MSGBOX_DEFAULT
	release
	end

TrainerHill_SparringFloor_EventScript_EVTrainerSpeed::
	lock
	faceplayer
	msgbox TrainerHill_SparringFloor_Text_EVTrainerSpeed, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, TrainerHill_SparringFloor_EventScript_EVTrainerDecline
	@ Clear the flag first so this trainer can be fought again and again.
	cleartrainerflag TRAINER_EV_SPEED
	trainerbattle_no_intro TRAINER_EV_SPEED, TrainerHill_SparringFloor_Text_EVTrainerDefeat
	msgbox TrainerHill_SparringFloor_Text_EVTrainerComeBack, MSGBOX_DEFAULT
	release
	end

@ Hack: paid EV training (src/ev_training.c). VAR_0x8004 = party slot,
@ VAR_0x8005 = stat, VAR_0x8006 = EVs requested, then EVs bought.
TrainerHill_SparringFloor_EventScript_EVTrainerDecline::
	msgbox TrainerHill_SparringFloor_Text_EVTrainerDecline, MSGBOX_DEFAULT
	release
	end

TrainerHill_SparringFloor_Text_EVTrainerDefeat:
	.string "Good training!$"

TrainerHill_SparringFloor_Text_EVTrainerComeBack:
	.string "Come back whenever you want\n"
	.string "to train some more!$"

TrainerHill_SparringFloor_Text_EVTrainerDecline:
	.string "Come back when you're ready.$"

TrainerHill_SparringFloor_Text_EVTrainerHP:
	.string "My POKéMON build up HP EVs.\n"
	.string "Want to train with us?$"

TrainerHill_SparringFloor_Text_EVTrainerAttack:
	.string "My POKéMON build up ATTACK EVs.\n"
	.string "Want to train with us?$"

TrainerHill_SparringFloor_Text_EVTrainerDefense:
	.string "My POKéMON build up DEFENSE EVs.\n"
	.string "Want to train with us?$"

TrainerHill_SparringFloor_Text_EVTrainerSpAttack:
	.string "My POKéMON build up SP. ATK EVs.\n"
	.string "Want to train with us?$"

TrainerHill_SparringFloor_Text_EVTrainerSpDefense:
	.string "My POKéMON build up SP. DEF EVs.\n"
	.string "Want to train with us?$"

TrainerHill_SparringFloor_Text_EVTrainerSpeed:
	.string "My POKéMON build up SPEED EVs.\n"
	.string "Want to train with us?$"
