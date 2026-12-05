/*
 * gl_shaders.c -- optional card effects through r200shaders.library
 * (RadeonGL 0.60 and later): vertex programs on the R200 for work the 68k
 * does every frame today. docs/Concept-Shaders-2026-12.md.
 *
 * 2026-12-05, step 1: the underwater warp (r_waterwarp 1). Submerged
 * surfaces sit in static world chunks of their own (gl_rsurf.c); uwarp.vp
 * moves their vertices on the card, so the 68k neither warps nor sends them.
 *
 * The library is opened after the context exists, from the task that draws,
 * and closed before the context goes (lib/r2s/README.md in RadeonGL). Any
 * failure -- no library, a refused program -- leaves the effect on its 68k
 * path and says so once on the console. -noshaders: never opened.
 *
 * cvars (saved in config.cfg):
 *   gl_shaders        1  all card effects (0: the 68k paths)
 *   gl_sh_underwater  1  the underwater warp
 * With gl_fog on the warp stays on the 68k: uwarp.vp writes no fog factor.
 */

#include "quakedef.h"
#include "gl_shaders.h"

#include <proto/exec.h>
#include <proto/r200shaders.h>
#include <r200shaders.h>

#include "shaders/uwarp_rvp.h"

struct Library	*R200ShadersBase;

cvar_t	gl_shaders = {"gl_shaders", "1", true};
cvar_t	gl_sh_underwater = {"gl_sh_underwater", "1", true};

extern cvar_t	gl_fog;		// gl_fog.c

int		sh_underwater;

static ULONG	sh_uwarp;	// the program object, 0: none
static int	sh_uwarp_ok;	// loaded and accepted

void Sh_RegisterCvars (void)
{
	Cvar_RegisterVariable (&gl_shaders);
	Cvar_RegisterVariable (&gl_sh_underwater);
}

// one program from a compiled blob; true when the library took it
static qboolean Sh_LoadProgram (ULONG *prog, const unsigned char *rvp, LONG len, const char *name)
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

void Sh_Init (void)
{
	sh_underwater = 0;
	sh_uwarp_ok = 0;

	if (R200ShadersBase || COM_CheckParm ("-noshaders"))
		return;

	R200ShadersBase = OpenLibrary ((STRPTR) R200SHADERS_NAME, R200SHADERS_VERSION);

	if (!R200ShadersBase)
	{
		Con_Printf ("card effects: no %s (RadeonGL 0.60 and later): the 68k draws them\n", R200SHADERS_NAME);
		return;
	}

	sh_uwarp_ok = Sh_LoadProgram (&sh_uwarp, UWARP_RVP, sizeof(UWARP_RVP), "uwarp.vp");
	Con_Printf ("card effects: %s %d.%d%s\n", R200SHADERS_NAME, R200ShadersBase->lib_Version,
		R200ShadersBase->lib_Revision, sh_uwarp_ok ? ", underwater warp" : "");
}

void Sh_Shutdown (void)
{
	if (!R200ShadersBase)
		return;

	if (sh_uwarp)
	{
		r2sDisable (GL_VERTEX_PROGRAM_ARB);
		r2sDeleteProgramsARB (1, &sh_uwarp);
		sh_uwarp = 0;
	}

	sh_uwarp_ok = 0;
	sh_underwater = 0;
	CloseLibrary (R200ShadersBase);
	R200ShadersBase = NULL;
}

void Sh_BeginFrame (void)
{
	sh_underwater = sh_uwarp_ok && gl_shaders.value && gl_sh_underwater.value && !gl_fog.value;
}

void Sh_UnderwaterOn (void)
{
	FLOAT	k[4];
	double	turns;

	// the sine repeats every 2 pi: wrapped, the angle keeps a float's
	// precision (no fmod: libnix sends it to a math library)
	turns = realtime * (1.0 / (2.0 * M_PI));
	k[0] = (FLOAT) ((turns - (double) (long) turns) * (2.0 * M_PI));
	k[1] = k[2] = k[3] = 0.0f;

	r2sBindProgramARB (GL_VERTEX_PROGRAM_ARB, sh_uwarp);
	r2sProgramLocalParameter4fvARB (GL_VERTEX_PROGRAM_ARB, 0, k);
	r2sEnable (GL_VERTEX_PROGRAM_ARB);
}

void Sh_UnderwaterOff (void)
{
	r2sDisable (GL_VERTEX_PROGRAM_ARB);
}
