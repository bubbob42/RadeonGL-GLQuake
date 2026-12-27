/* No r200shaders.library on AAR: every card effect stays on the CPU path. */
#include "quakedef.h"
#include "gl_shaders.h"
int sh_underwater, sh_turb, sh_lerp;
void Sh_RegisterCvars (void) {}
void Sh_Init (void) {}
void Sh_Shutdown (void) {}
void Sh_BeginFrame (void) {}
void Sh_UnderwaterOn (void) {}
void Sh_UnderwaterOff (void) {}
void Sh_TurbOn (float alpha) {}
void Sh_TurbOff (void) {}
void Sh_LerpOn (float blend, const float *light) {}
void Sh_LerpOff (void) {}
void Sh_LerpFlush (void) {}
void Sh_LerpBatch (int on) {}
int Sh_TurbAtLoad (void) { return 0; }
float Sh_TurbSubdivide (void) { return 64; }
