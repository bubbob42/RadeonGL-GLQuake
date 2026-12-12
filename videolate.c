/*
 * videolate.c -- Options > Video Options and its Video Modes page (moved
 * here from menu.c, 2026-11-30), with Supersampling (RadeonGL 0.25's
 * RadeonGLSupersample).
 *
 * A late module, as sbarlate.c: linked after everything else, the
 * libraries too (Makefile.radeongl QLATE), so that adding to the menu
 * moves no code or data of the game. menu.c keeps exactly its 1.7.1 size
 * (Menu_LayoutPad there fills what left with this page); gl_vidamiga.c
 * keeps every byte -- VID_Init and VID_RegisterCvars are renamed there
 * (...Base: only host.c calls them, from outside), the wrappers below run
 * them with what supersampling needs before and after.
 *
 * Supersampling: RadeonGL draws the frame at twice the size and filters it
 * down when the screen opens with RadeonGLSupersample set (2x2, or 1x2:
 * twice as tall). GLQuake sets the variable LOCAL (only this process, as
 * RadeonGLFlip), from vid_supersample (saved): -1 leaves it alone (a
 * system-wide setting applies), 0 off, 2 the 1x2, 4 the 2x2 -- and puts it
 * back when the game ends. The library keeps to what the Radeon can draw,
 * 2048 pixels a side: 2x2 for screens up to 1024 x 1024, 1x2 up to 1024
 * tall, else off (and off where the card has no room). The variable holds
 * the player's choice for every size; the library steps down by itself.
 *
 * Conflicts: supersampling copies each frame, filtered, so the three-buffer
 * ways of Display sync are not used with it (the library opens two buffers
 * then): choosing it switches Display sync to vsync, Display sync offers
 * off and vsync only while it is on, and a three-buffer setting the screen
 * did not get (config.cfg, vid_sync from the console, a new size) becomes
 * vsync at the start and when this page opens.
 */
#include <exec/types.h>
#include <dos/dos.h>
#include <dos/var.h>
#include <proto/exec.h>
#include <proto/dos.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stabs.h>
#include <mgl/gl.h>

#include "quakedef.h"
#include "videolate.h"
#include "gl_shaders.h"

/* the variables, in menu.o (videolate.h) */
#define vid_supersample		video_data.supersample
#define ss_had			video_data.ss_had
#define ss_old			video_data.ss_old
#define ss_settle		video_data.ss_settle
#define video_modes		video_state.modes
#define video_nummodes		video_state.nummodes
#define video_cursor		video_state.cursor
#define video_item		video_state.item

/* menu.c's state (the same enum: the values below must match) */
extern enum {m_none, m_main, m_singleplayer, m_load, m_save, m_multiplayer, m_setup, m_net, m_options, m_video, m_videomodes, m_keys, m_help, m_quit, m_serialconfig, m_modemconfig, m_lanconfig, m_gameoptions, m_search, m_slist, m_detail, m_sound} m_state;
extern qboolean	m_entersound;

void M_Menu_Options_f (void);
void M_DrawCharacter (int cx, int line, int num);
void M_Print (int cx, int cy, char *str);
void M_PrintWhite (int cx, int cy, char *str);
void M_DrawPic (int x, int y, qpic_t *pic);

void M_Menu_Video_f (void);
void M_Menu_VideoModes_f (void);
void M_Video_Draw (void);
void M_Video_Key (int k);
void M_VideoModes_Draw (void);
void M_VideoModes_Key (int k);

/* gl_vidamiga.c */
extern int		numb;			// the buffers GLQuake asked for: 2 or 3
extern const char	*gl_extensions;
void VID_InitBase (unsigned char *palette);
void VID_RegisterCvarsBase (void);
void VID_SetVSync (qboolean on);
int VID_GetBuffering (void);
void VID_SetBuffering (int mode);

/* --- supersampling ---------------------------------------------------------------- */

#ifndef GL_RGL_SUPERSAMPLE
#define GL_RGL_SUPERSAMPLE	0x52474c07	// RadeonGL's GL_RGL_supersample (0.26)
#endif

