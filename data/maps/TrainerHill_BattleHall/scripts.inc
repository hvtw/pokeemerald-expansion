TrainerHill_BattleHall_MapScripts::
	.byte 0

@ Hack: the Battle Hall, through the lobby's doorway. A match is always in
@ progress on the battlefield, with spectators around it. Tournaments will be
@ run from here. The stairs lead up to the training and sparring floors.

@ Hack: tournaments (src/tournament.c). The guide runs the desk: three matches in a
@ row against random trainers from the cup's pool, healing in between. Losing ends
@ the run without a white-out. A prize Egg won with a full party waits with the
@ lobby attendant, and no new run starts until it's collected.
TrainerHill_BattleHall_EventScript_Guide::
	lock
	faceplayer
	goto_if_ne VAR_TOURNAMENT_EGG, SPECIES_NONE, TrainerHill_BattleHall_EventScript_TournamentEggWaiting
	message TrainerHill_BattleHall_Text_TournamentWelcome
	waitmessage
	dynmultipush TrainerHill_BattleHall_Text_RookieCup, TOURNAMENT_CUP_ROOKIE
	setvar VAR_0x8004, TOURNAMENT_CUP_CHALLENGER
	special Tournament_IsCupOpen
	call_if_eq VAR_RESULT, TRUE, TrainerHill_BattleHall_EventScript_PushChallengerCup
	setvar VAR_0x8004, TOURNAMENT_CUP_ACE
	special Tournament_IsCupOpen
	call_if_eq VAR_RESULT, TRUE, TrainerHill_BattleHall_EventScript_PushAceCup
	setvar VAR_0x8004, TOURNAMENT_CUP_VETERAN
	special Tournament_IsCupOpen
	call_if_eq VAR_RESULT, TRUE, TrainerHill_BattleHall_EventScript_PushVeteranCup
	setvar VAR_0x8004, TOURNAMENT_CUP_OPEN
	special Tournament_IsCupOpen
	call_if_eq VAR_RESULT, TRUE, TrainerHill_BattleHall_EventScript_PushOpenCup
	dynmultipush TrainerHill_BattleHall_Text_CupCancel, MULTI_B_PRESSED
	dynmultistack 0, 0, FALSE, 6, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	goto_if_eq VAR_RESULT, MULTI_B_PRESSED, TrainerHill_BattleHall_EventScript_TournamentDecline
	copyvar VAR_0x8004, VAR_RESULT
	special Tournament_BufferCupInfo
	msgbox gStringVar4, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, TrainerHill_BattleHall_EventScript_TournamentDecline
	special Tournament_CheckParty
	switch VAR_RESULT
	case TOURNAMENT_PARTY_OVER_CAP, TrainerHill_BattleHall_EventScript_TournamentOverCap
	case TOURNAMENT_PARTY_TOO_FEW, TrainerHill_BattleHall_EventScript_TournamentTooFew
	case TOURNAMENT_PARTY_NO_MONEY, TrainerHill_BattleHall_EventScript_TournamentNoMoney
	special Tournament_Begin
	special HealPlayerParty
	msgbox TrainerHill_BattleHall_Text_TournamentBegin, MSGBOX_DEFAULT
TrainerHill_BattleHall_EventScript_TournamentRound::
	special Tournament_PickOpponent
	msgbox TrainerHill_BattleHall_Text_TournamentRound, MSGBOX_DEFAULT
	closemessage
	@ Clear the flag first so the pool can be fought again and again.
	cleartrainerflag TRAINER_TOURNAMENT
	trainerbattle_no_intro TRAINER_TOURNAMENT, TrainerHill_BattleHall_Text_TournamentOpponentDefeat
	specialvar VAR_RESULT, GetBattleOutcome
	special HealPlayerParty
	goto_if_ne VAR_RESULT, B_OUTCOME_WON, TrainerHill_BattleHall_EventScript_TournamentLost
	special Tournament_AdvanceRound
	goto_if_eq VAR_RESULT, TRUE, TrainerHill_BattleHall_EventScript_TournamentWon
	msgbox TrainerHill_BattleHall_Text_TournamentNextRound, MSGBOX_DEFAULT
	goto TrainerHill_BattleHall_EventScript_TournamentRound

