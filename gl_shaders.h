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
extern int	sh_underwater;	// this frame: the card warps submerged chunks
void Sh_UnderwaterOn (void);	// around the submerged chunks (R_FlushWorldBatches)
void Sh_UnderwaterOff (void);

// step 2: the warp of water, lava, slime and teleporters (EmitWaterPolys)
extern int	sh_turb;	// this frame: the card warps the world's turb chunks
void Sh_TurbOn (float alpha);	// around the turb chunks (R_DrawWaterSurfaces)
void Sh_TurbOff (void);
// step 4: model frame interpolation (r_interpolations 1)
extern int	sh_lerp;	// this frame: the card blends the model poses
void Sh_LerpOn (float blend, const float *light);	// around a model's chunks (GL_DrawAliasBatch)
void Sh_LerpOff (void);
void Sh_LerpFlush (void);	// before a fixed-function draw while a batch runs
void Sh_LerpBatch (int on);	// around the alias models (R_DrawEntitiesOnList)

int Sh_TurbAtLoad (void);	// at map load: the card will warp the water
float Sh_TurbSubdivide (void);	// ... and subdivides it this finely (gl_sh_turbsize)

#endif
