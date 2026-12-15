PetalburgCity_PokemonCenter_1F_MapScripts::
	map_script MAP_SCRIPT_ON_TRANSITION, PetalburgCity_PokemonCenter_1F_OnTransition
	map_script MAP_SCRIPT_ON_RESUME, CableClub_OnResume
	.byte 0

PetalburgCity_PokemonCenter_1F_OnTransition:
	setrespawn HEAL_LOCATION_PETALBURG_CITY
	call Common_EventScript_UpdateBrineyLocation
	end

PetalburgCity_PokemonCenter_1F_EventScript_Nurse::
	setvar VAR_0x800B, LOCALID_PETALBURG_NURSE
	call Common_EventScript_PkmnCenterNurse
	waitmessage
	waitbuttonpress
	release
	end

PetalburgCity_PokemonCenter_1F_EventScript_FatMan::
	msgbox PetalburgCity_PokemonCenter_1F_Text_PCStorageSystem, MSGBOX_NPC
	end

PetalburgCity_PokemonCenter_1F_EventScript_Youngster::
	msgbox PetalburgCity_PokemonCenter_1F_Text_OranBerryRegainedHP, MSGBOX_NPC
	end

PetalburgCity_PokemonCenter_1F_EventScript_Woman::
	lock
	faceplayer
	msgbox PetalburgCity_PokemonCenter_1F_Text_ManyTypesOfPokemon, MSGBOX_DEFAULT
	specialvar VAR_RESULT, IsStarterInParty
	goto_if_eq VAR_RESULT, TRUE, PetalburgCity_PokemonCenter_1F_EventScript_SayStarterTypeInfo
	release
	end

PetalburgCity_PokemonCenter_1F_EventScript_SayStarterTypeInfo::
	call_if_eq VAR_STARTER_MON, 0, PetalburgCity_PokemonCenter_1F_EventScript_SayTreeckoType
	call_if_eq VAR_STARTER_MON, 1, PetalburgCity_PokemonCenter_1F_EventScript_SayTorchicType
	call_if_eq VAR_STARTER_MON, 2, PetalburgCity_PokemonCenter_1F_EventScript_SayMudkipType
	release
	end

PetalburgCity_PokemonCenter_1F_EventScript_SayTreeckoType::
	msgbox PetalburgCity_PokemonCenter_1F_Text_TreeckoIsGrassType, MSGBOX_DEFAULT
	return

PetalburgCity_PokemonCenter_1F_EventScript_SayTorchicType::
	msgbox PetalburgCity_PokemonCenter_1F_Text_TorchicIsFireType, MSGBOX_DEFAULT
	return

PetalburgCity_PokemonCenter_1F_EventScript_SayMudkipType::
	msgbox PetalburgCity_PokemonCenter_1F_Text_MudkipIsWaterType, MSGBOX_DEFAULT
	return

PetalburgCity_PokemonCenter_1F_Text_PCStorageSystem:
	.string "That PC-based POKéMON Storage\n"
	.string "System…\p"
	.string "Whoever made it must be some kind\n"
	.string "of a scientific wizard!$"

PetalburgCity_PokemonCenter_1F_Text_OranBerryRegainedHP:
	.string "When my POKéMON ate an\n"
	.string "ORAN BERRY, it regained HP!$"

PetalburgCity_PokemonCenter_1F_Text_ManyTypesOfPokemon:
	.string "There are many types of POKéMON.\p"
	.string "All types have their strengths and\n"
	.string "weaknesses against other types.\p"
	.string "Depending on the types of POKéMON,\n"
	.string "a battle could be easy or hard.$"

PetalburgCity_PokemonCenter_1F_Text_TreeckoIsGrassType:
	.string "For example, your TREECKO\n"
	.string "is a GRASS type.\p"
	.string "It's strong against the WATER and\n"
	.string "GROUND types.\p"
	.string "But, it's weak against FIRE-type\n"
	.string "POKéMON.$"

PetalburgCity_PokemonCenter_1F_Text_TorchicIsFireType:
	.string "For example, your TORCHIC\n"
	.string "is a FIRE type.\p"
	.string "It's strong against the GRASS and\n"
	.string "BUG types.\p"
	.string "But, it's weak against WATER-type\n"
	.string "POKéMON.$"

PetalburgCity_PokemonCenter_1F_Text_MudkipIsWaterType:
	.string "For example, your MUDKIP\n"
	.string "is a WATER type.\p"
	.string "It's strong against the FIRE type.\p"
	.string "But, it's weak against GRASS-type\n"
	.string "and ELECTRIC-type POKéMON.$"


