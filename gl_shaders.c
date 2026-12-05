/*
 * gl_shaders.c -- optional card effects through r200shaders.library
 * (RadeonGL 0.60 and later): vertex programs on the R200 for work the 68k
 * does every frame today. docs/Concept-Shaders-2026-12.md.
 *
 * 2026-12-05, step 1: the underwater warp (r_waterwarp 1). Submerged
 * surfaces sit in static world chunks of their own (gl_rsurf.c); uwarp.vp
 * moves their vertices on the card, so the 68k neither warps nor sends them.
 * Step 2: the warp of water, lava, slime and teleporters. The world's turb
 * surfaces sit in a static array of their own (gl_rsurf.c); turb.vp computes
 * their texture coordinates on the card (EmitWaterPolys did it on the 68k
 * and sent every polygon in immediate mode).
 * Step 4: model frame interpolation. alerp.vp blends a model's two poses on
 * the card; both poses sit in one array the model fill cache keeps
 * (gl_rmain.c), so only the blend and the light go across per draw.
 *
 * The library is opened after the context exists, from the task that draws,
 * and closed before the context goes (lib/r2s/README.md in RadeonGL). Any
 * failure -- no library, a refused program -- leaves the effect on its 68k
 * path and says so once on the console. -noshaders: never opened.
 *
 * cvars (saved in config.cfg):
 *   gl_shaders        1  all card effects (0: the 68k paths)
 *   gl_sh_underwater  1  the underwater warp
 *   gl_sh_turb        1  water, lava, slime, teleporters
 *   gl_sh_lerp        1  model frame interpolation (r_interpolations 1)
 *   gl_sh_turbsize  256  their subdivision while the card warps them (at
 *                        map load; gl_subdivide_size, 1024, otherwise)
 * With gl_fog on both stay on the 68k: the programs write no fog factor.
 */

#include "quakedef.h"
#include "gl_shaders.h"

#include <proto/exec.h>
#include <proto/r200shaders.h>
#include <r200shaders.h>

#include "shaders/uwarp_rvp.h"
#include "shaders/turb_rvp.h"
#include "shaders/alerp_rvp.h"

struct Library	*R200ShadersBase;

cvar_t	gl_shaders = {"gl_shaders", "1", true};
cvar_t	gl_sh_underwater = {"gl_sh_underwater", "1", true};
cvar_t	gl_sh_turb = {"gl_sh_turb", "1", true};
cvar_t	gl_sh_turbsize = {"gl_sh_turbsize", "256", true};
cvar_t	gl_sh_lerp = {"gl_sh_lerp", "1", true};

extern cvar_t	gl_fog;		// gl_fog.c

int		sh_underwater;
int		sh_turb;
int		sh_lerp;

static ULONG	sh_uwarp;	// the program object, 0: none
static int	sh_uwarp_ok;	// loaded and accepted
static ULONG	sh_turbp;	// turb.vp
static int	sh_turb_ok;
static ULONG	sh_alerp;	// alerp.vp
static int	sh_lerp_ok;

void Sh_RegisterCvars (void)
{
	Cvar_RegisterVariable (&gl_shaders);
	Cvar_RegisterVariable (&gl_sh_underwater);
	Cvar_RegisterVariable (&gl_sh_turb);
	Cvar_RegisterVariable (&gl_sh_turbsize);
	Cvar_RegisterVariable (&gl_sh_lerp);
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
	sh_turb = 0;
	sh_turb_ok = 0;
	sh_lerp = 0;
	sh_lerp_ok = 0;

	if (R200ShadersBase || COM_CheckParm ("-noshaders"))
		return;

	R200ShadersBase = OpenLibrary ((STRPTR) R200SHADERS_NAME, R200SHADERS_VERSION);

	if (!R200ShadersBase)
	{
		Con_Printf ("card effects: no %s (RadeonGL 0.60 and later): the 68k draws them\n", R200SHADERS_NAME);
		return;
	}

	sh_uwarp_ok = Sh_LoadProgram (&sh_uwarp, UWARP_RVP, sizeof(UWARP_RVP), "uwarp.vp");
	sh_turb_ok = Sh_LoadProgram (&sh_turbp, TURB_RVP, sizeof(TURB_RVP), "turb.vp");
	sh_lerp_ok = Sh_LoadProgram (&sh_alerp, ALERP_RVP, sizeof(ALERP_RVP), "alerp.vp");
	Con_Printf ("card effects: %s %d.%d%s%s%s\n", R200SHADERS_NAME, R200ShadersBase->lib_Version,
		R200ShadersBase->lib_Revision, sh_uwarp_ok ? ", underwater warp" : "",
		sh_turb_ok ? ", water warp" : "", sh_lerp_ok ? ", model interpolation" : "");
}