/* what of want (0, 2 or 4) a w x h screen gets: the library's limits */
static int VID_SupersampleFits (int want, int w, int h)
{
	if (want >= 4 && w <= 1024 && h <= 1024)
		return 4;

	if (want >= 2 && w <= 2048 && h <= 1024)
		return 2;

	return 0;
}

/* RadeonGLSupersample for this process: 4 -> 2x2, 2 -> 1x2, 0 -> off */
static void SetSSVar (int ss)
{
	if (ss_had < 0)
		ss_had = (GetVar ("RadeonGLSupersample", ss_old, sizeof (ss_old), GVF_LOCAL_ONLY) > 0) ? 1 : 0;

	SetVar ("RadeonGLSupersample", (ss == 4) ? "2x2" : (ss == 2) ? "1x2" : "0", -1, GVF_LOCAL_ONLY);
}

/* as it was before the game: at exit (after VID_Shutdown), from libnix's exit
 * list -- not atexit (), whose object brings variables of its own */
void VideoLate_SSVarBack (void)
{
	if (ss_had == 1)
		SetVar ("RadeonGLSupersample", ss_old, -1, GVF_LOCAL_ONLY);
	else if (ss_had == 0)
		DeleteVar ("RadeonGLSupersample", GVF_LOCAL_ONLY);

	ss_had = -1;
}

ADD2EXIT (VideoLate_SSVarBack, -10);

/* the player's choice: -1 RadeonGL's own setting, else 0, 2 or 4 */
static int VID_GetSupersampleWish (void)
{
	int	v;

	v = (int) vid_supersample.value;
	return (v < 0) ? -1 : (v >= 4) ? 4 : (v >= 2) ? 2 : 0;
}

/* what the running screen got, as the library reports it (GL_RGL_supersample,
 * RadeonGL 0.26 and up): 4, 2 or 0; -1 when it cannot say (asked only where
 * the extension is listed: an older library would log GL_INVALID_ENUM).
 * why: the reason it is off, or NULL. */
static int VID_GetSupersample (const char **why)
{
	const char	*s;

	if (why)
		*why = NULL;

	if (!gl_extensions || !strstr (gl_extensions, "GL_RGL_supersample"))
		return -1;

	s = (const char *) glGetString (GL_RGL_SUPERSAMPLE);

	if (!s)
		return -1;

	if (!strcmp (s, "2x2"))
		return 4;

	if (!strcmp (s, "1x2") || !strcmp (s, "2x1"))
		return 2;

	if (why && !strncmp (s, "off: ", 5))
		*why = s + 5;

	return 0;
}

/* supersampling as the running screen has it -- the library's report, else
 * what the player's choice gets at this size (RadeonGL 0.25 cannot say) */
static int Video_SSNow (const char **why)
{
	int	e, w, h;

	e = VID_GetSupersample (why);

	if (e >= 0)
		return e;

	VID_GetSize (&w, &h);
	e = VID_GetSupersampleWish ();
	return (e > 0) ? VID_SupersampleFits (e, w, h) : 0;
}

static char *Video_SSName (int e)
{
	return (e == 4) ? "4x" : (e == 2) ? "2x" : "Off";
}

/* a supersampled screen has two buffers: where GLQuake asked for three
 * (the library opened two), it follows -- two, vertical sync, saved -- as
 * VID_SetBuffering (0) without opening the screen again */
static void Video_SSTwoBuffers (void)
{
	if (numb != 3 || Video_SSNow (NULL) == 0)
		return;

	Con_Printf ("Supersampling: two buffers, vertical sync\n");
	numb = 2;
	vid.numpages = 2;
	Cvar_SetValue ("vid_flipmode", 0);
	mglChooseNumberOfBuffers (2);
	VID_SetVSync (true);
}

/* the menu's switch, live: the screen opens anew, the new way. RadeonGL
 * opens a screen of the same size again only when something it compares
 * differs (Rgl_ResizeContext): the back buffer's size -- a supersampled
 * one is bigger, so going off or between 2x and 4x reopens with the same
 * buffering asked again -- or the buffering wish. Going on from a screen
 * that is not supersampled (MEASURED 2026-12-01, the user: with vsync,
 * Supersampling did not come on) therefore changes the buffering: from
 * three buffers to two with vsync, or from two to three for this one
 * reopen -- the library draws two, supersampled, as it does whenever both
 * are asked -- after which GLQuake follows with two and vsync
 * (Video_SSTwoBuffers, a frame later from the page: after the reopen). */
