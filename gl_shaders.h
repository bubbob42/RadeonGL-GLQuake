/*
 * gl_shaders.h -- optional card effects through r200shaders.library
 * (RadeonGL 0.60 and later; docs/Concept-Shaders-2026-12.md).
 *
 * Without the library (any other minigl.library, an older RadeonGL,
 * -noshaders) every effect stays on its 68k path, as before.
 */

#ifndef GL_SHADERS_H
#define GL_SHADERS_H

void Sh_RegisterCvars (void);	// R_Init
void Sh_Init (void);		// after the context exists (VID_Init, after GL_Init)
void Sh_Shutdown (void);	// before the context goes (VID_Shutdown)
void Sh_BeginFrame (void);	// R_SetupFrame: the cvars, read once a frame

// step 1: the underwater warp (r_waterwarp) of the static chunks on the card
extern int	sh_underwater;	// this frame's program (uwarp.vp, under gl_fog uwarpf.vp), 0: the 68k
void Sh_UnderwaterOn (void);	// around the submerged chunks (R_FlushWorldBatches)
void Sh_UnderwaterOff (void);

// step 2: the warp of water, lava, slime and teleporters (EmitWaterPolys)
extern int	sh_turb;	// this frame's program (turb.vp / turbf.vp), 0: the 68k warps the turb chunks
void Sh_TurbOn (float alpha);	// around the turb chunks (R_DrawWaterSurfaces)
void Sh_TurbOff (void);
// step 4: model frame interpolation (r_interpolations 1)
extern int	sh_lerp;	// this frame's program (alerp.vp / alerpf.vp), 0: the 68k blends the poses
void Sh_LerpOn (float blend, const float *light);	// around a model's chunks (GL_DrawAliasBatch)
void Sh_LerpOff (void);
void Sh_LerpFlush (void);	// before a fixed-function draw while a batch runs
void Sh_LerpBatch (int on);	// around the alias models (R_DrawEntitiesOnList)

int Sh_TurbAtLoad (void);	// at map load: the card will warp the water
float Sh_TurbSubdivide (void);	// ... and subdivides it this finely (gl_sh_turbsize)

// shaderlate.c (2026-12-12): one program from a compiled blob (an RVP,
// RadeonGL tools/vpcompile.py), true when the library took it, else *prog
// is 0 and the console says why; and fog, the variants that write the fog
// factor
qboolean Sh_LoadProgram (ULONG *prog, const unsigned char *rvp, LONG len, const char *name);
void ShaderLate_Load (ULONG *uwarpf, ULONG *turbf, ULONG *alerpf);	// Sh_Init
void ShaderLate_FogParam (void);	// Sh_BeginFrame, gl_fog on: program.env[0]

#endif