void Sh_Shutdown (void)
{
	if (!R200ShadersBase)
		return;

	r2sDisable (GL_VERTEX_PROGRAM_ARB);

	if (sh_uwarp)
	{
		r2sDeleteProgramsARB (1, &sh_uwarp);
		sh_uwarp = 0;
	}

	if (sh_turbp)
	{
		r2sDeleteProgramsARB (1, &sh_turbp);
		sh_turbp = 0;
	}

	if (sh_alerp)
	{
		r2sDeleteProgramsARB (1, &sh_alerp);
		sh_alerp = 0;
	}

	sh_lerp_ok = 0;
	sh_lerp = 0;

	sh_uwarp_ok = 0;
	sh_underwater = 0;
	sh_turb_ok = 0;
	sh_turb = 0;
	CloseLibrary (R200ShadersBase);
	R200ShadersBase = NULL;
}

void Sh_BeginFrame (void)
{
	sh_underwater = sh_uwarp_ok && gl_shaders.value && gl_sh_underwater.value && !gl_fog.value;
	sh_turb = sh_turb_ok && gl_shaders.value && gl_sh_turb.value && !gl_fog.value;
	sh_lerp = sh_lerp_ok && gl_shaders.value && gl_sh_lerp.value && !gl_fog.value;
}

// realtime wrapped to [0, 2 pi): the sines repeat, and a wrapped angle keeps
// a float's precision after hours of play (no fmod: libnix sends it to a
// math library)
static FLOAT Sh_Time (void)
{
	double	turns;

	turns = realtime * (1.0 / (2.0 * M_PI));
	return (FLOAT) ((turns - (double) (long) turns) * (2.0 * M_PI));
}

void Sh_UnderwaterOn (void)
{
	FLOAT	k[4];

	k[0] = Sh_Time ();
	k[1] = k[2] = k[3] = 0.0f;

	r2sBindProgramARB (GL_VERTEX_PROGRAM_ARB, sh_uwarp);
	r2sProgramLocalParameter4fvARB (GL_VERTEX_PROGRAM_ARB, 0, k);
	r2sEnable (GL_VERTEX_PROGRAM_ARB);
}

void Sh_UnderwaterOff (void)
{
	r2sDisable (GL_VERTEX_PROGRAM_ARB);
}

void Sh_TurbOn (float alpha)
{
	FLOAT	k[4];
	FLOAT	col[4];

	k[0] = Sh_Time ();
	k[1] = k[2] = k[3] = 0.0f;
	col[0] = col[1] = col[2] = 1.0f;	// the colour R_DrawWaterSurfaces sets (glColor4f)
	col[3] = alpha;

	r2sBindProgramARB (GL_VERTEX_PROGRAM_ARB, sh_turbp);
	r2sProgramLocalParameter4fvARB (GL_VERTEX_PROGRAM_ARB, 0, k);
	r2sProgramLocalParameter4fvARB (GL_VERTEX_PROGRAM_ARB, 1, col);
	r2sEnable (GL_VERTEX_PROGRAM_ARB);
}

void Sh_TurbOff (void)
{
	r2sDisable (GL_VERTEX_PROGRAM_ARB);
}

/* At map load (GL_SubdivideSurface): will the card warp the water? Then it
 * is subdivided by gl_sh_turbsize. Switched off later, the 68k draws that
 * finer water until the next map. */
int Sh_TurbAtLoad (void)
{
	return sh_turb_ok && gl_shaders.value && gl_sh_turb.value && !gl_fog.value;
}

float Sh_TurbSubdivide (void)
{
	return gl_sh_turbsize.value;
}

void Sh_LerpOn (float blend, const float *light)
{
	FLOAT	k[4];
	FLOAT	l[4];

	k[0] = blend;
	k[1] = k[2] = k[3] = 0.0f;
	l[0] = light[0];
	l[1] = light[1];
	l[2] = light[2];
	l[3] = light[3];

	r2sBindProgramARB (GL_VERTEX_PROGRAM_ARB, sh_alerp);
	r2sProgramLocalParameter4fvARB (GL_VERTEX_PROGRAM_ARB, 0, k);
	r2sProgramLocalParameter4fvARB (GL_VERTEX_PROGRAM_ARB, 1, l);
	r2sEnable (GL_VERTEX_PROGRAM_ARB);
}

void Sh_LerpOff (void)
{
	r2sDisable (GL_VERTEX_PROGRAM_ARB);
}
