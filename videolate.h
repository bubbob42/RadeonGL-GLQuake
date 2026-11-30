/*
 * videolate.h -- the Video Options pages' variables (videolate.c), kept in
 * menu.o (2026-11-30).
 *
 * videolate.c is a late module: linked after everything else, so that the
 * pages can grow without moving the game's code. Its own variables would
 * still move every variable behind them (the zeroed ones of the whole game:
 * MEASURED, 469 symbols 512 bytes further), so it has none: its tables are
 * constants (code), and what changes lives in menu.o, in the room the pages
 * left there -- menu.c defines these two, its pads make up the rest.
 */
#ifndef VIDEOLATE_H
#define VIDEOLATE_H

#define VIDEO_MAXMODES	40

/* zeroed (menu.o's .bss): the pages' state */
typedef struct
{
	vidmode_t	modes[VIDEO_MAXMODES];	// the Video Modes page's list
	int		nummodes, cursor;
	int		item;			// the Video Options page's cursor
} videostate_t;

/* set (menu.o's .data): supersampling */
typedef struct
{
	cvar_t		supersample;		// vid_supersample: -1 RadeonGL's own, 0, 2, 4
	int		ss_had;			// RadeonGLSupersample before the game: -1 not looked, 0 none, 1 ss_old
	char		ss_old[16];
	int		ss_settle;		// frames until two buffers follow a reopen asked with three (Video_SetSS)
} videodata_t;

#define VIDEODATA_INIT	{{"vid_supersample", "-1", true}, -1, "", 0}

extern videostate_t	video_state;
extern videodata_t	video_data;

#endif
