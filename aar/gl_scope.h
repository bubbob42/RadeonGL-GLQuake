/*
 * Array scope and owed current texcoord for the AAR GL table.
 *
 * Quake's remaining immediate-mode primitives (2D quads, water polygons) cost
 * one table call per attribute and vertex. aar_draw_quad2d and aar_draw_poly_st
 * submit the same triangles with one glDrawArrays instead, then leave the
 * client-array state, the array pointers and the current texcoord exactly as
 * the app's own calls made them: the array enables and pointers the draw
 * changed are put back lazily, the texcoord an immediate block would have left
 * current is owed and paid before the next call that can read it. Every call
 * that reads the client arrays or the current texcoord goes through the hooks
 * below, which pay first.
 *
 * AAR_LAZY_ARRAYS=1 also holds the app's own client-array calls back until the
 * next call that reads them (a same-value enable/pointer call is never made;
 * an enable undone before any draw is never made).
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef AAR_GL_SCOPE_H
#define AAR_GL_SCOPE_H

#ifndef AAR_LAZY_ARRAYS
#define AAR_LAZY_ARRAYS 1
#endif

#include <stdint.h>

/* Non-zero while the module's client-array state differs from the app's view,
 * or the current texcoord or colour is owed. */
extern int aar_sc_pending;
extern int aar_sc_tc_owed;
extern int aar_sc_col_owed;

void aar_glBegin(uint32_t mode);
void aar_glDrawArrays(uint32_t mode, int32_t first, int32_t count);
void aar_glDrawElements(uint32_t mode, int32_t count, uint32_t type, const void *indices);
void aar_glLockArrays(uint32_t first, int32_t count);
void aar_glEnableClientState(uint32_t cap);
void aar_glDisableClientState(uint32_t cap);
void aar_glVertexPointer(int32_t size, uint32_t type, int32_t stride, const void *pointer);
void aar_glTexCoordPointer(int32_t size, uint32_t type, int32_t stride, const void *pointer);
void aar_glColorPointer(int32_t size, uint32_t type, int32_t stride, const void *pointer);

/* x0,y0 .. x1,y1 with texcoords s0,t0 .. s1,t1: the triangles of
 * glBegin(GL_QUADS) (x0,y0,s0,t0) (x1,y0,s1,t0) (x1,y1,s1,t1) (x0,y1,s0,t1). */
void aar_draw_quad2d(float x0, float y0, float x1, float y1,
                     float s0, float t0, float s1, float t1);
/* glBegin(GL_POLYGON) of n >= 3 vertices of stride floats: positions at v[0..2],
 * texcoord at v[tex], v[tex+1]. */
void aar_draw_poly_st(const float *v, int stride, int tex, int n);
/* glBegin(GL_TRIANGLE_FAN) of n >= 3 untextured vertices of 7 floats x y z r g b a,
 * each with its own colour; leaves the last vertex's colour current. */
void aar_draw_fan_xyzrgba(const float *v, int n);

#ifndef AAR_GL_SCOPE_IMPL
/* current texcoord: an app call replaces whatever is owed */
static inline void aar_glTexCoord2f(float s, float t)
{
	aar_sc_tc_owed = 0;
	glTexCoord2f(s, t);
}
#define glTexCoord2f aar_glTexCoord2f
/* current colour: an app call replaces whatever is owed */
static inline void aar_glColor3f(float r, float g, float b) { aar_sc_col_owed = 0; glColor3f(r, g, b); }
static inline void aar_glColor3fv(const float *v) { aar_sc_col_owed = 0; glColor3fv(v); }
static inline void aar_glColor3ubv(const uint8_t *v) { aar_sc_col_owed = 0; glColor3ubv(v); }
static inline void aar_glColor3ub(uint8_t r, uint8_t g, uint8_t b) { aar_sc_col_owed = 0; glColor3ub(r, g, b); }
static inline void aar_glColor4f(float r, float g, float b, float a) { aar_sc_col_owed = 0; glColor4f(r, g, b, a); }
static inline void aar_glColor4fv(const float *v) { aar_sc_col_owed = 0; glColor4fv(v); }
static inline void aar_glColor4ub(uint8_t r, uint8_t g, uint8_t b, uint8_t a) { aar_sc_col_owed = 0; glColor4ub(r, g, b, a); }
static inline void aar_glColor4ubv(const uint8_t *v) { aar_sc_col_owed = 0; glColor4ubv(v); }
#define glColor3f aar_glColor3f
#define glColor3fv aar_glColor3fv
#define glColor3ubv aar_glColor3ubv
#define glColor3ub aar_glColor3ub
#define glColor4f aar_glColor4f
#define glColor4fv aar_glColor4fv
#define glColor4ub aar_glColor4ub
#define glColor4ubv aar_glColor4ubv
#define glBegin aar_glBegin
#define glDrawArrays aar_glDrawArrays
#define glDrawElements aar_glDrawElements
#define glLockArrays aar_glLockArrays
#define glEnableClientState aar_glEnableClientState
#define glDisableClientState aar_glDisableClientState
#define glVertexPointer aar_glVertexPointer
#define glTexCoordPointer aar_glTexCoordPointer
#define glColorPointer aar_glColorPointer
/* The scope assumes texture unit 0 throughout; the AAR path never selects another. */
#define glClientActiveTextureARB aar_glClientActiveTextureARB_not_supported
#define glRectf aar_glRectf_not_supported
#define glCallList aar_glCallList_not_supported
#define glArrayElement aar_glArrayElement_not_supported
#define AAR_GL_SCOPE 1
#endif

#endif
