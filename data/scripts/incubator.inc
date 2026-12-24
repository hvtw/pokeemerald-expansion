@ Hack: the Incubator key item (src/incubator.c).

@ Used from the Bag or with Select.
Incubator_EventScript_Use::
	lockall
	specialvar VAR_RESULT, Incubator_HasEgg
	goto_if_eq VAR_RESULT, TRUE, Incubator_EventScript_CheckEgg
	specialvar VAR_RESULT, Incubator_CountPartyEggs
	goto_if_eq VAR_RESULT, 0, Incubator_EventScript_NoEggs
	msgbox Incubator_Text_PutEggIn, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, Incubator_EventScript_End
	@ With only one Egg there's nothing to choose. This sets VAR_0x8004 to its slot.
	specialvar VAR_RESULT, Incubator_CountPartyEggs
	goto_if_eq VAR_RESULT, 1, Incubator_EventScript_PutEggIn
Incubator_EventScript_ChooseEgg:
	special ChoosePartyMon
	goto_if_ge VAR_0x8004, PARTY_SIZE, Incubator_EventScript_End
Incubator_EventScript_PutEggIn:
	specialvar VAR_RESULT, Incubator_PutEggIn
	goto_if_eq VAR_RESULT, FALSE, Incubator_EventScript_NotAnEgg
	playse SE_BALL_TRAY_ENTER
	msgbox Incubator_Text_EggWasPutIn, MSGBOX_DEFAULT
	goto Incubator_EventScript_End

Incubator_EventScript_NotAnEgg:
	msgbox Incubator_Text_NotAnEgg, MSGBOX_DEFAULT
	goto Incubator_EventScript_ChooseEgg

Incubator_EventScript_NoEggs:
	msgbox Incubator_Text_Empty, MSGBOX_DEFAULT
	goto Incubator_EventScript_End

Incubator_EventScript_CheckEgg:
	special Incubator_BufferEggState
	special ShowFieldMessageStringVar4
	waitmessage
	waitbuttonpress
	msgbox Incubator_Text_LeaveEggIn, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, YES, Incubator_EventScript_End
	specialvar VAR_RESULT, Incubator_TakeEggOut
	goto_if_eq VAR_RESULT, FALSE, Incubator_EventScript_PartyFull
	playse SE_BALL_TRAY_ENTER
	msgbox Incubator_Text_EggWasTakenOut, MSGBOX_DEFAULT
	goto Incubator_EventScript_End

Incubator_EventScript_PartyFull:
	msgbox Incubator_Text_PartyFull, MSGBOX_DEFAULT
Incubator_EventScript_End:
	releaseall
	end

@ The hatching scene needs a party slot. With a full party the Egg borrows the
@ last one, and the hatched Pokémon goes to the PC afterwards.
Incubator_EventScript_EggHatch::
	lockall
	msgbox Incubator_Text_EggIsHatching, MSGBOX_DEFAULT
	special Incubator_PrepareHatch
	special EggHatch
	specialvar VAR_RESULT, Incubator_FinishHatch
	callnative UpdateFollowingPokemon
	goto_if_eq VAR_RESULT, FALSE, Incubator_EventScript_End
	msgbox Incubator_Text_SentToPC, MSGBOX_DEFAULT
	goto Incubator_EventScript_End

@ From the Day-Care Man, with the first Egg he hands over.
Route117_EventScript_GiveIncubator::
	msgbox Route117_Text_TakeIncubator, MSGBOX_DEFAULT
	giveitem ITEM_INCUBATOR
	goto_if_eq VAR_RESULT, FALSE, Route117_EventScript_NoRoomForIncubator
	setflag FLAG_RECEIVED_INCUBATOR
	setflag FLAG_INCUBATOR_HEATER @ An upgrade of its own, given right away for now.
	msgbox Route117_Text_ExplainIncubator, MSGBOX_DEFAULT
	return

Route117_EventScript_NoRoomForIncubator:
	msgbox Route117_Text_NoRoomForIncubator, MSGBOX_DEFAULT
	return

Incubator_Text_PutEggIn:
	.string "The Incubator is empty.\n"
	.string "Put an Egg in it?$"

Incubator_Text_Empty:
	.string "The Incubator is empty.\p"
	.string "You have no Eggs with you to put\n"
	.string "in it.$"

Incubator_Text_NotAnEgg:
	.string "That's not an Egg!$"

Incubator_Text_EggWasPutIn:
	.string "{PLAYER} put the Egg in\n"
	.string "the Incubator.$"

Incubator_Text_LeaveEggIn:
	.string "Leave the Egg in the Incubator?$"

Incubator_Text_EggWasTakenOut:
	.string "{PLAYER} took the Egg out of\n"
	.string "the Incubator.$"

Incubator_Text_PartyFull:
	.string "There's no room for the Egg in\n"
	.string "your party.$"

Incubator_Text_EggIsHatching:
	.string "Huh?\n"
	.string "The Egg in the Incubator…$"

Incubator_Text_SentToPC:
	.string "Your party is full, so {STR_VAR_1}\n"
	.string "was sent to {STR_VAR_2} in the PC.$"

Route117_Text_TakeIncubator:
	.string "Oh, and if you'll be hatching Eggs,\n"
	.string "you should have this, too.$"

Route117_Text_ExplainIncubator:
	.string "Put an Egg in that Incubator, and it\n"
	.string "will hatch as you walk without taking\l"
	.string "up room in your party.\p"
	.string "I've fitted it with a heater, too.\p"
	.string "It keeps an Egg as warm as a Pokémon\n"
	.string "with Flame Body would!$"

Route117_Text_NoRoomForIncubator:
	.string "Your Bag is full! I'll hold on to it\n"
	.string "until your next Egg, then.$"
