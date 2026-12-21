LilycoveCity_House2_MapScripts::
	.byte 0

LilycoveCity_House2_EventScript_FatMan::
	lock
	faceplayer
	goto_if_set FLAG_RECEIVED_TM_REST, LilycoveCity_House2_EventScript_ReceivedRest
	msgbox LilycoveCity_House2_Text_NotAwakeYetHaveThis, MSGBOX_DEFAULT
	giveitem ITEM_TM_REST
	goto_if_eq VAR_RESULT, FALSE, Common_EventScript_ShowBagIsFull
	setflag FLAG_RECEIVED_TM_REST
	msgbox LilycoveCity_House2_Text_SleepIsEssential, MSGBOX_DEFAULT
	release
	end

LilycoveCity_House2_EventScript_ReceivedRest::
	msgbox LilycoveCity_House2_Text_SleepIsEssential, MSGBOX_DEFAULT
	release
	end

@ Hack: she moves a party Pokémon into another Poké Ball from the Bag (src/ball_changer.c).
LilycoveCity_House2_EventScript_BallChanger::
	lock
	faceplayer
	msgbox LilycoveCity_House2_Text_BallChangerIntro, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, LilycoveCity_House2_EventScript_BallChangerDecline
	msgbox LilycoveCity_House2_Text_BallChangerWhichMon, MSGBOX_DEFAULT
	special ChoosePartyMon
	goto_if_eq VAR_0x8004, PARTY_NOTHING_CHOSEN, LilycoveCity_House2_EventScript_BallChangerDecline
	special BallChanger_CheckChosenMon
	goto_if_eq VAR_RESULT, BALL_CHANGER_EGG, LilycoveCity_House2_EventScript_BallChangerEgg
	goto_if_eq VAR_RESULT, BALL_CHANGER_CHERISH, LilycoveCity_House2_EventScript_BallChangerCherish
	goto_if_eq VAR_RESULT, BALL_CHANGER_NOT_OWN, LilycoveCity_House2_EventScript_BallChangerNotOwn
	special BallChanger_PushBalls
	goto_if_eq VAR_RESULT, 0, LilycoveCity_House2_EventScript_BallChangerNoBalls
	message LilycoveCity_House2_Text_BallChangerWhichBall
	waitmessage
	dynmultistack 12, 1, FALSE, 6, FALSE, 0, DYN_MULTICHOICE_CB_SHOW_ITEM
	goto_if_eq VAR_RESULT, MULTI_B_PRESSED, LilycoveCity_House2_EventScript_BallChangerDecline
	copyvar VAR_0x8005, VAR_RESULT
	special BallChanger_Apply
	closemessage
	playse SE_BALL_OPEN
	waitse
	delay 30
	playse SE_BALL
	waitse
	msgbox LilycoveCity_House2_Text_BallChangerDone, MSGBOX_DEFAULT
	release
	end

LilycoveCity_House2_EventScript_BallChangerDecline::
	msgbox LilycoveCity_House2_Text_BallChangerDecline, MSGBOX_DEFAULT
	release
	end

LilycoveCity_House2_EventScript_BallChangerEgg::
	msgbox LilycoveCity_House2_Text_BallChangerEgg, MSGBOX_DEFAULT
	release
	end

LilycoveCity_House2_EventScript_BallChangerCherish::
	msgbox LilycoveCity_House2_Text_BallChangerCherish, MSGBOX_DEFAULT
	release
	end

LilycoveCity_House2_EventScript_BallChangerNotOwn::
	msgbox LilycoveCity_House2_Text_BallChangerNotOwn, MSGBOX_DEFAULT
	release
	end

LilycoveCity_House2_EventScript_BallChangerNoBalls::
	msgbox LilycoveCity_House2_Text_BallChangerNoBalls, MSGBOX_DEFAULT
	release
	end

LilycoveCity_House2_Text_BallChangerIntro:
	.string "Hi! I just love Poké Balls!\p"
	.string "If you give me a Poké Ball, I can\n"
	.string "move one of your Pokémon into it.\p"
	.string "Want me to change a Pokémon's\n"
	.string "Poké Ball?$"

LilycoveCity_House2_Text_BallChangerWhichMon:
	.string "Which Pokémon should I move?$"

LilycoveCity_House2_Text_BallChangerWhichBall:
	.string "{STR_VAR_1} is in a {STR_VAR_2}.\n"
	.string "Which Ball should it go in?$"

LilycoveCity_House2_Text_BallChangerDone:
	.string "Ta-da! {STR_VAR_1} is in its new\n"
	.string "{STR_VAR_2} now. It looks happy!$"

LilycoveCity_House2_Text_BallChangerDecline:
	.string "Oh, okay. Come back if you want\n"
	.string "a new look!$"

LilycoveCity_House2_Text_BallChangerEgg:
	.string "That's an Egg! I can't move it\n"
	.string "until it hatches.$"

LilycoveCity_House2_Text_BallChangerCherish:
	.string "{STR_VAR_1} is in a Cherish Ball!\p"
	.string "That Ball is a special memento.\n"
	.string "I wouldn't dream of changing it!$"

LilycoveCity_House2_Text_BallChangerNotOwn:
	.string "Hmm, {STR_VAR_1} was caught by\n"
	.string "another Trainer, wasn't it?\p"
	.string "The Ball it came in is part of its\n"
	.string "story. I'd better not change it.$"

LilycoveCity_House2_Text_BallChangerNoBalls:
	.string "Hmm… You don't have any other\n"
	.string "Poké Balls I could move\l"
	.string "{STR_VAR_1} into.$"

LilycoveCity_House2_Text_NotAwakeYetHaveThis:
	.string "Huh? What? What's that?\p"
	.string "I'm not near awake yet…\n"
	.string "You can have this…$"

LilycoveCity_House2_Text_SleepIsEssential:
	.string "Yawn…\p"
	.string "Sleep is essential for good health…\n"
	.string "Sleep and regain health…$"
