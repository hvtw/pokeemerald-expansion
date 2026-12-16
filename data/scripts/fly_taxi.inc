@ Hack: the Fly Taxi (src/fly_taxi.c). Each stand's attendant runs the same
@ script with VAR_0x8004 = the stand; their bird just calls out.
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

FlyTaxi_EventScript_RustboroBird::
	setvar VAR_0x8004, FLY_TAXI_RUSTBORO
	goto FlyTaxi_EventScript_Bird

FlyTaxi_EventScript_SlateportBird::
	setvar VAR_0x8004, FLY_TAXI_SLATEPORT
	goto FlyTaxi_EventScript_Bird

FlyTaxi_EventScript_MauvilleBird::
	setvar VAR_0x8004, FLY_TAXI_MAUVILLE
	goto FlyTaxi_EventScript_Bird

FlyTaxi_EventScript_FortreeBird::
	setvar VAR_0x8004, FLY_TAXI_FORTREE
	goto FlyTaxi_EventScript_Bird

FlyTaxi_EventScript_LilycoveBird::
	setvar VAR_0x8004, FLY_TAXI_LILYCOVE
	goto FlyTaxi_EventScript_Bird

FlyTaxi_EventScript_MossdeepBird::
	setvar VAR_0x8004, FLY_TAXI_MOSSDEEP
	goto FlyTaxi_EventScript_Bird

FlyTaxi_EventScript_SootopolisBird::
	setvar VAR_0x8004, FLY_TAXI_SOOTOPOLIS
	goto FlyTaxi_EventScript_Bird

FlyTaxi_EventScript_EverGrandeBird::
	setvar VAR_0x8004, FLY_TAXI_EVER_GRANDE
	goto FlyTaxi_EventScript_Bird

FlyTaxi_EventScript_PetalburgBird::
	setvar VAR_0x8004, FLY_TAXI_PETALBURG
	goto FlyTaxi_EventScript_Bird

FlyTaxi_EventScript_Bird::
	lock
	faceplayer
	special FlyTaxi_GetBirdInfo
	playmoncry VAR_0x8005, CRY_MODE_NORMAL
	msgbox FlyTaxi_Text_BirdCall, MSGBOX_DEFAULT
	waitmoncry
	release
	end

@ The sign on the kiosk's counter.
FlyTaxi_EventScript_Sign::
	msgbox FlyTaxi_Text_Sign, MSGBOX_SIGN
	end

FlyTaxi_Text_Sign:
	.string "FLY TAXI\n"
	.string "Fly to any city with a taxi stand!\p"
	.string "Ask our attendant for a ride.$"

FlyTaxi_Text_BirdCall:
	.string "{STR_VAR_1}: {STR_VAR_2}$"

FlyTaxi_EventScript_Stand::
	lock
	faceplayer
	special FlyTaxi_GetStandInfo
	goto_if_eq VAR_RESULT, FALSE, FlyTaxi_EventScript_Closed
	msgbox FlyTaxi_Text_Welcome, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, FlyTaxi_EventScript_ComeAgain
	special FlyTaxi_HasDestination
	goto_if_eq VAR_RESULT, FALSE, FlyTaxi_EventScript_NoDestinations
	special FlyTaxi_CanAfford
	goto_if_eq VAR_RESULT, FALSE, FlyTaxi_EventScript_NoMoney
	msgbox FlyTaxi_Text_WhereTo, MSGBOX_DEFAULT
	closemessage
	fadescreen FADE_TO_BLACK
	special FlyTaxi_ChooseDestination
	waitstate
	goto_if_eq VAR_RESULT, FLY_TAXI_NONE, FlyTaxi_EventScript_ComeAgain
	copyvar VAR_0x8005, VAR_RESULT
	special FlyTaxi_PayAndRecordRide
	playse SE_SHOP
	call_if_eq VAR_RESULT, TRUE, FlyTaxi_EventScript_PassEarned
	msgbox FlyTaxi_Text_HoldOn, MSGBOX_DEFAULT
	closemessage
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
	release
	end

FlyTaxi_EventScript_NoMoney::
	msgbox FlyTaxi_Text_NoMoney, MSGBOX_DEFAULT
	release
	end

FlyTaxi_EventScript_ComeAgain::
	msgbox FlyTaxi_Text_ComeAgain, MSGBOX_DEFAULT
	release
	end

FlyTaxi_Text_Welcome:
	.string "Welcome to the FLY TAXI!\p"
	.string "My {STR_VAR_1} can fly you to any\n"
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
	.string "Sorry, the FLY TAXI only takes\n"
	.string "TRAINERS with a GYM BADGE.$"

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
