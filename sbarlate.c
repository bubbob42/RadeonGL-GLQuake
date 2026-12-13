/*
 * sbarlate.c -- the HUD in one row (sbar.c, 2026-11-29).
 *
 * At viewsize 110 (sb_lines 24: stock Quake drops the inventory row there)
 * with the 2D at least 640 wide and sbar_onerow 1, Sbar_Draw draws the
 * inventory row beside the status row instead of above it: both are 320
 * wide. sbar.c draws exactly as before; the rows are moved here, with the
 * modelview (every Sbar draw is drawn before it returns, gl_draw.c), in 2D
 * units:
 *
 *                      inventory row    status row    mini scoreboard
 *   single player      -160, +24        +160          -
 *   deathmatch            0, +24        +320          +320, when the 2D
 *                                                     has room for it
 *
 * (single player: the pair centred, as the status row was; deathmatch:
 * from the left edge, as there.) The pictures are resampled to powers of
 * two (24 rows to 32), so some pixel rows fall exactly between two texel
 * rows; any move of a picture -- other 2D coordinates, the modelview, the
 * viewport -- may tip a few of those the other way (null card, 640 x 480:
 * 5 pixels of the moved status row against the stock one, the same 5
 * whichever way it was moved). The modelview places in 2D units for every
 * screen mode.
 *
 * A late module. The first one-row HUD added offsets in the Sbar_Draw*
 * helpers and kept its variables in sbar.c: sbar.o grew 1.7 KB, its data
 * moved, and GLQuake measured 0.2-0.3 % slower on the 68060 with that code
 * not even running (A/B ab_hud, ab_hud2, ab_hud3, 2026-11-29). Now sbar.o
 * keeps exactly its 1.7.1 size (Sbar_FinaleOverlay below), and nothing
 * behind it moves.
 *
 * It has no data and no BSS of its own, and is linked after the libraries
 * too (Makefile.radeongl), so that no code or data of GLQuake or its
 * libraries moves: its two variables are common symbols (not initialised,
 * not static), which the linker puts at the very end, after every other.
 * Hence the cvar is filled in at run time, not initialised.
 */

#include "quakedef.h"

cvar_t	sbar_onerow;	// filled in by Sbar_OneRowInit
int	sbar_onerow_on;	// set by Sbar_OneRow every frame

void Sbar_OneRowInit (void)
{
	sbar_onerow.name = "sbar_onerow";
	sbar_onerow.string = "1";
	sbar_onerow.archive = true;
	Cvar_RegisterVariable (&sbar_onerow);
	Sbar_CacheInit ();	/* sbar_cache: the status bar from a cache (sbarcache.c) */
}

qboolean Sbar_OneRow (void)
{
	Sbar_CacheBegin ();	/* the ops of the bar are noted from here (sbarcache.c) */
	sbar_onerow_on = 0;

	if (!sbar_onerow.value || sb_lines != 24 || vid.width < 640 || cl.intermission)
		return sb_lines > 24;	// the inventory row above, or none

	sbar_onerow_on = 1;

	glPushMatrix ();
	glTranslatef ((cl.gametype == GAME_DEATHMATCH) ? 0.f : -160.f, 24.f, 0.f);
	return true;
}

void Sbar_OneRowNext (void)
{
	Sbar_CacheFlush ();	/* the inventory row is drawn, before the modelview moves */

	if (sbar_onerow_on)
		glTranslatef (320.f, -24.f, 0.f);	// both cases: status minus inventory
}

void Sbar_OneRowEnd (void)
{
	Sbar_CacheEnd ();	/* the status row is drawn, before the modelview is popped */

	if (sbar_onerow_on)
		glPopMatrix ();

	if (vid.width <= 320 || cl.gametype != GAME_DEATHMATCH)
		return;

	if (!sbar_onerow_on)
	{
		Sbar_MiniDeathmatchOverlay ();	// as in 1.7.1 (512 wide and up)
		return;
	}

	if (vid.width < 512 + 320)
		return;		// no room right of both rows

	glPushMatrix ();
	glTranslatef (320.f, 0.f, 0.f);
	Sbar_MiniDeathmatchOverlay ();
	glPopMatrix ();
}

/*
 * Moved here from sbar.c, unchanged, to keep sbar.o exactly as long as in
 * 1.7.1 (the sizes per processor at the end of sbar.c): the calls of the
 * one-row HUD made it longer, this function and the padding there give it
 * back.
 */
void Sbar_FinaleOverlay (void)
{
  	qpic_t  *pic;

  	scr_copyeverything = 1;

  	pic = Draw_CachePic ("gfx/finale.lmp");
  	Draw_TransPic ( (vid.width-pic->width)/2, 16, pic);
}
