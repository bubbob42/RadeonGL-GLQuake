/*
 * shaderlate.c -- the card effects under fog (2026-12-12; RadeonGL
 * docs/concept-lerp-effects-2026-12.md, route A): the fog variants of the
 * three vertex programs, and their parameter.
 *
 * Under a vertex program the R200's TCL computes no fog factor. With GL_FOG
 * on, RadeonGL keeps the secondary colour in the output vertex format and the
 * pixel side mixes f x colour + (1 - f) x fog colour, f = the secondary
 * colour's alpha (GLBench shader.vp.fog, PASS on the card with RadeonGL
 * 0.61). alerpf.vp, uwarpf.vp and turbf.vp are alerp.vp, uwarp.vp and
 * turb.vp plus four instructions that write f there, from clip w (GLQuake
 * projects with glFrustum only, so w is the eye distance fixed-function fog
 * uses). gl_shaders.c binds them instead of the plain programs while gl_fog
 * is on; with gl_fog off nothing here runs.
 *
 * The variants are files, PROGDIR:fogvp/uwarpf.rvp, turbf.rvp and
 * alerpf.rvp (Makefile.radeongl copies shaders/<name>.rvp there; the
 * release installs them beside GLQuake), read at Sh_Init. As C arrays in
 * the program they made its code hunk 10.65 KB larger, and that alone cost
 * 0.3-0.6 % with fog off on the 68060: MEASURED on the A4000D 2026-12-12,
 * one rotated series, a control with the same 10.65 KB of dead code was as
 * slow, the build that reads files as fast as 1.9 (docs/Concept-Shaders-
 * 2026-12.md, section 5). A missing file leaves its effect on the 68k under
 * fog, as before, and the console names the file.
 *
 * A late module (Makefile.radeongl QLATE), as videolate.c: linked after
 * everything else, so that it moves no code of the game. It has no data of
 * its own either: the program objects live in gl_shaders.c, in the places
 * of the three "loaded" flags they replaced. The program loader moved here
 * from gl_shaders.c, and Sh_LayoutPad there makes up the rest, so that
 * object keeps its old size (code, data and zeroed data).
 *
 * The parameter, program.env[0] (shared by the three):
 *   (-1 / (end - start), end / (end - start), 0, 1)
 * so that f = d x env.x + env.y = (end - d) / (end - start), clamped to
 * env.z .. env.w; (0, 1, 0, 1) when end = start: no fog, as the fixed
 * function's clamped result. start and end are gl_fogstart and gl_fogend,
 * which R_Fog_BeginFrame gives glFogf in the same frame (r200shaders has no
 * state.fog binding).
 */

#include "quakedef.h"
#include "gl_shaders.h"

#include <proto/exec.h>
#include <proto/r200shaders.h>
#include <r200shaders.h>

#include <proto/dos.h>

/* one fog variant from PROGDIR:fogvp: *prog its object, or 0 when the file
 * is missing or the library refuses it (the console says which). The
 * library copies a program (RadeonGL VProg_Load), so the buffer goes back
 * at once. */
static void ShaderLate_File (ULONG *prog, const char *path, const char *name)
{
	BPTR	fh;
	LONG	len;
	UBYTE	*buf;

	*prog = 0;

	if (!(fh = Open ((STRPTR) path, MODE_OLDFILE)))
	{
		Con_Printf ("card effects: no %s\n", path);
		return;
	}

	Seek (fh, 0, OFFSET_END);
	len = Seek (fh, 0, OFFSET_BEGINNING);

	if (len > 0 && (buf = AllocVec (len, MEMF_ANY)))
	{
		if (Read (fh, buf, len) == len)
			Sh_LoadProgram (prog, buf, len, name);

		FreeVec (buf);
	}

	Close (fh);
}

extern cvar_t	gl_fogstart, gl_fogend;	// gl_fog.c

/* one program from a compiled blob; true when the library took it, else
 * *prog is 0 and the console says why (gl_shaders.c's Sh_Init for the
 * plain programs, ShaderLate_Load below for the variants; moved here from
 * gl_shaders.c with the fog work, which made room there for the rest) */
qboolean Sh_LoadProgram (ULONG *prog, const unsigned char *rvp, LONG len, const char *name)
{
	GLenum	err;

	while (glGetError () != GL_NO_ERROR)
		;

	r2sGenProgramsARB (1, prog);
	r2sBindProgramARB (GL_VERTEX_PROGRAM_ARB, *prog);
	r2sProgramStringARB (GL_VERTEX_PROGRAM_ARB, GL_PROGRAM_FORMAT_RVP_RGL, len, rvp);
	err = glGetError ();
	r2sBindProgramARB (GL_VERTEX_PROGRAM_ARB, 0);

	if (err != GL_NO_ERROR)
	{
		CONST_STRPTR	why = r2sGetProgramErrorStringARB ();

		Con_Printf ("card effects: %s refused (0x%x%s%s)\n", name, (unsigned) err,
			(why && why[0]) ? ": " : "", (why && why[0]) ? (const char *) why : "");
		r2sDeleteProgramsARB (1, prog);
		*prog = 0;
		return false;
	}

	return true;
}

/* Sh_Init, after the plain programs: a variant missing or refused leaves
 * its effect on the 68k under fog (and the console says why) */
void ShaderLate_Load (ULONG *uwarpf, ULONG *turbf, ULONG *alerpf)
{
	ShaderLate_File (uwarpf, "PROGDIR:fogvp/uwarpf.rvp", "uwarpf.vp");
	ShaderLate_File (turbf, "PROGDIR:fogvp/turbf.rvp", "turbf.vp");
	ShaderLate_File (alerpf, "PROGDIR:fogvp/alerpf.rvp", "alerpf.vp");

	if (*uwarpf || *turbf || *alerpf)
		Con_Printf ("card effects under fog:%s%s%s\n", *uwarpf ? " underwater warp" : "",
			*turbf ? (*uwarpf ? ", water warp" : " water warp") : "",
			*alerpf ? ((*uwarpf || *turbf) ? ", model interpolation" : " model interpolation") : "");
}

/* Sh_BeginFrame, once a frame while gl_fog is on: program.env[0], when a
 * card effect runs (sh_underwater, sh_turb, sh_lerp: the frame's programs) */
void ShaderLate_FogParam (void)
{
	FLOAT	e[4];
	float	start, end;

	if (!sh_underwater && !sh_turb && !sh_lerp)
		return;

	start = gl_fogstart.value;
	end = gl_fogend.value;

	e[0] = 0.0f;
	e[1] = 1.0f;

	if (end != start)
	{
		e[0] = -1.0f / (end - start);
		e[1] = end / (end - start);
	}

	e[2] = 0.0f;
	e[3] = 1.0f;
	r2sProgramEnvParameter4fvARB (GL_VERTEX_PROGRAM_ARB, 0, e);
}