static void Video_SetSS (int want)
{
	int	w, h, was;

	was = Video_SSNow (NULL);
	Cvar_SetValue ("vid_supersample", want);
	SetSSVar (want);
	VID_GetSize (&w, &h);
	vid_switch_error[0] = 0;

	if (VID_SupersampleFits (want, w, h) > 0 && VID_GetBuffering () != 0)
		VID_SetSyncMode (1);
	else if (VID_SupersampleFits (want, w, h) > 0 && was == 0)
	{
		VID_SetBuffering (1);
		ss_settle = 3;
	}
	else
		VID_SetBuffering (VID_GetBuffering ());
}

/* gl_vidamiga.c's, and vid_supersample (config.cfg runs after this) */
void VID_RegisterCvars (void)
{
	VID_RegisterCvarsBase ();
	Cvar_RegisterVariable (&vid_supersample);
}

/* gl_vidamiga.c's, with RadeonGLSupersample set before the screen opens */
void VID_Init (unsigned char *palette)
{
	if (VID_GetSupersampleWish () >= 0)
		SetSSVar (VID_GetSupersampleWish ());

	VID_InitBase (palette);
	Video_SSTwoBuffers ();
}

/* --- the pages (menu.c until 2026-11-30) ------------------------------------------- */

/* VIDEO MENU (2026-11-06; 2026-11-13 three items, the user; 2026-11-22 four)

Options > Video Options: Choose screenmode (its own page, below), Display
sync (off, vsync, ScrollVPort, ChangeScreenBuffer or, 2026-11-13, the same
without the DispMessage wait, unsafe: VID_SetSyncMode, live,
saved as vid_vsync and vid_flipmode), Screen depth (16 or 32 bit, saved as
vid_bpp, from the next start) and, 2026-11-22, Texture filter (Sharp,
Bilinear, Trilinear: gl_texturemode, live, saved as that command in
config.cfg) and, 2026-11-25, Anisotropy (Off, 2x .. 16x up to the library's
maximum: gl_anisotropy, live, saved as that command) and Frame rate (Off or
On: drawfps, live, saved) and, 2026-11-30, Supersampling (Off, 2x, 4x:
RadeonGL 0.25's RadeonGLSupersample, live -- the screen opens anew --
saved as vid_supersample; 4x up to 1024 x 1024, 2x up to 1024 tall; with
it Display sync is off or vsync: three buffers are not used then) and,
2026-12-06, Interpolation (Off or On: r_interpolations, live, saved; On
(card) while the R200 blends the models' frames, gl_shaders.c) and,
2026-12-12, Fog (Off or On: gl_fog, live, saved; gl_fog.c's linear fog from
gl_fogstart to gl_fogend, off by default -- the card effects keep running
under it, gl_shaders.c). The help under the items starts one line higher
than before (16 below the last item, not 24), so it keeps its place.
*/

#define VIDEO_COLS	3

/* 2026-11-13 (the user): the Video Options page holds three items --
 * Choose screenmode (a page of its own, the modes as before), Display sync
 * (one chooser for the four ways a frame reaches the screen: off, vsync,
 * ScrollVPort, ChangeScreenBuffer -- the two separate items of 1.4 read as
 * independent, and they are not) and Screen depth (16 or 32 bit, from the
 * next start: the library keeps a screen's depth while it runs). */
#define VIDEO_ITEMS	9


/* Display sync's ways (VID_GetSyncMode), each with its cost in brackets
 * (the user, 2026-11-13): on a line of their own under the label, from x 48
 * -- the longest, 25 characters, would not fit beside it */
#define VIDEO_SYNCS	5

/* 2026-11-13: the fifth, ChangeScreenBuffer without waiting for the
 * DispMessage (Tim's way): Picasso96's maintainer says it is not safe, so
 * it says so. MEASURED on the A4000D (demo1): no faster than the fourth --
 * 21.6 fps at 1280 x 720 and 17.0 at 1920 x 1080 both ways (vsync 29.8 and
 * 22.5, ScrollVPort 26.7 and 21.9): the order above is the speed order.
 * 34 characters from x 48: the menu's last column. */
