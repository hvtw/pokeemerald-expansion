@ Hack: messages for statuses that wore off while walking (src/status_fade.c).
EventScript_StatusFade::
	lockall
EventScript_StatusFade_Loop:
	special BufferNextStatusFadeMessage
	goto_if_eq VAR_RESULT, FALSE, EventScript_StatusFade_End
	msgbox gStringVar4
	goto EventScript_StatusFade_Loop
EventScript_StatusFade_End:
	releaseall
	end
