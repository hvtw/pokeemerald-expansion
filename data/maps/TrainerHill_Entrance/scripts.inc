TrainerHill_Entrance_MapScripts::
	map_script MAP_SCRIPT_ON_TRANSITION, TrainerHill_Entrance_OnTransition
	.byte 0

@ Hack: the Hill challenge (time trial, e-Reader floors, records, elevator) is
@ removed. Trainer Hill is a single-player training and battle hub.
TrainerHill_Entrance_OnTransition:
	setflag FLAG_LANDMARK_TRAINER_HILL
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
	msgbox TrainerHill_Entrance_Text_TrainingShopWelcome, MSGBOX_DEFAULT
	release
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

@ Hack: the middle clerk sells held items for battle. Like the TMs, the stock
@ grows with the badge count (each list includes the earlier tiers): type
@ boosters early, Leftovers at 6 badges, Choice Band at 8.
TrainerHill_Entrance_EventScript_HeldItemClerk::
	lock
	faceplayer
	message gText_HowMayIServeYou
	waitmessage
	goto_if_set FLAG_BADGE08_GET, TrainerHill_Entrance_EventScript_HeldItems8
	goto_if_set FLAG_BADGE06_GET, TrainerHill_Entrance_EventScript_HeldItems6
	goto_if_set FLAG_BADGE05_GET, TrainerHill_Entrance_EventScript_HeldItems5
	goto_if_set FLAG_BADGE04_GET, TrainerHill_Entrance_EventScript_HeldItems4
	goto_if_set FLAG_BADGE03_GET, TrainerHill_Entrance_EventScript_HeldItems3
	pokemart TrainerHill_Entrance_Pokemart_HeldItems0
	goto TrainerHill_Entrance_EventScript_HeldItemClerkEnd

TrainerHill_Entrance_EventScript_HeldItems3::
	pokemart TrainerHill_Entrance_Pokemart_HeldItems3
	goto TrainerHill_Entrance_EventScript_HeldItemClerkEnd

TrainerHill_Entrance_EventScript_HeldItems4::
	pokemart TrainerHill_Entrance_Pokemart_HeldItems4
	goto TrainerHill_Entrance_EventScript_HeldItemClerkEnd

TrainerHill_Entrance_EventScript_HeldItems5::
	pokemart TrainerHill_Entrance_Pokemart_HeldItems5
	goto TrainerHill_Entrance_EventScript_HeldItemClerkEnd

TrainerHill_Entrance_EventScript_HeldItems6::
	pokemart TrainerHill_Entrance_Pokemart_HeldItems6
	goto TrainerHill_Entrance_EventScript_HeldItemClerkEnd

TrainerHill_Entrance_EventScript_HeldItems8::
	pokemart TrainerHill_Entrance_Pokemart_HeldItems8
TrainerHill_Entrance_EventScript_HeldItemClerkEnd::
	msgbox gText_PleaseComeAgain, MSGBOX_DEFAULT
	release
	end

	.align 2
TrainerHill_Entrance_Pokemart_HeldItems0:
	.2byte ITEM_SILK_SCARF
	.2byte ITEM_CHARCOAL
	.2byte ITEM_MYSTIC_WATER
	.2byte ITEM_MIRACLE_SEED
	.2byte ITEM_MAGNET
	.2byte ITEM_SILVER_POWDER
	.2byte ITEM_SHARP_BEAK
	.2byte ITEM_SEA_INCENSE
	pokemartlistend

	.align 2
TrainerHill_Entrance_Pokemart_HeldItems3:
	.2byte ITEM_SILK_SCARF
	.2byte ITEM_CHARCOAL
	.2byte ITEM_MYSTIC_WATER
	.2byte ITEM_MIRACLE_SEED
	.2byte ITEM_MAGNET
	.2byte ITEM_SILVER_POWDER
	.2byte ITEM_SHARP_BEAK
	.2byte ITEM_SEA_INCENSE
	.2byte ITEM_NEVER_MELT_ICE
	.2byte ITEM_BLACK_BELT
	.2byte ITEM_POISON_BARB
	.2byte ITEM_SOFT_SAND
	.2byte ITEM_TWISTED_SPOON
	.2byte ITEM_HARD_STONE
	.2byte ITEM_SPELL_TAG
	.2byte ITEM_DRAGON_FANG
	.2byte ITEM_BLACK_GLASSES
	.2byte ITEM_METAL_COAT
	.2byte ITEM_WHITE_HERB
	.2byte ITEM_MENTAL_HERB
	pokemartlistend

	.align 2
TrainerHill_Entrance_Pokemart_HeldItems4:
	.2byte ITEM_SILK_SCARF
	.2byte ITEM_CHARCOAL
	.2byte ITEM_MYSTIC_WATER
	.2byte ITEM_MIRACLE_SEED
	.2byte ITEM_MAGNET
	.2byte ITEM_SILVER_POWDER
	.2byte ITEM_SHARP_BEAK
	.2byte ITEM_SEA_INCENSE
	.2byte ITEM_NEVER_MELT_ICE
	.2byte ITEM_BLACK_BELT
	.2byte ITEM_POISON_BARB
	.2byte ITEM_SOFT_SAND
	.2byte ITEM_TWISTED_SPOON
	.2byte ITEM_HARD_STONE
	.2byte ITEM_SPELL_TAG
	.2byte ITEM_DRAGON_FANG
	.2byte ITEM_BLACK_GLASSES
	.2byte ITEM_METAL_COAT
	.2byte ITEM_WHITE_HERB
	.2byte ITEM_MENTAL_HERB
	.2byte ITEM_QUICK_CLAW
	.2byte ITEM_KINGS_ROCK
	.2byte ITEM_FOCUS_BAND
	.2byte ITEM_LAX_INCENSE
	pokemartlistend

	.align 2