static char		*const video_sync[VIDEO_SYNCS] = {"off", "vsync (slower)", "ScrollVPort (fast)",
					  "ChangeScreenBuffer (slow)", "ChangeScreenBuffer (slow / unsafe)"};

/* 2026-11-13 late: the chooser goes through them fastest first; the
 * numbers (vid_sync, saved as vid_vsync and vid_flipmode) stay as they were.
 * 1.5.1 (2026-11-14): vsync is the default again (gl_vidamiga.c vid_flipmode).
 * MEASURED with RadeonGL 0.14 on the A4000D (demo1, 1280 x 720 / 1920 x
 * 1080): off 32.2 / 28.7 fps, ScrollVPort 32.1 / 30.6 (its helper below the
 * game now; 0.13: 26.6 / 21.9), vsync 29.9 / 22.4, ChangeScreenBuffer
 * 21.6 / 17.0, the same unsafe 21.6 / 17.0. */
static const int	video_sync_order[VIDEO_SYNCS] = {0, 2, 1, 3, 4};

/* the items' rows: Display sync's value takes the line under its label */
static const int	video_item_y[VIDEO_ITEMS] = {48, 56, 72, 80, 88, 96, 104, 112, 120};

/* 2026-11-22 (the user: "offer the filtering choice in video options"):
 * three of gl_texturemode's six modes, named for what they look like.
 * Bilinear is GLQuake's default. Sharp keeps the levels blended (no bands)
 * with square texels up close, as many players set software Quake's look.
 * A mode set from the console that is none of them shows as Custom; Enter
 * goes to Bilinear from there. The names hold with RadeonGL 0.18 and later:
 * up to 0.17 the R200 drew NEAREST_MIPMAP_LINEAR and LINEAR_MIPMAP_NEAREST
 * the wrong way round (RadeonGL src/r200/r200reg.h). */
#define VIDEO_FILTERS	3

static char		*const video_filter[VIDEO_FILTERS] = {"Sharp", "Bilinear", "Trilinear"};
static char		*const video_filter_mode[VIDEO_FILTERS] = {"GL_NEAREST_MIPMAP_LINEAR",
					  "GL_LINEAR_MIPMAP_NEAREST", "GL_LINEAR_MIPMAP_LINEAR"};
static char		*const video_filter_help[VIDEO_FILTERS] = {
	"Square texels, as software Quake",
	"Smooth, mip bands far off",
	"Smooth, no mip bands"};

/* 2026-11-25 (the user: "yes I want that"): anisotropic filtering, gl_draw.c
 * Draw_SetAnisotropy; the chooser walks 1, 2, 4 .. the library's maximum */
extern int Draw_MaxAnisotropy (void);
extern int Draw_Anisotropy (void);
extern void Draw_SetAnisotropy (int n);

/* the next (or, back, the previous) value, wrapping at the library's maximum */
static int Video_NextAniso (int back)
{
	int	a, m;

	a = Draw_Anisotropy ();
	m = Draw_MaxAnisotropy ();

	if (back)
		return (a <= 1) ? m : a / 2;

	return (a >= m) ? 1 : a * 2;
}

/* 2026-11-25 (the user: "add a menu option in video options to enable it",
 * the fps counter): drawfps, gl_screen.c SCR_DrawFPS, an archived cvar, so
 * config.cfg keeps it. The menu switches between 0 and 1; a 2 from the
 * console (the corner plus a console line each second) shows as such */
static float Video_DrawFps (void)
{
	return Cvar_VariableValue ("drawfps");
}

/* 2026-12-06 (the user: "interpolation looks great and deserves an entry in
 * video options!"): r_interpolations, gl_rmain.c, an archived cvar, off by
 * default. The card blends the models' frames (gl_shaders.c, alerp.vp) when
 * sh_lerp says so -- set each frame a map is drawn, read here after it --
 * and gl_smoothmodels is on (GL_DrawAliasFrame). With no map drawn the cvars
 * and the open r200shaders.library tell what the first frame will do; since
 * 2026-12-12 under gl_fog too (alerpf.vp, shaderlate.c). */
