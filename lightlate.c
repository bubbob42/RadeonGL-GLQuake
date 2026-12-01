/*
 * lightlate.c -- the lightmap array, allocated for the run's format at the
 * first level load (2026-12-01; why: lightroom.h).
 *
 * A late module (Makefile.radeongl QLATE), with no data of its own: the
 * pointer and the size live in gl_rsurf.c's 8 KB room. gl_rsurf.c's
 * GL_BuildLightmaps is renamed GL_BuildLightmapsBase (only gl_rmisc.c calls
 * it, from outside), so its object keeps its bytes. The format is chosen
 * there; LightmapBytes below makes the same choice from the same arguments
 * beforehand, and after the base has run its own lightmap_bytes is checked
 * against what was allocated.
 */

#include <exec/types.h>
#include <exec/memory.h>
#include <proto/exec.h>
#include <stabs.h>

#include "quakedef.h"
#include "lightroom.h"

extern int lightmap_bytes;              /* gl_rsurf.c: what the base chose */
void GL_BuildLightmapsBase (void);
void R_ClearLightPointCache (void);     /* gl_rlight.c */

/* a texel's bytes, as gl_rsurf.c GL_BuildLightmaps chooses the format:
 * 8-bit luminance by default; 4444 for .lit files (-litfiles) and -lm_4444;
 * then -lm_LUMINANCE, -lm_ALPHA (1), -lm_RGBA (4), -lm_RGB (565: 2) */
static int LightmapBytes (void)
{
	int	b;

	b = 1;
#ifdef LITFILES
	if (COM_CheckParm ("-litfiles"))
		b = 2;
#endif
	if (COM_CheckParm ("-lm_4444"))
		b = 2;

	if (COM_CheckParm ("-lm_LUMINANCE"))
		b = 1;
	else if (COM_CheckParm ("-lm_ALPHA"))
		b = 1;
	else if (COM_CheckParm ("-lm_RGBA"))
		b = 4;
	else if (COM_CheckParm ("-lm_RGB"))
		b = 2;

	return b;
}

void LightLate_Free (void)
{
	if (lightmap_room.data)
		FreeVec (lightmap_room.data);

	lightmap_room.data = NULL;
	lightmap_room.bytes = 0;
}

ADD2EXIT (LightLate_Free, -10);

void GL_BuildLightmaps (void)
{
	int	b;
	ULONG	n;

	b = LightmapBytes ();

	if (lightmap_room.data == NULL || lightmap_room.bytes < b)
	{
		LightLate_Free ();
		n = (ULONG) b * LIGHTROOM_MAPS * LIGHTROOM_BLOCK * LIGHTROOM_BLOCK;
		lightmap_room.data = AllocVec (n, MEMF_FAST | MEMF_CLEAR);

		if (!lightmap_room.data)
			lightmap_room.data = AllocVec (n, MEMF_ANY | MEMF_CLEAR);

		if (!lightmap_room.data)
			Sys_Error ("Not enough memory for the lightmaps (%lu bytes in one piece)", n);

		lightmap_room.bytes = b;
	}

	GL_BuildLightmapsBase ();

	if (lightmap_bytes > lightmap_room.bytes)
		Sys_Error ("Lightmaps of %d bytes a texel, allocated for %d", lightmap_bytes, lightmap_room.bytes);

	/* the base's last call, moved here so that gl_rsurf.o keeps its size */
	R_ClearLightPointCache ();
}
