/* SPDX-License-Identifier: GPL-2.0-or-later */
#define AAR_GL_SCOPE_IMPL
#include <aar/gl.h>
#include "gl_scope.h"

#define GL_FLOAT_T     0x1406u
#define GL_TRIANGLES_M 0x0004u
#define GL_FAN_M       0x0006u

enum { A_V, A_T, A_C };
static const uint32_t arr_cap[3] = { 0x8074u, 0x8078u, 0x8076u };

typedef struct {
	int32_t	size;
	uint32_t	type;
	int32_t	stride;
	const void	*ptr;
} arr_ptr;

typedef struct {
	int	en;
	arr_ptr	p;
} arr_state;

static arr_state app[3];	// what the app's calls say
static arr_state act[3];	// what the module has been told

int aar_sc_pending;
int aar_sc_tc_owed;
int aar_sc_col_owed;
static float owed_s, owed_t;
static float owed_col[4];

static int same_ptr (const arr_ptr *a, const arr_ptr *b)
{
	return a->size == b->size && a->type == b->type && a->stride == b->stride && a->ptr == b->ptr;
}

static void raw_pointer (int i, const arr_ptr *p)
{
	switch (i)
	{
	case A_V: glVertexPointer (p->size, p->type, p->stride, p->ptr); break;
	case A_T: glTexCoordPointer (p->size, p->type, p->stride, p->ptr); break;
	default: glColorPointer (p->size, p->type, p->stride, p->ptr); break;
	}
	act[i].p = *p;
}

static void raw_enable (int i, int on)
{
	if (on)
		glEnableClientState (arr_cap[i]);
	else
		glDisableClientState (arr_cap[i]);
	act[i].en = on;
}

/* Bring the module's array state to the app's view. */
static void sync_arrays (void)
{
	int	i;

	for (i=0 ; i<3 ; i++)
	{
		if (app[i].en && app[i].p.ptr && !same_ptr (&act[i].p, &app[i].p))
			raw_pointer (i, &app[i].p);

		if (act[i].en != app[i].en)
			raw_enable (i, app[i].en);
	}
}

static void pay_tc (void)
{
	if (aar_sc_tc_owed)
	{
		glTexCoord2f (owed_s, owed_t);
		aar_sc_tc_owed = 0;
	}
}

static void pay_col (void)
{
	if (aar_sc_col_owed)
	{
		glColor4f (owed_col[0], owed_col[1], owed_col[2], owed_col[3]);
		aar_sc_col_owed = 0;
	}
}

static void flush (int need_tc, int need_col)
{
	sync_arrays ();

	if (need_tc)
		pay_tc ();

	if (need_col)
		pay_col ();

	aar_sc_pending = aar_sc_tc_owed | aar_sc_col_owed;
}

void aar_glBegin (uint32_t mode)
{
	if (aar_sc_pending)
		flush (1, 1);

	glBegin (mode);
}

void aar_glDrawArrays (uint32_t mode, int32_t first, int32_t count)
{
	if (aar_sc_pending)
		flush (!app[A_T].en, !app[A_C].en);

	glDrawArrays (mode, first, count);
}

void aar_glDrawElements (uint32_t mode, int32_t count, uint32_t type, const void *indices)
{
	if (aar_sc_pending)
		flush (!app[A_T].en, !app[A_C].en);

	glDrawElements (mode, count, type, indices);
}

void aar_glLockArrays (uint32_t first, int32_t count)
{
	if (aar_sc_pending)
		flush (0, 0);

	glLockArrays (first, count);
}

static int arr_index (uint32_t cap)
{
	int	i;

	for (i=0 ; i<3 ; i++)
		if (arr_cap[i] == cap)
			return i;

	return -1;
}

static void app_enable (uint32_t cap, int on)
{
	int	i = arr_index (cap);

	if (i < 0)
	{
		// no other array is used: nothing to track, but the module sees it as the app sent it
		if (aar_sc_pending)
			flush (0, 0);

		if (on)
			glEnableClientState (cap);
		else
			glDisableClientState (cap);

		return;
	}

	app[i].en = on;

#if AAR_LAZY_ARRAYS
	aar_sc_pending = 1;
#else
	if (on)
		glEnableClientState (cap);
	else
		glDisableClientState (cap);

	act[i].en = on;
#endif
}

void aar_glEnableClientState (uint32_t cap)
{
	app_enable (cap, 1);
}

void aar_glDisableClientState (uint32_t cap)
{
	app_enable (cap, 0);
}

static void app_pointer (int i, int32_t size, uint32_t type, int32_t stride, const void *ptr)
{
	app[i].p.size = size;
	app[i].p.type = type;
	app[i].p.stride = stride;
	app[i].p.ptr = ptr;

#if AAR_LAZY_ARRAYS
	aar_sc_pending = 1;
#else
	raw_pointer (i, &app[i].p);
#endif
}

void aar_glVertexPointer (int32_t size, uint32_t type, int32_t stride, const void *ptr)
{
	app_pointer (A_V, size, type, stride, ptr);
}