extern cvar_t		r_interpolations, gl_shaders, gl_sh_lerp, gl_fog;
extern struct Library	*R200ShadersBase;

static int Video_LerpCard (void)
{
	if (!gl_smoothmodels.value)
		return 0;

	if (!con_forcedup)
		return sh_lerp;

	return R200ShadersBase && gl_shaders.value && gl_sh_lerp.value;
}

/* the running filter's place in video_filter, -1 for another mode */
static int Video_FilterIndex (void)
{
	char	*name;
	int	i;

	name = Draw_TextureModeName ();

	if (!name)
		return -1;

	for (i = 0; i < VIDEO_FILTERS; i++)
		if (!Q_strcasecmp (name, video_filter_mode[i]))
			return i;

	return -1;
}

static char		*const video_sync_help[VIDEO_SYNCS] = {
	"Copied at once: fast, tears",
	"Copied behind the beam",
	"3 buffers, panned: fast",
	"3 buffers, Intuition switches",
	"As before, not waiting: unsafe"};

/* white text in lines of up to 34 characters, broken at spaces (the
 * menu's 320 pixels less the margins) */
static void Video_PrintWrapped (int x, int y, const char *s)
{
	char	line[36];
	int	n, cut;

	while (*s)
	{
		while (*s == ' ')
			s++;

		n = strlen (s);

		if (n > 34)
		{
			for (cut = 34; cut > 0 && s[cut] != ' '; cut--)
				;

			if (cut == 0)
				cut = 34;
		}
		else
			cut = n;

		memcpy (line, s, cut);
		line[cut] = 0;
		M_PrintWhite (x, y, line);
		s += cut;
		y += 8;
	}
}

static int Video_Rows (void)
{
	return (video_nummodes + VIDEO_COLS - 1) / VIDEO_COLS;
}

/* the depth saved for the next start: 16 or 32 */
static int Video_SavedBpp (void)
{
	return (Cvar_VariableValue ("vid_bpp") > 16) ? 32 : 16;
}

void M_Menu_Video_f (void)
{
	key_dest = key_menu;
	m_state = m_video;
	m_entersound = true;
	vid_switch_error[0] = 0;	// an old refusal is no news
	Video_SSTwoBuffers ();		// 2026-11-30: see the top of this file
}

