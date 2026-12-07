MauvilleCity_PokemonCenter_1F_MapScripts::
	map_script MAP_SCRIPT_ON_TRANSITION, MauvilleCity_PokemonCenter_1F_OnTransition
	map_script MAP_SCRIPT_ON_RESUME, CableClub_OnResume
	.byte 0

MauvilleCity_PokemonCenter_1F_OnTransition:
	setrespawn HEAL_LOCATION_MAUVILLE_CITY
	call Common_EventScript_UpdateBrineyLocation
	goto MauvilleCity_PokemonCenter_1F_EventScript_SetMauvilleOldManGfx
	end

MauvilleCity_PokemonCenter_1F_EventScript_SetMauvilleOldManGfx::
	special SetMauvilleOldManObjEventGfx
	end

MauvilleCity_PokemonCenter_1F_EventScript_Nurse::
	setvar VAR_0x800B, LOCALID_MAUVILLE_NURSE
	call Common_EventScript_PkmnCenterNurse
	waitmessage
	waitbuttonpress
	release
	end

MauvilleCity_PokemonCenter_1F_EventScript_Woman1::
	msgbox MauvilleCity_PokemonCenter_1F_Text_ManOverThereSaysWeirdThings, MSGBOX_NPC
	end

MauvilleCity_PokemonCenter_1F_EventScript_Woman2::
	msgbox MauvilleCity_PokemonCenter_1F_Text_MyDataUpdatedFromRecordCorner, MSGBOX_NPC
	end

MauvilleCity_PokemonCenter_1F_EventScript_Youngster::
	msgbox MauvilleCity_PokemonCenter_1F_Text_RecordCornerSoundsFun, MSGBOX_NPC
	end

@ Hack: sells Thunder Stones for 10000.
MauvilleCity_PokemonCenter_1F_EventScript_ThunderStoneSeller::
	lock
	faceplayer
	showmoneybox 0, 0
	msgbox MauvilleCity_PokemonCenter_1F_Text_BuyThunderStone, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, MauvilleCity_PokemonCenter_1F_EventScript_ThunderStoneDecline
	checkmoney 10000
	goto_if_eq VAR_RESULT, FALSE, MauvilleCity_PokemonCenter_1F_EventScript_ThunderStoneNoMoney
	checkitemspace ITEM_THUNDER_STONE
	goto_if_eq VAR_RESULT, FALSE, MauvilleCity_PokemonCenter_1F_EventScript_ThunderStoneNoRoom
	removemoney 10000
	updatemoneybox
	playse SE_SHOP
	giveitem ITEM_THUNDER_STONE
	msgbox MauvilleCity_PokemonCenter_1F_Text_ThunderStoneThanks, MSGBOX_DEFAULT
	goto MauvilleCity_PokemonCenter_1F_EventScript_ThunderStoneEnd

MauvilleCity_PokemonCenter_1F_EventScript_ThunderStoneDecline::
	msgbox MauvilleCity_PokemonCenter_1F_Text_ThunderStoneDecline, MSGBOX_DEFAULT
	goto MauvilleCity_PokemonCenter_1F_EventScript_ThunderStoneEnd

MauvilleCity_PokemonCenter_1F_EventScript_ThunderStoneNoMoney::
	msgbox MauvilleCity_PokemonCenter_1F_Text_ThunderStoneNoMoney, MSGBOX_DEFAULT
	goto MauvilleCity_PokemonCenter_1F_EventScript_ThunderStoneEnd

MauvilleCity_PokemonCenter_1F_EventScript_ThunderStoneNoRoom::
	msgbox gText_TooBadBagIsFull, MSGBOX_DEFAULT
	goto MauvilleCity_PokemonCenter_1F_EventScript_ThunderStoneEnd

MauvilleCity_PokemonCenter_1F_EventScript_ThunderStoneEnd::
	hidemoneybox
	release
	end

MauvilleCity_PokemonCenter_1F_Text_ManOverThereSaysWeirdThings:
	.string "That man over there, he says weird\n"
	.string "things!\p"
	.string "He's funny in a weird way.\n"
	.string "I doubt I'll forget about him!$"

MauvilleCity_PokemonCenter_1F_Text_MyDataUpdatedFromRecordCorner:
	.string "When I accessed the RECORD CORNER,\n"
	.string "the data for what's hot in DEWFORD\l"
	.string "got updated.\p"
	.string "Now that bit of data is the same\n"
	.string "as my friend's!$"

MauvilleCity_PokemonCenter_1F_Text_RecordCornerSoundsFun:
	.string "A RECORD CORNER opened upstairs in\n"
	.string "the POKéMON CENTER.\p"
	.string "I don't know what it's about, but it\n"
	.string "sounds fun. I'll go check it out!$"

MauvilleCity_PokemonCenter_1F_Text_BuyThunderStone:
	.string "MAUVILLE runs on electricity, and so\n"
	.string "do I! I sell THUNDER STONES.\p"
	.string "One will cost you ¥10000.\n"
	.string "Want one?$"

MauvilleCity_PokemonCenter_1F_Text_ThunderStoneThanks:
	.string "Pleasure doing business!\n"
	.string "Come back if you need another.$"

MauvilleCity_PokemonCenter_1F_Text_ThunderStoneDecline:
	.string "No? Come back if you change\n"
	.string "your mind.$"

MauvilleCity_PokemonCenter_1F_Text_ThunderStoneNoMoney:
	.string "Sorry, you don't have enough\n"
	.string "money for that.$"
