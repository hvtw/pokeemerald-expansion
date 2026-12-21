TrainerHill_SparringFloor_MapScripts::
	.byte 0

@ Hack: the sparring partners charge EV_SPARRING_FEE per match and pay no prize
@ money (IsEVSparringTrainer).

TrainerHill_SparringFloor_EventScript_EVTrainerHP::
	lock
	faceplayer
	msgbox TrainerHill_SparringFloor_Text_EVTrainerHP, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, TrainerHill_SparringFloor_EventScript_EVTrainerDecline
	call TrainerHill_SparringFloor_EventScript_PayFee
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
	call TrainerHill_SparringFloor_EventScript_PayFee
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
	call TrainerHill_SparringFloor_EventScript_PayFee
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
	call TrainerHill_SparringFloor_EventScript_PayFee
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
	call TrainerHill_SparringFloor_EventScript_PayFee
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
	call TrainerHill_SparringFloor_EventScript_PayFee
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

TrainerHill_SparringFloor_EventScript_PayFee::
	checkmoney EV_SPARRING_FEE
	goto_if_eq VAR_RESULT, FALSE, TrainerHill_SparringFloor_EventScript_NoMoney
	showmoneybox 0, 0
	@ The money box writes into STR_VAR_1, so the fee goes in STR_VAR_2.
	buffernumberstring STR_VAR_2, EV_SPARRING_FEE
	msgbox TrainerHill_SparringFloor_Text_FeeConfirm, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, TrainerHill_SparringFloor_EventScript_FeeCancel
	removemoney EV_SPARRING_FEE
	updatemoneybox
	playse SE_SHOP
	waitse
	hidemoneybox
	return

TrainerHill_SparringFloor_EventScript_FeeCancel::
	hidemoneybox
	goto TrainerHill_SparringFloor_EventScript_EVTrainerDecline

TrainerHill_SparringFloor_EventScript_NoMoney::
	buffernumberstring STR_VAR_2, EV_SPARRING_FEE
	msgbox TrainerHill_SparringFloor_Text_NoMoney, MSGBOX_DEFAULT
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
	.string "My Pokémon build up HP EVs.\n"
	.string "Want to train with us?$"

TrainerHill_SparringFloor_Text_EVTrainerAttack:
	.string "My Pokémon build up Attack EVs.\n"
	.string "Want to train with us?$"

TrainerHill_SparringFloor_Text_EVTrainerDefense:
	.string "My Pokémon build up Defense EVs.\n"
	.string "Want to train with us?$"

TrainerHill_SparringFloor_Text_EVTrainerSpAttack:
	.string "My Pokémon build up Sp. Atk EVs.\n"
	.string "Want to train with us?$"

TrainerHill_SparringFloor_Text_EVTrainerSpDefense:
	.string "My Pokémon build up Sp. Def EVs.\n"
	.string "Want to train with us?$"

TrainerHill_SparringFloor_Text_EVTrainerSpeed:
	.string "My Pokémon build up Speed EVs.\n"
	.string "Want to train with us?$"

TrainerHill_SparringFloor_Text_FeeConfirm:
	.string "A match costs ¥{STR_VAR_2}. OK?$"

TrainerHill_SparringFloor_Text_NoMoney:
	.string "A match costs ¥{STR_VAR_2}.\n"
	.string "You don't have enough money.$"
