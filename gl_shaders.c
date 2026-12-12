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
 *   gl_sh_lerpbatch   1  ... the program left on from one interpolated
 *                        model to the next (one switch a frame, not one a
 *                        model; 0: off after each model, the A/B)
 *   gl_sh_turbsize  256  their subdivision while the card warps them (at
 *                        map load; gl_subdivide_size, 1024, otherwise)
 *
 * Fog (2026-12-12; RadeonGL docs/concept-lerp-effects-2026-12.md): under a
 * vertex program the R200 computes no fog factor, and the pixel side would
 * mix by one nobody wrote (the solid fog colour). So with gl_fog on each
 * effect binds its fog variant -- alerpf.vp, uwarpf.vp, turbf.vp: the same
 * program plus the factor in the secondary colour's alpha, which the R200's
 * own fog stage reads -- and their program.env[0] is set once a frame. The
 * variants are files beside GLQuake (fogvp/, read by shaderlate.c: as
 * arrays in the program they cost 0.3-0.7 % with fog off); an effect whose
 * variant is missing stays on the 68k under fog, which the fixed function
 * fogs.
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
cvar_t	gl_sh_lerpbatch = {"gl_sh_lerpbatch", "1", true};

extern cvar_t	gl_fog;		// gl_fog.c

int		sh_underwater;
int		sh_turb;
int		sh_lerp;
static int	sh_lerp_on;	// alerp.vp enabled now (until Sh_LerpFlush)
static int	sh_lerp_batch;	// Sh_LerpBatch: Sh_LerpOff leaves it on

/* The program objects, 0: none (no library, or refused). Each fog variant
 * takes the place of the flag "loaded" it replaced (the object is the
 * flag), so this object's zeroed data keeps its size. */
static ULONG	sh_uwarp;	// uwarp.vp
static ULONG	sh_uwarpf;	// uwarpf.vp, bound while gl_fog is on (shaderlate.c)
static ULONG	sh_turbp;	// turb.vp
static ULONG	sh_turbpf;	// turbf.vp
static ULONG	sh_alerp;	// alerp.vp
static ULONG	sh_alerpf;	// alerpf.vp

void Sh_RegisterCvars (void)
{
	Cvar_RegisterVariable (&gl_shaders);
	Cvar_RegisterVariable (&gl_sh_underwater);
	Cvar_RegisterVariable (&gl_sh_turb);
	Cvar_RegisterVariable (&gl_sh_turbsize);
	Cvar_RegisterVariable (&gl_sh_lerp);
	Cvar_RegisterVariable (&gl_sh_lerpbatch);
}

void Sh_Init (void)
{
	sh_underwater = 0;
	sh_turb = 0;
	sh_lerp = 0;
	sh_lerp_on = 0;
	sh_lerp_batch = 0;

	if (R200ShadersBase || COM_CheckParm ("-noshaders"))
		return;

	R200ShadersBase = OpenLibrary ((STRPTR) R200SHADERS_NAME, R200SHADERS_VERSION);

	if (!R200ShadersBase)
	{
		Con_Printf ("card effects: no %s (RadeonGL 0.60 and later): the 68k draws them\n", R200SHADERS_NAME);
		return;
	}

	Sh_LoadProgram (&sh_uwarp, UWARP_RVP, sizeof(UWARP_RVP), "uwarp.vp");
	Sh_LoadProgram (&sh_turbp, TURB_RVP, sizeof(TURB_RVP), "turb.vp");
	Sh_LoadProgram (&sh_alerp, ALERP_RVP, sizeof(ALERP_RVP), "alerp.vp");
	Con_Printf ("card effects: %s %d.%d%s%s%s\n", R200SHADERS_NAME, R200ShadersBase->lib_Version,
		R200ShadersBase->lib_Revision, sh_uwarp ? ", underwater warp" : "",
		sh_turbp ? ", water warp" : "", sh_alerp ? ", model interpolation" : "");
	ShaderLate_Load (&sh_uwarpf, &sh_turbpf, &sh_alerpf);	// the fog variants
}

// out of line: inlined six times it would grow this object
static void __attribute__((noinline)) Sh_Delete (ULONG *prog)
{
	if (*prog)
	{
		r2sDeleteProgramsARB (1, prog);
		*prog = 0;
	}
}

void Sh_Shutdown (void)
{
	if (!R200ShadersBase)
		return;

	r2sDisable (GL_VERTEX_PROGRAM_ARB);
	Sh_Delete (&sh_uwarp);
	Sh_Delete (&sh_uwarpf);
	Sh_Delete (&sh_turbp);
	Sh_Delete (&sh_turbpf);
	Sh_Delete (&sh_alerp);
	Sh_Delete (&sh_alerpf);

	sh_lerp = 0;
	sh_lerp_on = 0;
	sh_lerp_batch = 0;
	sh_underwater = 0;
	sh_turb = 0;
	CloseLibrary (R200ShadersBase);
	R200ShadersBase = NULL;
}