@ Hack: temporary Slowpoke trade for testing Delay in game. It can be done again and again; remove when done.
PetalburgCity_PokemonCenter_1F_EventScript_SlowpokeTrader::
	lock
	faceplayer
	ingame_trade INGAME_TRADE_SLOWPOKE, PetalburgCity_PokemonCenter_1F_Text_SlowpokeTradeOffer, PetalburgCity_PokemonCenter_1F_EventScript_SlowpokeTradeDeclined, PetalburgCity_PokemonCenter_1F_EventScript_SlowpokeTradeWrongMon, PetalburgCity_PokemonCenter_1F_Text_SlowpokeTradeDone
	release
	end

PetalburgCity_PokemonCenter_1F_EventScript_SlowpokeTradeDeclined::
	msgbox PetalburgCity_PokemonCenter_1F_Text_SlowpokeTradeDeclined, MSGBOX_DEFAULT
	release
	end

PetalburgCity_PokemonCenter_1F_EventScript_SlowpokeTradeWrongMon::
	bufferspeciesname STR_VAR_1, VAR_0x8009
	msgbox PetalburgCity_PokemonCenter_1F_Text_SlowpokeTradeWrongMon, MSGBOX_DEFAULT
	release
	end

PetalburgCity_PokemonCenter_1F_Text_SlowpokeTradeOffer:
	.string "My {STR_VAR_2} takes every hit…\n"
	.string "eventually. It's just slow to notice.\p"
	.string "I'll trade you my {STR_VAR_2} for\n"
	.string "a {STR_VAR_1} if you want.$"

PetalburgCity_PokemonCenter_1F_Text_SlowpokeTradeDone:
	.string "Take your time with it.\n"
	.string "It'll take its time with you.$"

PetalburgCity_PokemonCenter_1F_Text_SlowpokeTradeWrongMon:
	.string "Hm? That's not a {STR_VAR_1}.$"

PetalburgCity_PokemonCenter_1F_Text_SlowpokeTradeDeclined:
	.string "No rush. No rush at all.$"

@ Hack: temporary Delibird trade for testing Tail Bundle in game. It takes any Pokémon
@ (not an Egg) and can be done again and again; remove when done.
PetalburgCity_PokemonCenter_1F_EventScript_DelibirdTrader::
	lock
	faceplayer
	setvar VAR_0x8005, INGAME_TRADE_DELIBIRD
	specialvar VAR_0x8009, GetInGameTradeSpeciesInfo
	msgbox PetalburgCity_PokemonCenter_1F_Text_DelibirdTradeOffer, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, PetalburgCity_PokemonCenter_1F_EventScript_DelibirdTradeDeclined
	chooseboxmon SELECT_PC_MON_TRADE
	waitstate
	goto_if_eq VAR_0x8004, PARTY_NOTHING_CHOSEN, PetalburgCity_PokemonCenter_1F_EventScript_DelibirdTradeDeclined
	specialvar VAR_0x800B, GetTradeSpecies
	goto_if_eq VAR_0x800B, SPECIES_NONE, PetalburgCity_PokemonCenter_1F_EventScript_DelibirdTradeEgg
	special CreateInGameTradePokemon
	special DoInGameTradeScene
	msgbox PetalburgCity_PokemonCenter_1F_Text_DelibirdTradeDone, MSGBOX_DEFAULT
	release
	end

PetalburgCity_PokemonCenter_1F_EventScript_DelibirdTradeDeclined::
	msgbox PetalburgCity_PokemonCenter_1F_Text_DelibirdTradeDeclined, MSGBOX_DEFAULT
	release
	end

PetalburgCity_PokemonCenter_1F_EventScript_DelibirdTradeEgg::
	msgbox PetalburgCity_PokemonCenter_1F_Text_DelibirdTradeEgg, MSGBOX_DEFAULT
	release
	end

PetalburgCity_PokemonCenter_1F_Text_DelibirdTradeOffer:
	.string "My DELIBIRD carries three presents\n"
	.string "in its tail, all at once!\p"
	.string "I'll trade it for any POKéMON you\n"
	.string "like. Want to?$"

PetalburgCity_PokemonCenter_1F_Text_DelibirdTradeDone:
	.string "It's still holding its presents.\n"
	.string "Have fun with them!$"

PetalburgCity_PokemonCenter_1F_Text_DelibirdTradeEgg:
	.string "An EGG? I'd rather have a POKéMON\n"
	.string "that's already hatched.$"

PetalburgCity_PokemonCenter_1F_Text_DelibirdTradeDeclined:
	.string "Come back if you change your mind!$"
