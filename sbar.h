/*
Copyright (C) 1996-1997 Id Software, Inc.

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  

See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

*/

// the status bar is only redrawn if something has changed, but if anything
// does, the entire thing will be redrawn for the next vid.numpages frames.

#define SBAR_HEIGHT   24

extern  int     sb_lines;     // scan lines to draw

void Sbar_Init (void);

void Sbar_Changed (void);
// call whenever any of the client stats represented on the sbar changes

void Sbar_Draw (void);
// called every frame by screen

void Sbar_IntermissionOverlay (void);
// called each frame after the level has been completed

void Sbar_FinaleOverlay (void);

// the HUD in one row (sbarlate.c, 2026-11-29): at viewsize 110 with the 2D
// at least 640 wide and sbar_onerow 1, Sbar_Draw draws the inventory row
// beside the status row instead of above it
void Sbar_OneRowInit (void);	// Sbar_Init: registers sbar_onerow
qboolean Sbar_OneRow (void);	// true when the inventory row is drawn
void Sbar_OneRowNext (void);	// from the inventory row to the status row
void Sbar_OneRowEnd (void);	// and the deathmatch mini scoreboard
void Sbar_MiniDeathmatchOverlay (void);

// the status bar from a cache (sbarcache.c, 2026-12-13): Sbar_Draw's helpers
// note what the bar shows (Sbar_Rec*), and each part of the bar is drawn as
// one vertex array from texture pages, rebuilt only when what it shows changes
void Sbar_CacheInit (void);	// sbar_cache, -nosbarcache
void Sbar_CacheBegin (void);	// Sbar_OneRow: the ops are noted from here
void Sbar_CacheFlush (void);	// a part of the bar is done
void Sbar_CacheEnd (void);	// the bar is done
qpic_t *Sbar_PicFromWad (char *name);	// Draw_PicFromWad, with a copy of the pixels
void Sbar_RecPic (int x, int y, qpic_t *pic);
void Sbar_RecTransPic (int x, int y, qpic_t *pic);
void Sbar_RecChar (int x, int y, int num);
void Sbar_RecString (int x, int y, char *str);
void Sbar_RecFill (int x, int y, int w, int h, int c);