TrainerHill_BattleHall_EventScript_TournamentWon::
	special Tournament_GivePrize
	special Tournament_End
	playfanfare MUS_OBTAIN_ITEM
	message TrainerHill_BattleHall_Text_TournamentWon
	waitfanfare
	waitmessage
	waitbuttonpress
	switch VAR_RESULT
	case TOURNAMENT_PRIZE_EGG, TrainerHill_BattleHall_EventScript_TournamentPrizeEgg
	case TOURNAMENT_PRIZE_EGG_STORED, TrainerHill_BattleHall_EventScript_TournamentPrizeEggStored
	msgbox TrainerHill_BattleHall_Text_TournamentPrizeItem, MSGBOX_DEFAULT
	giveitem VAR_0x8005, VAR_0x8006
	msgbox TrainerHill_BattleHall_Text_TournamentComeAgain, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleHall_EventScript_TournamentPrizeEgg::
	msgbox TrainerHill_BattleHall_Text_TournamentPrizeEggIntro, MSGBOX_DEFAULT
	playfanfare MUS_OBTAIN_ITEM
	message TrainerHill_BattleHall_Text_TournamentPrizeEgg
	waitfanfare
	waitmessage
	waitbuttonpress
	msgbox TrainerHill_BattleHall_Text_TournamentComeAgain, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleHall_EventScript_TournamentPrizeEggStored::
	msgbox TrainerHill_BattleHall_Text_TournamentPrizeEggIntro, MSGBOX_DEFAULT
	msgbox TrainerHill_BattleHall_Text_TournamentPrizeEggStored, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleHall_EventScript_TournamentLost::
	special Tournament_End
	msgbox TrainerHill_BattleHall_Text_TournamentLost, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleHall_EventScript_PushChallengerCup::
	dynmultipush TrainerHill_BattleHall_Text_ChallengerCup, TOURNAMENT_CUP_CHALLENGER
	return

TrainerHill_BattleHall_EventScript_PushAceCup::
	dynmultipush TrainerHill_BattleHall_Text_AceCup, TOURNAMENT_CUP_ACE
	return

TrainerHill_BattleHall_EventScript_PushVeteranCup::
	dynmultipush TrainerHill_BattleHall_Text_VeteranCup, TOURNAMENT_CUP_VETERAN
	return

TrainerHill_BattleHall_EventScript_PushOpenCup::
	dynmultipush TrainerHill_BattleHall_Text_OpenCup, TOURNAMENT_CUP_OPEN
	return

TrainerHill_BattleHall_EventScript_TournamentOverCap::
	msgbox TrainerHill_BattleHall_Text_TournamentOverCap, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleHall_EventScript_TournamentTooFew::
	msgbox TrainerHill_BattleHall_Text_TournamentTooFew, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleHall_EventScript_TournamentNoMoney::
	msgbox TrainerHill_BattleHall_Text_TournamentNoMoney, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleHall_EventScript_TournamentEggWaiting::
	msgbox TrainerHill_BattleHall_Text_TournamentEggWaiting, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleHall_EventScript_TournamentDecline::
	msgbox TrainerHill_BattleHall_Text_TournamentDecline, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleHall_EventScript_TrainerLeft::
	lock
	msgbox TrainerHill_BattleHall_Text_TrainerLeft, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleHall_EventScript_TrainerRight::
	lock
	msgbox TrainerHill_BattleHall_Text_TrainerRight, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleHall_EventScript_Referee::
	lock
	msgbox TrainerHill_BattleHall_Text_Referee, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleHall_EventScript_FanNorth1::
	lock
	msgbox TrainerHill_BattleHall_Text_FanNorth1, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleHall_EventScript_FanNorth2::
	msgbox TrainerHill_BattleHall_Text_FanNorth2, MSGBOX_NPC
	end

TrainerHill_BattleHall_EventScript_FanNorth3::
	msgbox TrainerHill_BattleHall_Text_FanNorth3, MSGBOX_NPC
	end

TrainerHill_BattleHall_EventScript_FanSouth1::
	lock
	msgbox TrainerHill_BattleHall_Text_FanSouth1, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleHall_EventScript_FanSouth2::
	msgbox TrainerHill_BattleHall_Text_FanSouth2, MSGBOX_NPC
	end

TrainerHill_BattleHall_EventScript_FanWest::
	lock
	msgbox TrainerHill_BattleHall_Text_FanWest, MSGBOX_DEFAULT
	release
	end

TrainerHill_BattleHall_EventScript_FanEast::
	msgbox TrainerHill_BattleHall_Text_FanEast, MSGBOX_NPC
	end

TrainerHill_BattleHall_EventScript_Machoke::
	lock
	playmoncry SPECIES_MACHOKE, CRY_MODE_NORMAL
	msgbox TrainerHill_BattleHall_Text_Machoke, MSGBOX_DEFAULT
	waitmoncry
	release
	end

TrainerHill_BattleHall_EventScript_Breloom::
	lock
	playmoncry SPECIES_BRELOOM, CRY_MODE_NORMAL
	msgbox TrainerHill_BattleHall_Text_Breloom, MSGBOX_DEFAULT
	waitmoncry
	release
	end

TrainerHill_BattleHall_EventScript_Scoreboard::
	msgbox TrainerHill_BattleHall_Text_Scoreboard, MSGBOX_SIGN
	end

TrainerHill_BattleHall_Text_TrainerLeft:
	.string "Hang in there, MACHOKE!\n"
	.string "Use KARATE CHOP!$"

TrainerHill_BattleHall_Text_TrainerRight:
	.string "Don't let up, BRELOOM!\n"
	.string "MACH PUNCH, now!$"

