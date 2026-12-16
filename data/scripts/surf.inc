EventScript_UseSurf::
	checkfieldmove FIELD_MOVE_SURF
	goto_if_eq VAR_RESULT, PARTY_SIZE, EventScript_EndUseSurf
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
	.string "WAILMER RAFT?$"

Text_PlayerUsedWailmerRaft:
	.string "{PLAYER} put the WAILMER RAFT in\n"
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