void aar_glTexCoordPointer (int32_t size, uint32_t type, int32_t stride, const void *ptr)
{
	app_pointer (A_T, size, type, stride, ptr);
}

void aar_glColorPointer (int32_t size, uint32_t type, int32_t stride, const void *ptr)
{
	app_pointer (A_C, size, type, stride, ptr);
}

/* Position array on, texcoord and colour arrays as given (NULL: off), pointers as given. */
static void scope_arrays (const arr_ptr *v, const arr_ptr *t, const arr_ptr *c)
{
	const arr_ptr	*want[3] = { v, t, c };
	int		i;

	for (i=0 ; i<3 ; i++)
	{
		if (want[i] && !act[i].en)
			raw_enable (i, 1);
		else if (!want[i] && act[i].en)
			raw_enable (i, 0);

		if (want[i] && !same_ptr (&act[i].p, want[i]))
			raw_pointer (i, want[i]);
	}

	aar_sc_pending = 1;
}

void aar_draw_quad2d (float x0, float y0, float x1, float y1, float s0, float t0, float s1, float t1)
{
	static float	q[6 * 5];	// x y z s t, triangles (0 1 2) (0 2 3)
	static const arr_ptr	vp = { 3, GL_FLOAT_T, 5 * sizeof(float), q };
	static const arr_ptr	tp = { 2, GL_FLOAT_T, 5 * sizeof(float), q + 3 };
	float	*v = q;

	v[0] = x0;	v[1] = y0;	v[2] = 0;	v[3] = s0;	v[4] = t0;
	v[5] = x1;	v[6] = y0;	v[7] = 0;	v[8] = s1;	v[9] = t0;
	v[10] = x1;	v[11] = y1;	v[12] = 0;	v[13] = s1;	v[14] = t1;
	v[15] = x0;	v[16] = y0;	v[17] = 0;	v[18] = s0;	v[19] = t0;
	v[20] = x1;	v[21] = y1;	v[22] = 0;	v[23] = s1;	v[24] = t1;
	v[25] = x0;	v[26] = y1;	v[27] = 0;	v[28] = s0;	v[29] = t1;

	pay_col ();	// no colour array: the vertices carry the current colour
	scope_arrays (&vp, &tp, NULL);
	glDrawArrays (GL_TRIANGLES_M, 0, 6);

	owed_s = s0;		// the fourth vertex's texcoord, as the block leaves it
	owed_t = t1;
	aar_sc_tc_owed = 1;
	aar_sc_pending = 1;
}

void aar_draw_poly_st (const float *v, int stride, int tex, int n)
{
	// the polygon's own array when it is large, else a copy in the quad scratch layout so the
	// pointers stay as the 2D quads set them
	enum { SCRATCH_VERTS = 64 };
	static float	w[SCRATCH_VERTS * 5];
	static const arr_ptr	wv = { 3, GL_FLOAT_T, 5 * sizeof(float), w };
	static const arr_ptr	wt = { 2, GL_FLOAT_T, 5 * sizeof(float), w + 3 };
	const float	*last = v + (n - 1) * stride + tex;
	int		i;

	if (n <= SCRATCH_VERTS)
	{
		for (i=0 ; i<n ; i++, v += stride)
		{
			float	*d = w + i * 5;

			d[0] = v[0];	d[1] = v[1];	d[2] = v[2];
			d[3] = v[tex];	d[4] = v[tex + 1];
		}

		scope_arrays (&wv, &wt, NULL);
	}
	else
	{
		arr_ptr	vp, tp;

		vp.size = 3;	vp.type = GL_FLOAT_T;	vp.stride = stride * (int)sizeof(float);	vp.ptr = v;
		tp.size = 2;	tp.type = GL_FLOAT_T;	tp.stride = vp.stride;			tp.ptr = v + tex;
		scope_arrays (&vp, &tp, NULL);
	}

	pay_col ();
	glDrawArrays (GL_FAN_M, 0, n);

	owed_s = last[0];
	owed_t = last[1];
	aar_sc_tc_owed = 1;
	aar_sc_pending = 1;
}

void aar_draw_fan_xyzrgba (const float *v, int n)
{
	arr_ptr	vp, cp;
	const float	*last = v + (n - 1) * 7;

	vp.size = 3;	vp.type = GL_FLOAT_T;	vp.stride = 7 * (int)sizeof(float);	vp.ptr = v;
	cp.size = 4;	cp.type = GL_FLOAT_T;	cp.stride = vp.stride;			cp.ptr = v + 3;

	// no texcoord array: the vertices carry the current texcoord, so it is paid first
	pay_tc ();
	scope_arrays (&vp, NULL, &cp);
	glDrawArrays (GL_FAN_M, 0, n);

	owed_col[0] = last[3];	owed_col[1] = last[4];	owed_col[2] = last[5];	owed_col[3] = last[6];
	aar_sc_col_owed = 1;
	aar_sc_pending = 1;
}