TrainerHill_BattleHall_Text_Referee:
	.string "Quiet, please! A match is\n"
	.string "in progress!$"

TrainerHill_BattleHall_Text_FanNorth1:
	.string "Whoa! Did you see that hit?$"

TrainerHill_BattleHall_Text_FanNorth2:
	.string "I'm cheering for BRELOOM!\n"
	.string "Go, go, go!$"

TrainerHill_BattleHall_Text_FanNorth3:
	.string "I come here every day just to\n"
	.string "watch the matches. Such passion!$"

TrainerHill_BattleHall_Text_FanSouth1:
	.string "MACHOKE is tougher than it\n"
	.string "looks!$"

TrainerHill_BattleHall_Text_FanSouth2:
	.string "Someday I'll battle down there too!$"

TrainerHill_BattleHall_Text_FanWest:
	.string "It's anyone's match now…$"

TrainerHill_BattleHall_Text_FanEast:
	.string "I brought snacks! Matches here\n"
	.string "can last a while.$"

TrainerHill_BattleHall_Text_Machoke:
	.string "MACHOKE: Machooo!\p"
	.string "It's focused on the battle.$"

TrainerHill_BattleHall_Text_Breloom:
	.string "BRELOOM: Breee!\p"
	.string "It's focused on the battle.$"

TrainerHill_BattleHall_Text_Scoreboard:
	.string "SCOREBOARD\p"
	.string "MACHOKE vs. BRELOOM\n"
	.string "Match in progress!$"

TrainerHill_BattleHall_Text_TournamentWelcome:
	.string "Welcome to the tournament desk!\n"
	.string "Which cup would you like to enter?$"

TrainerHill_BattleHall_Text_RookieCup:
	.string "ROOKIE CUP$"

TrainerHill_BattleHall_Text_ChallengerCup:
	.string "CHALLENGER CUP$"

TrainerHill_BattleHall_Text_AceCup:
	.string "ACE CUP$"

TrainerHill_BattleHall_Text_VeteranCup:
	.string "VETERAN CUP$"

TrainerHill_BattleHall_Text_OpenCup:
	.string "OPEN CUP$"

TrainerHill_BattleHall_Text_CupCancel:
	.string "CANCEL$"

TrainerHill_BattleHall_Text_TournamentBegin:
	.string "Your POKéMON are healed and ready.\n"
	.string "Win three matches to take the cup!$"

TrainerHill_BattleHall_Text_TournamentRound:
	.string "It's {STR_VAR_1}! Your opponent is\n"
	.string "{STR_VAR_2}!$"

TrainerHill_BattleHall_Text_TournamentOpponentDefeat:
	.string "What a match!\n"
	.string "You've earned your win.$"

TrainerHill_BattleHall_Text_TournamentNextRound:
	.string "Well done! We've healed your\n"
	.string "POKéMON for the next round.$"

TrainerHill_BattleHall_Text_TournamentWon:
	.string "Congratulations! You've won the\n"
	.string "{STR_VAR_1}!\p"
	.string "{PLAYER} received ¥{STR_VAR_2}!$"

TrainerHill_BattleHall_Text_TournamentPrizeItem:
	.string "And here's your prize!$"

TrainerHill_BattleHall_Text_TournamentPrizeEggIntro:
	.string "And today's prize is something\n"
	.string "special… a POKéMON EGG!$"

TrainerHill_BattleHall_Text_TournamentPrizeEgg:
	.string "{PLAYER} received the EGG!$"

TrainerHill_BattleHall_Text_TournamentPrizeEggStored:
	.string "Your party is full, so the attendant\n"
	.string "in the lobby will hold it for you.\p"
	.string "Please pick it up before you enter\n"
	.string "another tournament!$"

TrainerHill_BattleHall_Text_TournamentComeAgain:
	.string "Come back and enter again anytime!$"

TrainerHill_BattleHall_Text_TournamentLost:
	.string "That's the end of your run. We've\n"
	.string "healed your POKéMON.\p"
	.string "Better luck next time!$"

TrainerHill_BattleHall_Text_TournamentOverCap:
	.string "Sorry, {STR_VAR_1} is over Lv. {STR_VAR_2}.\n"
	.string "Every POKéMON in your party has to\l"
	.string "be at or under the limit.$"

TrainerHill_BattleHall_Text_TournamentTooFew:
	.string "Sorry, this cup is double battles.\n"
	.string "You need at least two POKéMON.$"

TrainerHill_BattleHall_Text_TournamentNoMoney:
	.string "Sorry, you don't have enough money\n"
	.string "for the entry fee.$"

TrainerHill_BattleHall_Text_TournamentEggWaiting:
	.string "The attendant in the lobby is still\n"
	.string "holding the EGG you won.\p"
	.string "Please pick it up before you enter\n"
	.string "another tournament!$"

TrainerHill_BattleHall_Text_TournamentDecline:
	.string "Come back when you're ready\n"
	.string "to compete!$"