TrainerHill_Entrance_Pokemart_HeldItems5:
	.2byte ITEM_SILK_SCARF
	.2byte ITEM_CHARCOAL
	.2byte ITEM_MYSTIC_WATER
	.2byte ITEM_MIRACLE_SEED
	.2byte ITEM_MAGNET
	.2byte ITEM_SILVER_POWDER
	.2byte ITEM_SHARP_BEAK
	.2byte ITEM_SEA_INCENSE
	.2byte ITEM_NEVER_MELT_ICE
	.2byte ITEM_BLACK_BELT
	.2byte ITEM_POISON_BARB
	.2byte ITEM_SOFT_SAND
	.2byte ITEM_TWISTED_SPOON
	.2byte ITEM_HARD_STONE
	.2byte ITEM_SPELL_TAG
	.2byte ITEM_DRAGON_FANG
	.2byte ITEM_BLACK_GLASSES
	.2byte ITEM_METAL_COAT
	.2byte ITEM_WHITE_HERB
	.2byte ITEM_MENTAL_HERB
	.2byte ITEM_QUICK_CLAW
	.2byte ITEM_KINGS_ROCK
	.2byte ITEM_FOCUS_BAND
	.2byte ITEM_LAX_INCENSE
	.2byte ITEM_BRIGHT_POWDER
	.2byte ITEM_SCOPE_LENS
	.2byte ITEM_SHELL_BELL
	pokemartlistend

	.align 2
TrainerHill_Entrance_Pokemart_HeldItems6:
	.2byte ITEM_SILK_SCARF
	.2byte ITEM_CHARCOAL
	.2byte ITEM_MYSTIC_WATER
	.2byte ITEM_MIRACLE_SEED
	.2byte ITEM_MAGNET
	.2byte ITEM_SILVER_POWDER
	.2byte ITEM_SHARP_BEAK
	.2byte ITEM_SEA_INCENSE
	.2byte ITEM_NEVER_MELT_ICE
	.2byte ITEM_BLACK_BELT
	.2byte ITEM_POISON_BARB
	.2byte ITEM_SOFT_SAND
	.2byte ITEM_TWISTED_SPOON
	.2byte ITEM_HARD_STONE
	.2byte ITEM_SPELL_TAG
	.2byte ITEM_DRAGON_FANG
	.2byte ITEM_BLACK_GLASSES
	.2byte ITEM_METAL_COAT
	.2byte ITEM_WHITE_HERB
	.2byte ITEM_MENTAL_HERB
	.2byte ITEM_QUICK_CLAW
	.2byte ITEM_KINGS_ROCK
	.2byte ITEM_FOCUS_BAND
	.2byte ITEM_LAX_INCENSE
	.2byte ITEM_BRIGHT_POWDER
	.2byte ITEM_SCOPE_LENS
	.2byte ITEM_SHELL_BELL
	.2byte ITEM_LEFTOVERS
	pokemartlistend

	.align 2
TrainerHill_Entrance_Pokemart_HeldItems8:
	.2byte ITEM_SILK_SCARF
	.2byte ITEM_CHARCOAL
	.2byte ITEM_MYSTIC_WATER
	.2byte ITEM_MIRACLE_SEED
	.2byte ITEM_MAGNET
	.2byte ITEM_SILVER_POWDER
	.2byte ITEM_SHARP_BEAK
	.2byte ITEM_SEA_INCENSE
	.2byte ITEM_NEVER_MELT_ICE
	.2byte ITEM_BLACK_BELT
	.2byte ITEM_POISON_BARB
	.2byte ITEM_SOFT_SAND
	.2byte ITEM_TWISTED_SPOON
	.2byte ITEM_HARD_STONE
	.2byte ITEM_SPELL_TAG
	.2byte ITEM_DRAGON_FANG
	.2byte ITEM_BLACK_GLASSES
	.2byte ITEM_METAL_COAT
	.2byte ITEM_WHITE_HERB
	.2byte ITEM_MENTAL_HERB
	.2byte ITEM_QUICK_CLAW
	.2byte ITEM_KINGS_ROCK
	.2byte ITEM_FOCUS_BAND
	.2byte ITEM_LAX_INCENSE
	.2byte ITEM_BRIGHT_POWDER
	.2byte ITEM_SCOPE_LENS
	.2byte ITEM_SHELL_BELL
	.2byte ITEM_LEFTOVERS
	.2byte ITEM_CHOICE_BAND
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
	.2byte ITEM_TM_BUBBLE_BLAST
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
	.2byte ITEM_TM_BUBBLE_BLAST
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
	.2byte ITEM_TM_BUBBLE_BLAST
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
	.2byte ITEM_TM_BUBBLE_BLAST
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
	.2byte ITEM_TM_BUBBLE_BLAST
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
	.2byte ITEM_TM_BUBBLE_BLAST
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
	.string "Welcome to the TRAINER HILL, the\n"
	.string "place to train and battle!\p"
	.string "The clerk in the middle sells items\n"
	.string "for POKéMON to hold in battle. Better\l"
	.string "ones go on sale as you earn more\l"
	.string "GYM BADGES.\p"
	.string "The clerk on the right sells POWER\n"
	.string "items, vitamins and EV-lowering\l"
	.string "BERRIES.\p"
	.string "The clerk on the left sells TMs.\n"
	.string "Stronger TMs go on sale as you\l"
	.string "earn more GYM BADGES.\p"
	.string "Through the door behind me is the\n"
	.string "BATTLE HALL. Its stairs lead up to\l"
	.string "our coaches, who train one stat\l"
	.string "each for a fee, and above them to\l"
	.string "sparring partners who battle you as\l"
	.string "often as you like.$"
