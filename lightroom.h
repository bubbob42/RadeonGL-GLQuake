/*
 * lightroom.h -- where GLQuake's lightmap array lives (2026-12-01).
 *
 * It was 8 MB of BSS (4 bytes x 128 lightmaps x 128 x 128, sized for
 * 32-bit lightmaps whatever format the run used), and the BSS hunk -- one
 * piece LoadSeg must find before GLQuake prints a word -- was 15 MB with
 * it: on fragmented fast RAM the Shell said "not enough memory" (Warden's
 * report, 2026-11-30). Now lightlate.c allocates it at the first level
 * load, for the format this run chose (2 MB for the default 8-bit
 * lightmaps), and the BSS keeps an 8 KB room for its pointer: everything
 * behind it moves by whole 8 KB, so the 68060's cache sets stay where they
 * were (gl_rsurf.c's code is the same size: lea of the array and move of
 * the pointer are both 6 bytes).
 */
#ifndef LIGHTROOM_H
#define LIGHTROOM_H

#define LIGHTROOM_SIZE      8192
#define LIGHTROOM_MAPS      128     /* gl_rsurf.c MAX_LIGHTMAPS (checked there) */
#define LIGHTROOM_BLOCK     128     /* gl_rsurf.c BLOCK_WIDTH and BLOCK_HEIGHT */

struct LightmapRoom
{
    byte *data;                     /* the lightmaps, allocated by lightlate.c */
    int bytes;                      /* a texel's bytes they were allocated for */
    byte pad[LIGHTROOM_SIZE - sizeof(byte *) - sizeof(int)];
};

extern struct LightmapRoom lightmap_room;

#endif