void M_Video_Draw (void)
{
	qpic_t	*p;
	char	v[40];
	int	w, h, y, m, f, s;
	const char	*why;

	/* 2026-12-01: after a reopen asked with three buffers (Video_SetSS) */
	if (ss_settle > 0 && --ss_settle == 0)
		Video_SSTwoBuffers ();

	p = Draw_CachePic ("gfx/p_option.lmp");
	M_DrawPic ((320 - p->width) / 2, 4, p);
	M_PrintWhite (100, 32, "Video Options");

	VID_GetSize (&w, &h);
	m = VID_GetSyncMode ();

	M_Print (24, video_item_y[0], "Choose screenmode");
	sprintf (v, "%dx%d", w, h);
	M_Print (24 + 18 * 8, video_item_y[0], v);
	M_Print (24, video_item_y[1], "Display sync");
	M_Print (48, video_item_y[1] + 8, video_sync[m]);
	M_Print (24, video_item_y[2], "Screen depth");
	sprintf (v, "%d bit", Video_SavedBpp ());
	M_Print (24 + 18 * 8, video_item_y[2], v);
	f = Video_FilterIndex ();
	M_Print (24, video_item_y[3], "Texture filter");
	M_Print (24 + 18 * 8, video_item_y[3], f >= 0 ? video_filter[f] : "Custom");
	M_Print (24, video_item_y[4], "Anisotropy");

	if (Draw_MaxAnisotropy () < 2)
		strcpy (v, "none");
	else if (Draw_Anisotropy () < 2)
		strcpy (v, "Off");
	else
		sprintf (v, "%dx", Draw_Anisotropy ());

	M_Print (24 + 18 * 8, video_item_y[4], v);
	M_Print (24, video_item_y[5], "Frame rate");

	if (!Video_DrawFps ())
		strcpy (v, "Off");
	else if (Video_DrawFps () == 2)
		strcpy (v, "On + console");
	else
		strcpy (v, "On");

	M_Print (24 + 18 * 8, video_item_y[5], v);
	M_Print (24, video_item_y[6], "Supersampling");
	s = Video_SSNow (&why);
	strcpy (v, Video_SSName (s));

	if (s > 0 && VID_GetSupersampleWish () < 0)
		strcat (v, " (RadeonGL)");	// RadeonGL's own setting, not chosen here

	M_Print (24 + 18 * 8, video_item_y[6], v);
	M_Print (24, video_item_y[7], "Interpolation");
	M_Print (24 + 18 * 8, video_item_y[7], !r_interpolations.value ? "Off" : Video_LerpCard () ? "On (card)" : "On");
	M_Print (24, video_item_y[8], "Fog");
	M_Print (24 + 18 * 8, video_item_y[8], gl_fog.value ? "On" : "Off");

	M_DrawCharacter (24 - 12, video_item_y[video_item], 12 + ((int)(realtime * 4) & 1));

	y = video_item_y[VIDEO_ITEMS - 1] + 16;
	sprintf (v, "Running: %dx%d, %d bit%s", w, h, VID_GetBpp (), s == 4 ? ", 4x" : s == 2 ? ", 2x" : "");
	M_PrintWhite (48, y, v);

	// 2026-11-07: a refused switch says why, in place of the help
	if (vid_switch_error[0])
	{
		Video_PrintWrapped (24, y + 16, vid_switch_error);
		return;
	}

	switch (video_item)
	{
		case 0:
			M_Print (48, y + 16, "Enter lists the modes");
			break;

		case 1:
			M_Print (48, y + 16, video_sync_help[m]);

			if (s > 0)
				M_Print (48, y + 24, "Supersampling: off or vsync");
			else
				M_Print (48, y + 24, "Enter or arrows: the next");
			break;

		case 2:
			M_Print (48, y + 16, "Enter: 16 or 32 bit");

			if (Video_SavedBpp () != VID_GetBpp ())
				M_Print (48, y + 24, "From the next start");
			break;

		case 3:
			M_Print (48, y + 16, f >= 0 ? video_filter_help[f] : "Set by gl_texturemode");
			M_Print (48, y + 24, "Enter or arrows: the next");
			break;

		case 4:
			if (Draw_MaxAnisotropy () < 2)
			{
				M_Print (48, y + 16, "This minigl.library has none");
				break;
			}

			M_Print (48, y + 16, "Sharper floors and walls");
			M_Print (48, y + 24, "seen at a slant");

			/* MEASURED 2026-11-25 (RadeonGL GLFilt 0.4, a slanted floor):
			 * the R200 blends no mip levels under anisotropy */
			if (Draw_Anisotropy () > 1 && f == 2)
				M_Print (48, y + 32, "R200: Trilinear gets mip bands");

			M_Print (48, y + 40, "Enter or arrows: the next");
			break;

		case 5:
			M_Print (48, y + 16, "Frames a second, top right");
			M_Print (48, y + 24, "Enter or arrows: on or off");
			break;

		case 7:
			M_Print (48, y + 16, "Smooth model animation");
			M_Print (48, y + 24, Video_LerpCard () ? "Frames blended by the Radeon" : "Frames blended by the 68k");
			M_Print (48, y + 32, "Enter or arrows: on or off");
			break;

		case 8:
			M_Print (48, y + 16, "Far rooms fade into haze");
			M_Print (48, y + 24, "Enter or arrows: on or off");
			break;

		default:
			if (s > 0)
			{
				sprintf (v, "Smooth edges: drawn at %dx%d", s == 4 ? w * 2 : w, h * 2);
				M_Print (48, y + 16, v);
				M_Print (48, y + 24, "by the Radeon, little cost");
			}
			else if (why)
			{
				M_Print (48, y + 16, "Off:");
				Video_PrintWrapped (24, y + 24, why);
				break;
			}
			else if (VID_SupersampleFits (2, w, h) == 0)
			{
				M_Print (48, y + 16, "Not at this size:");
				M_Print (48, y + 24, "up to 1024 lines");
			}
			else
			{
				M_Print (48, y + 16, "Smooth edges, drawn bigger");
				M_Print (48, y + 24, "4x to 1024 wide, 2x 1024 tall");
			}

			M_Print (48, y + 32, "Enter or arrows: the next");
			break;
	}

	M_Print (48, y + 56, "Esc goes back");
}