/* At map load (GL_SubdivideSurface): will the card warp the water? Then it
 * is subdivided by gl_sh_turbsize. Switched off later, the 68k draws that
 * finer water until the next map. */
int Sh_TurbAtLoad (void)
{
	return sh_turbp && gl_shaders.value && gl_sh_turb.value && (!gl_fog.value || sh_turbpf);
}

/* 2026-12-12: the fog work moved the program loader to shaderlate.c and
 * changed Sh_BeginFrame. This pad in front of Sh_BeginFrame puts the
 * functions behind it (Sh_UnderwaterOn .. Sh_LerpBatch, called per frame,
 * per water chain and per model) at shaders-menu's (fe1e0b8) addresses, and
 * so keeps the object exactly at fe1e0b8's size -- code and constants; data
 * and zeroed data are unchanged -- so that nothing linked behind it moves
 * (mathlib68k, the sound mixer, libnix: the 68060's cache sets). The sizes
 * per processor, measured against fe1e0b8's objects (m68k-amigaos-nm -n,
 * m68k-amigaos-size). */
#if defined(__mc68060__)
#define SH_PAD_TEXT	128
#elif defined(__mc68040__)
#define SH_PAD_TEXT	80
#else
#error "gl_shaders.c: no pad size for this processor -- measure it against fe1e0b8's gl_shaders.o"
#endif
const char	Sh_LayoutPad[SH_PAD_TEXT] = {1};

/* The frame's program for each effect, 0: the 68k draws it. Under gl_fog
 * the variant, missing variant = 0 (the fixed function fogs the 68k's). The
 * object is the flag the draw paths test (sh_underwater, sh_turb, sh_lerp),
 * so the On functions bind it as before and keep their shape. */
#define SH_PICK(plain, fog)	(gl_fog.value ? (fog) : (plain))

void Sh_BeginFrame (void)
{
	Sh_LerpBatch (0);	// never a program left on into a new frame
	sh_underwater = sh_uwarp && gl_shaders.value && gl_sh_underwater.value ? SH_PICK (sh_uwarp, sh_uwarpf) : 0;
	sh_turb = sh_turbp && gl_shaders.value && gl_sh_turb.value ? SH_PICK (sh_turbp, sh_turbpf) : 0;
	sh_lerp = sh_alerp && gl_shaders.value && gl_sh_lerp.value ? SH_PICK (sh_alerp, sh_alerpf) : 0;

	if (gl_fog.value)
		ShaderLate_FogParam ();	// the variants' program.env[0] (when one runs)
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

	r2sBindProgramARB (GL_VERTEX_PROGRAM_ARB, sh_underwater);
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

	r2sBindProgramARB (GL_VERTEX_PROGRAM_ARB, sh_turb);
	r2sProgramLocalParameter4fvARB (GL_VERTEX_PROGRAM_ARB, 0, k);
	r2sProgramLocalParameter4fvARB (GL_VERTEX_PROGRAM_ARB, 1, col);
	r2sEnable (GL_VERTEX_PROGRAM_ARB);
}

void Sh_TurbOff (void)
{
	r2sDisable (GL_VERTEX_PROGRAM_ARB);
}

/* Sh_TurbAtLoad's old place (64 bytes on both processors): the function
 * itself grew on the 68040 and moved in front of Sh_LayoutPad, so this
 * keeps Sh_TurbSubdivide .. Sh_LerpBatch at fe1e0b8's addresses */
const char	Sh_LayoutGap[64] = {1};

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

	if (sh_lerp_on)
	{
		// still on from the model before (Sh_LerpBatch): the parameters
		// only -- a bind, even of the same program, makes RadeonGL send
		// all of it again (VProg_Bind)
		r2sProgramLocalParameter4fvARB (GL_VERTEX_PROGRAM_ARB, 0, k);
		r2sProgramLocalParameter4fvARB (GL_VERTEX_PROGRAM_ARB, 1, l);
		return;
	}

	r2sBindProgramARB (GL_VERTEX_PROGRAM_ARB, sh_lerp);
	r2sProgramLocalParameter4fvARB (GL_VERTEX_PROGRAM_ARB, 0, k);
	r2sProgramLocalParameter4fvARB (GL_VERTEX_PROGRAM_ARB, 1, l);
	r2sEnable (GL_VERTEX_PROGRAM_ARB);
	sh_lerp_on = 1;
}

// after a model's chunks: off, unless a batch keeps it for the next model
void Sh_LerpOff (void)
{
	if (!sh_lerp_batch)
		Sh_LerpFlush ();
}

// before any fixed-function draw inside a batch, and at its end
void Sh_LerpFlush (void)
{
	if (sh_lerp_on)
	{
		r2sDisable (GL_VERTEX_PROGRAM_ARB);
		sh_lerp_on = 0;
	}
}

// around R_DrawEntitiesOnList's alias models and the view model: 1 keeps
// the program on from one interpolated model to the next (gl_sh_lerpbatch)
void Sh_LerpBatch (int on)
{
	sh_lerp_batch = on && gl_sh_lerpbatch.value;

	if (!sh_lerp_batch)
		Sh_LerpFlush ();
}
