TrainerHill_BattleFloor_MapScripts::
	.byte 0

@ Hack: a match is always in progress on the battlefield, with spectators
@ around it. Tournaments will be run from this floor.

TrainerHill_BattleFloor_EventScript_Guide::
	msgbox TrainerHill_BattleFloor_Text_Guide, MSGBOX_NPC
	end

TrainerHill_BattleFloor_EventScript_TrainerLeft::
	lock
	msgbox TrainerHill_BattleFloor_Text_TrainerLeft, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleFloor_EventScript_TrainerRight::
	lock
	msgbox TrainerHill_BattleFloor_Text_TrainerRight, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleFloor_EventScript_Referee::
	lock
	msgbox TrainerHill_BattleFloor_Text_Referee, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleFloor_EventScript_FanNorth1::
	lock
	msgbox TrainerHill_BattleFloor_Text_FanNorth1, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleFloor_EventScript_FanNorth2::
	msgbox TrainerHill_BattleFloor_Text_FanNorth2, MSGBOX_NPC
	end

TrainerHill_BattleFloor_EventScript_FanNorth3::
	msgbox TrainerHill_BattleFloor_Text_FanNorth3, MSGBOX_NPC
	end

TrainerHill_BattleFloor_EventScript_FanSouth1::
	lock
	msgbox TrainerHill_BattleFloor_Text_FanSouth1, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleFloor_EventScript_FanSouth2::
	msgbox TrainerHill_BattleFloor_Text_FanSouth2, MSGBOX_NPC
	end

TrainerHill_BattleFloor_EventScript_FanWest::
	lock
	msgbox TrainerHill_BattleFloor_Text_FanWest, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleFloor_EventScript_FanEast::
	msgbox TrainerHill_BattleFloor_Text_FanEast, MSGBOX_NPC
	end

TrainerHill_BattleFloor_EventScript_Machoke::
	lock
	playmoncry SPECIES_MACHOKE, CRY_MODE_NORMAL
	msgbox TrainerHill_BattleFloor_Text_Machoke, MSGBOX_DEFAULT
	waitmoncry
	release
	end

TrainerHill_BattleFloor_EventScript_Breloom::
	lock
	playmoncry SPECIES_BRELOOM, CRY_MODE_NORMAL
	msgbox TrainerHill_BattleFloor_Text_Breloom, MSGBOX_DEFAULT
	waitmoncry
	release
	end

TrainerHill_BattleFloor_EventScript_Scoreboard::
	msgbox TrainerHill_BattleFloor_Text_Scoreboard, MSGBOX_SIGN
	end

TrainerHill_BattleFloor_Text_Guide:
	.string "This is the BATTLE FLOOR!\n"
	.string "TRAINERS come here to test their\l"
	.string "skills against each other.\p"
	.string "Tournaments will be held here\n"
	.string "soon. Please look forward to it!$"

TrainerHill_BattleFloor_Text_TrainerLeft:
	.string "Hang in there, MACHOKE!\n"
	.string "Use KARATE CHOP!$"

TrainerHill_BattleFloor_Text_TrainerRight:
	.string "Don't let up, BRELOOM!\n"
	.string "MACH PUNCH, now!$"

TrainerHill_BattleFloor_Text_Referee:
	.string "Quiet, please! A match is\n"
	.string "in progress!$"

TrainerHill_BattleFloor_Text_FanNorth1:
	.string "Whoa! Did you see that hit?$"

TrainerHill_BattleFloor_Text_FanNorth2:
	.string "I'm cheering for BRELOOM!\n"
	.string "Go, go, go!$"

TrainerHill_BattleFloor_Text_FanNorth3:
	.string "I come here every day just to\n"
	.string "watch the matches. Such passion!$"

TrainerHill_BattleFloor_Text_FanSouth1:
	.string "MACHOKE is tougher than it\n"
	.string "looks!$"

TrainerHill_BattleFloor_Text_FanSouth2:
	.string "Someday I'll battle down there too!$"

TrainerHill_BattleFloor_Text_FanWest:
	.string "It's anyone's match now…$"

TrainerHill_BattleFloor_Text_FanEast:
	.string "I brought snacks! Matches here\n"
	.string "can last a while.$"

TrainerHill_BattleFloor_Text_Machoke:
	.string "MACHOKE: Machooo!\p"
	.string "It's focused on the battle.$"

TrainerHill_BattleFloor_Text_Breloom:
	.string "BRELOOM: Breee!\p"
	.string "It's focused on the battle.$"

TrainerHill_BattleFloor_Text_Scoreboard:
	.string "SCOREBOARD\p"
	.string "MACHOKE vs. BRELOOM\n"
	.string "Match in progress!$"
