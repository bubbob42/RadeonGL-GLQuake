/*
 * in_aar.c -- Amiga rawkeys and mouse deltas for GLQuake.
 * The rawkey numbers are the Amiga hardware map. Not copied from a port.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "quakedef.h"
#include <aar/app.h>

static cvar_t m_filter = {"m_filter", "0"};
static int mouse_x, mouse_y, old_mouse_x, old_mouse_y;
static int mx_accum, my_accum;
static int mouse_buttons_state;
static int joy_x, joy_y;
static int joy_buttons;
static int shift_down, ctrl_down, alt_down;

/* US Amiga rawkey -> Quake key. 0 means ignore. Keypad digits are ASCII. */
static const unsigned char raw_to_key[128] = {
	'`', '1', '2', '3', '4', '5', '6', '7',
	'8', '9', '0', '-', '=', '\\', 0, '0',
	'q', 'w', 'e', 'r', 't', 'y', 'u', 'i',
	'o', 'p', '[', ']', 0, '1', '2', '3',
	'a', 's', 'd', 'f', 'g', 'h', 'j', 'k',
	'l', ';', '\'', 0, 0, '4', '5', '6',
	0, 'z', 'x', 'c', 'v', 'b', 'n', 'm',
	',', '.', '/', 0, '.', '7', '8', '9',
	' ', K_BACKSPACE, K_TAB, K_ENTER, K_ENTER, K_ESCAPE, K_DEL, 0,
	0, 0, '-', 0, K_UPARROW, K_DOWNARROW, K_RIGHTARROW, K_LEFTARROW,
	K_F1, K_F2, K_F3, K_F4, K_F5, K_F6, K_F7, K_F8,
	K_F9, K_F10, '(', ')', '/', '*', '+', K_PAUSE,
	K_SHIFT, K_SHIFT, 0, K_CTRL, K_ALT, K_ALT, 0, 0
};

static int map_rawkey(unsigned code)
{
	if (code >= 128)
		return 0;
	return raw_to_key[code];
}

static void qualifier_edges(unsigned buttons)
{
	int shift = (buttons & 0x0003) != 0;
	int ctrl = (buttons & 0x0008) != 0;
	int alt = (buttons & 0x0030) != 0;

	if (shift != shift_down) {
		shift_down = shift;
		Key_Event(K_SHIFT, shift);
	}
	if (ctrl != ctrl_down) {
		ctrl_down = ctrl;
		Key_Event(K_CTRL, ctrl);
	}
	if (alt != alt_down) {
		alt_down = alt;
		Key_Event(K_ALT, alt);
	}
}

static void mouse_buttons(unsigned buttons)
{
	int state = buttons & (AAR_MOUSE_LEFT | AAR_MOUSE_RIGHT | AAR_MOUSE_MIDDLE);
	int i;

	for (i = 0; i < 3; i++) {
		int bit = 1 << i;
		if ((state & bit) && !(mouse_buttons_state & bit))
			Key_Event(K_MOUSE1 + i, true);
		if (!(state & bit) && (mouse_buttons_state & bit))
			Key_Event(K_MOUSE1 + i, false);
	}
	mouse_buttons_state = state;
}

static void joy_buttons_update(unsigned buttons)
{
	int state = (int)(buttons & 0x000f);
	int i;

	for (i = 0; i < 4; i++) {
		int bit = 1 << i;
		if ((state & bit) && !(joy_buttons & bit))
			Key_Event(K_JOY1 + i, true);
		if (!(state & bit) && (joy_buttons & bit))
			Key_Event(K_JOY1 + i, false);
	}
	joy_buttons = state;
}

void Sys_SendKeyEvents(void)
{
	aar_event ev[16];
	uint32_t n = 0;
	uint32_t i;

	if (aar_event_poll(ev, 16, &n) != AAR_OK)
		return;
	for (i = 0; i < n; i++) {
		unsigned code = ev[i].code;
		int down = ev[i].type == AAR_EV_KEY_DOWN;
		if (ev[i].type == AAR_EV_STOP)
			continue;

		if (ev[i].type == AAR_EV_KEY_DOWN || ev[i].type == AAR_EV_KEY_UP) {
			int key;
			qualifier_edges(ev[i].buttons);
			key = map_rawkey(code);
			if (key)
				Key_Event(key, down);
			continue;
		}
		if (ev[i].type == AAR_EV_MOUSE) {
			mx_accum += ev[i].dx;
			my_accum += ev[i].dy;
			mouse_buttons(ev[i].buttons);
			continue;
		}
		if (ev[i].type == AAR_EV_JOY) {
			joy_x = ev[i].dx;
			joy_y = ev[i].dy;
			joy_buttons_update(ev[i].buttons);
			continue;
		}
		if (ev[i].type == AAR_EV_WHEEL && ev[i].dy) {
			int key = ev[i].dy < 0 ? K_MWHEELUP : K_MWHEELDOWN;
			Key_Event(key, true);
			Key_Event(key, false);
		}
	}
}


void IN_Init(void)
{
	Cvar_RegisterVariable(&m_filter);
}

void IN_Shutdown(void)
{
}

void IN_Commands(void)
{
}

void IN_Move(usercmd_t *cmd)
{
	float mx, my;
	int mlook = IN_MLOOK_ON();

	mx = (float)mx_accum;
	my = (float)my_accum;
	mx_accum = 0;
	my_accum = 0;

	if (m_filter.value) {
		mouse_x = (int)((mx + old_mouse_x) * 0.5f);
		mouse_y = (int)((my + old_mouse_y) * 0.5f);
	} else {
		mouse_x = (int)mx;
		mouse_y = (int)my;
	}
	old_mouse_x = (int)mx;
	old_mouse_y = (int)my;

	mouse_x = (int)(mouse_x * sensitivity.value);
	mouse_y = (int)(mouse_y * sensitivity.value);

	if ((in_strafe.state & 1) || (lookstrafe.value && mlook))
		cmd->sidemove += m_side.value * mouse_x;
	else
		cl.viewangles[YAW] -= m_yaw.value * mouse_x;

	if (mlook)
		V_StopPitchDrift();

	if (mlook && !(in_strafe.state & 1)) {
		cl.viewangles[PITCH] += m_pitch.value * mouse_y;
		if (cl.viewangles[PITCH] > 80)
			cl.viewangles[PITCH] = 80;
		if (cl.viewangles[PITCH] < -70)
			cl.viewangles[PITCH] = -70;
	} else {
		if ((in_strafe.state & 1) && noclip_anglehack)
			cmd->upmove -= m_forward.value * mouse_y;
		else
			cmd->forwardmove -= m_forward.value * mouse_y;
	}

	if (joy_x || joy_y) {
		float jx = (float)joy_x;
		float jy = (float)joy_y;
		if ((in_strafe.state & 1) || (lookstrafe.value && mlook))
			cmd->sidemove += m_side.value * jx * 8;
		else
			cl.viewangles[YAW] -= m_yaw.value * jx * 8;
		if ((in_mlook.state & 1) && !(in_strafe.state & 1))
			cl.viewangles[PITCH] += m_pitch.value * jy * 8;
		else
			cmd->forwardmove -= m_forward.value * jy * 8;
	}
}

void IN_ClearStates(void)
{
	mx_accum = my_accum = 0;
	mouse_x = mouse_y = 0;
	joy_x = joy_y = 0;
}