void M_Video_Key (int k)
{
	int	step, back;

	step = 1;
	back = (k == K_LEFTARROW);

	switch (k)
	{
		case K_ESCAPE:
			M_Menu_Options_f ();
			break;

		case K_UPARROW:
			S_LocalSound ("misc/menu1.wav");
			video_item = (video_item + VIDEO_ITEMS - 1) % VIDEO_ITEMS;
			break;

		case K_DOWNARROW:
			S_LocalSound ("misc/menu1.wav");
			video_item = (video_item + 1) % VIDEO_ITEMS;
			break;

		case K_LEFTARROW:
		case K_RIGHTARROW:
		case K_ENTER:
			S_LocalSound (k == K_ENTER ? "misc/menu2.wav" : "misc/menu1.wav");

			if (video_item == 0)
			{
				if (k == K_ENTER || k == K_RIGHTARROW)
					M_Menu_VideoModes_f ();
			}
			else if (video_item == 1)
			{
				int	pos;

				vid_switch_error[0] = 0;

				/* 2026-11-30: with supersampling the copy alone, off or vsync */
				if (Video_SSNow (NULL) > 0)
				{
					VID_SetSyncMode (VID_GetSyncMode () == 1 ? 0 : 1);
					break;
				}

				if (back)
					step = VIDEO_SYNCS - 1;	// one back of the five ways

				for (pos = 0; pos < VIDEO_SYNCS - 1 && video_sync_order[pos] != VID_GetSyncMode (); pos++)
					;
				VID_SetSyncMode (video_sync_order[(pos + step) % VIDEO_SYNCS]);
			}
			else if (video_item == 2)
				Cvar_SetValue ("vid_bpp", Video_SavedBpp () == 16 ? 32 : 16);
			else if (video_item == 4)
			{
				if (Draw_MaxAnisotropy () >= 2)
					Draw_SetAnisotropy (Video_NextAniso (back));
			}
			else if (video_item == 5)
				Cvar_SetValue ("drawfps", Video_DrawFps () ? 0 : 1);
			else if (video_item == 6)
			{
				/* 2026-11-30: Off, 2x, 4x -- the values this size allows */
				static const int	ss_order[3] = {0, 2, 4};
				int		w, h, i, cur, v;

				VID_GetSize (&w, &h);
				cur = VID_GetSupersampleWish ();

				if (cur < 0)
					cur = Video_SSNow (NULL);

				for (i = 0; i < 2 && ss_order[i] != cur; i++)
					;

				do
				{
					i = back ? (i + 2) % 3 : (i + 1) % 3;
					v = ss_order[i];
				} while (v != 0 && VID_SupersampleFits (v, w, h) != v);

				if (v != VID_GetSupersampleWish ())
					Video_SetSS (v);
			}
			else if (video_item == 7)
				Cvar_SetValue ("r_interpolations", r_interpolations.value ? 0 : 1);
			else if (video_item == 8)
				Cvar_SetValue ("gl_fog", gl_fog.value ? 0 : 1);
			else
			{
				int	f;

				f = Video_FilterIndex ();

				if (f < 0)
					f = 1;	// Custom: Bilinear, GLQuake's default
				else
					f = (f + (back ? VIDEO_FILTERS - 1 : 1)) % VIDEO_FILTERS;

				Draw_SetTextureMode (video_filter_mode[f]);
			}
			break;
	}
}

/* Video Options > Choose screenmode (the 1.2-1.4 Video Modes page): the
 * screen modes the library offers (VID_ListModes, 5:4 to 16:9), in columns
 * as software Quake's; the running one in white. Enter switches live
 * (VID_SwitchMode: the library opens the new screen and keeps the textures)
 * and saves the choice (vid_width, vid_height, vid_modeid) for the next
 * start. A library that cannot switch keeps the size and says so. */
