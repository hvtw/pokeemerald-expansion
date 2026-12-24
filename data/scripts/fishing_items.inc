@ Hack: fishing sometimes brings up an item (src/fishing_items.c).
@ VAR_0x8004: the item.
EventScript_FishedUpItem::
	lockall
	giveitem VAR_0x8004
	call_if_eq VAR_RESULT, FALSE, EventScript_FishedUpItemNoRoom
	releaseall
	end

EventScript_FishedUpItemNoRoom:
	msgbox Text_FishedUpItemNoRoom, MSGBOX_DEFAULT
	return

Text_FishedUpItemNoRoom:
	.string "It's one {STR_VAR_2}!\n"
	.string "But the Bag is full…\p"
	.string "The {STR_VAR_2} sank back\n"
	.string "into the water.$"
