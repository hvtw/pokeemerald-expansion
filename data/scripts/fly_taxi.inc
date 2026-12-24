@ Hack: the Fly Taxi (src/fly_taxi.c). Each stand's attendant runs the same
@ script with VAR_0x8004 = the stand.
FlyTaxi_EventScript_Rustboro::
	setvar VAR_0x8004, FLY_TAXI_RUSTBORO
	goto FlyTaxi_EventScript_Stand

FlyTaxi_EventScript_Slateport::
	setvar VAR_0x8004, FLY_TAXI_SLATEPORT
	goto FlyTaxi_EventScript_Stand

FlyTaxi_EventScript_Mauville::
	setvar VAR_0x8004, FLY_TAXI_MAUVILLE
	goto FlyTaxi_EventScript_Stand

FlyTaxi_EventScript_Fortree::
	setvar VAR_0x8004, FLY_TAXI_FORTREE
	goto FlyTaxi_EventScript_Stand

FlyTaxi_EventScript_Lilycove::
	setvar VAR_0x8004, FLY_TAXI_LILYCOVE
	goto FlyTaxi_EventScript_Stand

FlyTaxi_EventScript_Mossdeep::
	setvar VAR_0x8004, FLY_TAXI_MOSSDEEP
	goto FlyTaxi_EventScript_Stand

FlyTaxi_EventScript_Sootopolis::
	setvar VAR_0x8004, FLY_TAXI_SOOTOPOLIS
	goto FlyTaxi_EventScript_Stand

FlyTaxi_EventScript_EverGrande::
	setvar VAR_0x8004, FLY_TAXI_EVER_GRANDE
	goto FlyTaxi_EventScript_Stand

FlyTaxi_EventScript_Petalburg::
	setvar VAR_0x8004, FLY_TAXI_PETALBURG
	goto FlyTaxi_EventScript_Stand

FlyTaxi_EventScript_Stand::
	lock
	faceplayer
	special FlyTaxi_GetStandInfo
	goto_if_eq VAR_RESULT, FALSE, FlyTaxi_EventScript_Closed
	showmoneybox 0, 0
	msgbox FlyTaxi_Text_Welcome, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, FlyTaxi_EventScript_ComeAgain
	special FlyTaxi_HasDestination
	goto_if_eq VAR_RESULT, FALSE, FlyTaxi_EventScript_NoDestinations
	special FlyTaxi_CanAfford
	goto_if_eq VAR_RESULT, FALSE, FlyTaxi_EventScript_NoMoney
	msgbox FlyTaxi_Text_WhereTo, MSGBOX_DEFAULT
	closemessage
	hidemoneybox
	fadescreen FADE_TO_BLACK
	special FlyTaxi_ChooseDestination
	waitstate
	showmoneybox 0, 0
	goto_if_eq VAR_RESULT, FLY_TAXI_NONE, FlyTaxi_EventScript_ComeAgain
	copyvar VAR_0x8005, VAR_RESULT
	delay 30 @ So the money before the fare can be seen.
	special FlyTaxi_PayAndRecordRide
	updatemoneybox
	playse SE_SHOP
	call_if_eq VAR_RESULT, TRUE, FlyTaxi_EventScript_PassEarned
	msgbox FlyTaxi_Text_HoldOn, MSGBOX_DEFAULT
	closemessage
	hidemoneybox
	special FlyTaxi_StartFlight
	end

FlyTaxi_EventScript_PassEarned::
	buffernumberstring STR_VAR_1, FLY_TAXI_PASS_RIDES
	msgbox FlyTaxi_Text_PassEarned, MSGBOX_DEFAULT
	return

FlyTaxi_EventScript_Closed::
	msgbox FlyTaxi_Text_Closed, MSGBOX_DEFAULT
	release
	end

FlyTaxi_EventScript_NoDestinations::
	msgbox FlyTaxi_Text_NoDestinations, MSGBOX_DEFAULT
	hidemoneybox
	release
	end

FlyTaxi_EventScript_NoMoney::
	msgbox FlyTaxi_Text_NoMoney, MSGBOX_DEFAULT
	hidemoneybox
	release
	end

FlyTaxi_EventScript_ComeAgain::
	msgbox FlyTaxi_Text_ComeAgain, MSGBOX_DEFAULT
	hidemoneybox
	release
	end

@ The bird is in STR_VAR_3, as the money box overwrites STR_VAR_1.
FlyTaxi_Text_Welcome::
	.string "Welcome to the Fly Taxi!\p"
	.string "My {STR_VAR_3} can fly you to any\n"
	.string "of our stands for ¥{STR_VAR_2}.\p"
	.string "Would you like a ride?$"

FlyTaxi_Text_WhereTo:
	.string "Where would you like to go?$"

FlyTaxi_Text_HoldOn:
	.string "Hold on tight!$"

FlyTaxi_Text_PassEarned:
	.string "That's your {STR_VAR_1}th ride with us!\p"
	.string "From now on, every ride is\n"
	.string "just ¥500.$"

FlyTaxi_Text_Closed:
	.string "Sorry, the Fly Taxi only takes\n"
	.string "Trainers with a Gym Badge.$"

FlyTaxi_Text_NoDestinations:
	.string "Hmm… You haven't been to a city\n"
	.string "with one of our other stands yet.\p"
	.string "We only fly to places you've\n"
	.string "visited. Come back later!$"

FlyTaxi_Text_NoMoney:
	.string "Sorry, you don't have enough\n"
	.string "money for the fare.$"

FlyTaxi_Text_ComeAgain:
	.string "Please come again!$"