void M_Menu_VideoModes_f (void)
{
	int	w, h, i;

	key_dest = key_menu;
	m_state = m_videomodes;
	m_entersound = true;
	vid_switch_error[0] = 0;

	video_nummodes = VID_ListModes (video_modes, VIDEO_MAXMODES);
	VID_GetSize (&w, &h);
	video_cursor = 0;

	for (i = 0; i < video_nummodes; i++)
	{
		if (video_modes[i].width == w && video_modes[i].height == h)
			video_cursor = i;
	}
}

void M_VideoModes_Draw (void)
{
	qpic_t	*p;
	char	v[40];
	int	i, x, y, w, h, rows;

	p = Draw_CachePic ("gfx/vidmodes.lmp");
	M_DrawPic ((320 - p->width) / 2, 4, p);

	VID_GetSize (&w, &h);
	rows = Video_Rows ();

	for (i = 0; i < video_nummodes; i++)
	{
		x = 24 + (i / rows) * 104;
		y = 36 + (i % rows) * 8;
		sprintf (v, "%dx%d", video_modes[i].width, video_modes[i].height);

		if (video_modes[i].width == w && video_modes[i].height == h)
			M_PrintWhite (x, y, v);
		else
			M_Print (x, y, v);

		if (i == video_cursor)
			M_DrawCharacter (x - 12, y, 12 + ((int)(realtime * 4) & 1));
	}

	y = 36 + rows * 8 + 8;
	sprintf (v, "Running: %dx%d, %d bit", w, h, VID_GetBpp ());
	M_PrintWhite (48, y, v);

	if (vid_switch_error[0])
	{
		Video_PrintWrapped (24, y + 16, vid_switch_error);
		return;
	}

	M_Print (48, y + 16, "Enter switches the mode");

	/* 2026-11-30: what supersampling the mode under the cursor would get */
	if (VID_GetSupersampleWish () > 0)
	{
		sprintf (v, "Supersampling there: %s",
			 Video_SSName (VID_SupersampleFits (VID_GetSupersampleWish (),
							    video_modes[video_cursor].width,
							    video_modes[video_cursor].height)));
		M_Print (48, y + 24, v);
		M_Print (48, y + 32, "Esc goes back");
		return;
	}

	M_Print (48, y + 24, "Esc goes back");
}

void M_VideoModes_Key (int k)
{
	char	v[24];
	int	rows;

	rows = Video_Rows ();

	if (k == K_ESCAPE)
	{
		M_Menu_Video_f ();
		return;
	}

	if (video_nummodes == 0)
		return;

	switch (k)
	{
		case K_UPARROW:
			S_LocalSound ("misc/menu1.wav");
			video_cursor = (video_cursor + video_nummodes - 1) % video_nummodes;
			break;

		case K_DOWNARROW:
			S_LocalSound ("misc/menu1.wav");
			video_cursor = (video_cursor + 1) % video_nummodes;
			break;

		case K_LEFTARROW:
			S_LocalSound ("misc/menu1.wav");
			video_cursor -= rows;

			if (video_cursor < 0)
				video_cursor += rows * VIDEO_COLS;

			while (video_cursor >= video_nummodes)
				video_cursor -= rows;
			break;

		case K_RIGHTARROW:
			S_LocalSound ("misc/menu1.wav");
			video_cursor += rows;

			if (video_cursor >= video_nummodes)
				video_cursor %= rows;
			break;

		case K_ENTER:
			S_LocalSound ("misc/menu2.wav");
			/* 2026-11-30: supersampled there: two buffers (vsync), in the same reopen */
			if (VID_GetSupersampleWish () > 0 && VID_GetBuffering () != 0
			    && VID_SupersampleFits (VID_GetSupersampleWish (), video_modes[video_cursor].width,
						    video_modes[video_cursor].height) > 0)
				VID_SetSyncMode (1);

			VID_SwitchMode (video_modes[video_cursor].width, video_modes[video_cursor].height);
			sprintf (v, "%d", video_modes[video_cursor].width);
			Cvar_Set ("vid_width", v);
			sprintf (v, "%d", video_modes[video_cursor].height);
			Cvar_Set ("vid_height", v);
			sprintf (v, "%lu", video_modes[video_cursor].id);
			Cvar_Set ("vid_modeid", v);
			break;
	}
}
