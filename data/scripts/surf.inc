EventScript_UseSurf::
	checkfieldmove FIELD_MOVE_SURF
	goto_if_eq VAR_RESULT, PARTY_SIZE, EventScript_UseSurfNoMon @ Hack: HM tools.
	bufferpartymonnick STR_VAR_1, VAR_RESULT
	setfieldeffectargument 0, VAR_RESULT
	lockall
	msgbox gText_WantToUseSurf, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, EventScript_ReleaseUseSurf
	msgbox gText_PlayerUsedSurf, MSGBOX_DEFAULT
	dofieldeffect FLDEFF_USE_SURF
EventScript_ReleaseUseSurf::
	releaseall
EventScript_EndUseSurf::
	end

@ Hack: HM tools. Surf on the Wailmer Raft, no Pokémon needed (src/hm_tools.c).
@ A Pokémon that can Surf goes first; the raft is for when none can (also when
@ the only one that knows Surf is an Egg).
EventScript_UseSurfNoMon:
	checkitem ITEM_WAILMER_RAFT
	goto_if_eq VAR_RESULT, FALSE, EventScript_EndUseSurf
EventScript_UseWailmerRaft::
	lockall
	msgbox Text_WantToUseWailmerRaft, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, NO, EventScript_ReleaseUseSurf
	msgbox Text_PlayerUsedWailmerRaft, MSGBOX_DEFAULT
	setfieldeffectargument 0, HM_TOOLS_NO_MON
	dofieldeffect FLDEFF_USE_SURF
	releaseall
	end

Text_WantToUseWailmerRaft:
	.string "The water is dyed a deep blue…\p"
	.string "Would you like to ride the\n"
	.string "Wailmer Raft?$"

Text_PlayerUsedWailmerRaft:
	.string "{PLAYER} put the Wailmer Raft in\n"
	.string "the water and hopped on!$"

EventScript_CurrentTooFast::
	lockall
	checkfieldmove FIELD_MOVE_SURF
	goto_if_eq VAR_RESULT, FALSE, EventScript_CurrentTooFastEndMsg
	playse SE_SELECT
	msgbox Text_CurrentTooFast
EventScript_CurrentTooFastEndMsg::
	releaseall
	end
