/*
 * test_fogvp.c -- the card effects' fog variants (2026-12-12: alerpf.vp,
 * uwarpf.vp, turbf.vp) against their plain programs, on the host: each pair
 * of compiled programs runs in RadeonGL's R200 simulator (test/host/r200sim.c,
 * Sim_PvsRun) on the same vertices, with a real glFrustum MVP (GLQuake's
 * MYgluPerspective) behind a random modelview.
 *
 * Checked for every vertex:
 *   - every output but the secondary colour bit-identical to the plain
 *     program's, and written in the same components (a variant changes
 *     nothing else: fog off binds the plain program, so test_alerp,
 *     test_uwarp and test_turb cover the rest);
 *   - the secondary colour written in all four components, each the fog
 *     factor clamp((end - w) / (end - start), 0, 1) from the program's own
 *     clip w (1 when end = start), worked out in double;
 *   - no simulator fault in either program.
 * The fog settings rotate through GLQuake's default (256, 2048), random
 * ranges, end = start and end < start; the vertices fall before the start,
 * inside the range, beyond the end and behind the eye (counted, so the
 * test can be seen to reach each case). The control: the plain program
 * leaves the secondary colour unwritten (on the card it then reads 0: the
 * solid fog colour, GLBench shader.vp.fog's control).
 *
 * Build and run from a RadeonGL checkout (0.60 or later):
 *   tools/test_fogvp.sh <RadeonGL checkout>
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "r200sim.h"
#include "r2pvs.h"
#include "../shaders/alerp_rvp.h"
#include "../shaders/alerpf_rvp.h"
#include "../shaders/uwarp_rvp.h"
#include "../shaders/uwarpf_rvp.h"
#include "../shaders/turb_rvp.h"
#include "../shaders/turbf_rvp.h"

#define N_VERTS 10000

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

struct Prog
{
	const unsigned char	*b;
	ULONG		instr[128 * 4];
	unsigned long	ninstr, nparams, nbind, at_bind, at_const;
};

static unsigned	seed = 20261212;

static double Rand01 (void)
{
	seed = seed * 1103515245u + 12345u;
	return ((seed >> 8) & 0xffffff) / 16777216.0;
}

static double RandRange (double lo, double hi)
{
	return lo + (hi - lo) * Rand01 ();
}

static float BlobFloat (const unsigned char *b, unsigned long dw)
{
	unsigned long	u = RVP_GET32 (b, dw);
	float		f;

	memcpy (&f, &u, 4);
	return f;
}

static int ProgLoad (struct Prog *p, const unsigned char *b)
{
	unsigned long	i;

	if (RVP_GET32 (b, 0) != RVP_MAGIC)
		return 0;

	p->b = b;
	p->ninstr = RVP_HI (RVP_GET32 (b, 2));
	p->nparams = RVP_LO (RVP_GET32 (b, 2));
	p->nbind = RVP_LO (RVP_GET32 (b, 3));

	for (i = 0; i < p->ninstr * 4; i++)
		p->instr[i] = RVP_GET32 (b, RVP_HDR_SIZE / 4 + i);

	p->at_bind = RVP_HDR_SIZE / 4 + p->ninstr * 4;
	p->at_const = p->at_bind + p->nbind * 2;
	return 1;
}

/* the parameter vectors as RadeonGL fills them from the bindings: local[0]
 * and local[1], env[0], the MVP's rows (mvp: row-major) */
static void ProgParams (const struct Prog *p, float *params, const float *local0,
			const float *local1, const float *env0, const double *mvp)
{
	unsigned long	i;
	int		c;

	memset (params, 0, 192 * 4 * sizeof(float));

	for (i = 0; i < p->nbind; i++)
	{
		unsigned long	d0 = RVP_GET32 (p->b, p->at_bind + 2 * i);
		unsigned long	d1 = RVP_GET32 (p->b, p->at_bind + 2 * i + 1);
		unsigned long	n = RVP_HI (d0), kind = RVP_LO (d0), a = RVP_HI (d1), row = RVP_LO (d1);
		float		*dst = params + 4 * n;

		if (kind == RVP_BIND_CONST)
			for (c = 0; c < 4; c++)
				dst[c] = BlobFloat (p->b, p->at_const + 4 * a + c);
		else if (kind == RVP_BIND_LOCAL && a == 0)
			memcpy (dst, local0, 4 * sizeof(float));
		else if (kind == RVP_BIND_LOCAL && a == 1)
			memcpy (dst, local1, 4 * sizeof(float));
		else if (kind == RVP_BIND_ENV && a == 0)
			memcpy (dst, env0, 4 * sizeof(float));
		else if (kind == RVP_BIND_MATRIX && a == RVP_MTX_MVP && row < 4)
			for (c = 0; c < 4; c++)
				dst[c] = (float) mvp[4 * row + c];
		else
		{
			printf ("  binding %lu: kind %lu a %lu b %lu not filled by this test\n", i, kind, a, row);
			exit (2);
		}
	}
}

/* out = a x b, 4 x 4 row-major */
static void MatMul (double *out, const double *a, const double *b)
{
	int	r, c, k;

	for (r = 0; r < 4; r++)
		for (c = 0; c < 4; c++)
		{
			out[4 * r + c] = 0.0;
			for (k = 0; k < 4; k++)
				out[4 * r + c] += a[4 * r + k] * b[4 * k + c];
		}
}

/* glFrustum as MYgluPerspective sets it (gl_rmain.c): fovy, aspect, near 4,
 * gl_farclip's default 4096 -- w = -z_eye */
static void Frustum (double *m, double fovy, double aspect)
{
	double	n = 4.0, f = 4096.0;
	double	ymax = n * tan (fovy * M_PI / 360.0), xmax = ymax * aspect;
	double	l = -xmax, r = xmax, b = -ymax, t = ymax;

	memset (m, 0, 16 * sizeof(double));
	m[0] = 2 * n / (r - l);
	m[2] = (r + l) / (r - l);
	m[5] = 2 * n / (t - b);
	m[6] = (t + b) / (t - b);
	m[10] = -(f + n) / (f - n);
	m[11] = -2 * f * n / (f - n);
	m[14] = -1.0;
}

/* a modelview: three rotations and a translation, so that the vertices
 * land anywhere from behind the eye to beyond any fog end */
static void ModelView (double *m)
{
	double	a = RandRange (0, 2 * M_PI), b = RandRange (0, 2 * M_PI), c = RandRange (0, 2 * M_PI);
	double	rz[16] = {cos (a), -sin (a), 0, 0,  sin (a), cos (a), 0, 0,  0, 0, 1, 0,  0, 0, 0, 1};
	double	ry[16] = {cos (b), 0, sin (b), 0,  0, 1, 0, 0,  -sin (b), 0, cos (b), 0,  0, 0, 0, 1};
	double	rx[16] = {1, 0, 0, 0,  0, cos (c), -sin (c), 0,  0, sin (c), cos (c), 0,  0, 0, 0, 1};
	double	t[16];

	MatMul (t, ry, rz);
	MatMul (m, rx, t);
	m[3] = RandRange (-1500, 1500);
	m[7] = RandRange (-1500, 1500);
	m[11] = RandRange (-4500, 200);
}

static int same (float a, float b)
{
	return !memcmp (&a, &b, sizeof(float));
}

/* one plain program and its fog variant over N_VERTS vertices; 0: PASS */
static int TestPair (const char *name, const unsigned char *plain_b, const unsigned char *fog_b)
{
	static struct Prog	plain, fog;
	static float		params[192 * 4];
	static float		in[16 * 4];
	struct SimPvsResult	rp, rf;
	double			worst = 0.0;
	unsigned long		faults = 0, diffs = 0, unwritten = 0, plain_writes = 0;
	unsigned long		n_far = 0, n_mid = 0, n_near = 0, n_behind = 0, n_flat = 0;
	int			v, o, c;

	if (!ProgLoad (&plain, plain_b) || !ProgLoad (&fog, fog_b))
	{
		printf ("%s: not an RVP blob\n", name);
		return 1;
	}

	for (v = 0; v < N_VERTS; v++)
	{
		double	proj[16], mv[16], mvp[16];
		double	start, end, w, ref, d;
		float	local0[4], local1[4], env0[4];
		int	r;

		// the fog: GLQuake's default, a random range, end = start, end < start
		switch (v % 4)
		{
			case 0:
				start = 256.0;
				end = 2048.0;
				break;
			case 1:
				start = RandRange (0, 1500);
				end = start + RandRange (1, 3000);
				break;
			case 2:
				start = end = RandRange (0, 3000);
				break;
			default:
				end = RandRange (0, 1500);
				start = end + RandRange (1, 3000);
				break;
		}

		// program.env[0] as shaderlate.c sends it
		env0[0] = 0.0f;
		env0[1] = 1.0f;
		if (end != start)
		{
			env0[0] = (float) (-1.0 / (end - start));
			env0[1] = (float) (end / (end - start));
		}
		env0[2] = 0.0f;
		env0[3] = 1.0f;

		Frustum (proj, RandRange (60, 110), RandRange (1.0, 1.8));
		ModelView (mv);
		MatMul (mvp, proj, mv);

		for (c = 0; c < 4; c++)
		{
			local0[c] = (float) Rand01 ();
			local1[c] = (float) RandRange (0, 2);
		}
		local1[3] = (float) Rand01 ();

		for (r = 0; r < 16; r++)
			for (c = 0; c < 4; c++)
				in[4 * r + c] = (float) RandRange (-4096, 4096);
		for (c = 0; c < 4; c++)
			in[R2PVS_IN_COLOR0 * 4 + c] = (float) Rand01 ();
		in[R2PVS_IN_POS * 4 + 3] = 1.0f;
		in[R2PVS_IN_NORMAL * 4 + 3] = 1.0f;

		ProgParams (&plain, params, local0, local1, env0, mvp);
		faults += Sim_PvsRun (plain.instr, plain.ninstr, params, plain.nparams, in, &rp);
		ProgParams (&fog, params, local0, local1, env0, mvp);
		faults += Sim_PvsRun (fog.instr, fog.ninstr, params, fog.nparams, in, &rf);

		// everything but the secondary colour as the plain program's
		for (o = 0; o < SIM_PVS_NOUT; o++)
		{
			if (o == SIM_PVS_OUT_COLOR0 + 1)
				continue;

			if (rp.written[o] != rf.written[o])
				diffs++;
			else
				for (c = 0; c < 4; c++)
					if ((rp.written[o] & (1u << c)) && !same (rp.out[o][c], rf.out[o][c]))
						diffs++;
		}

		if (rp.written[SIM_PVS_OUT_COLOR0 + 1])
			plain_writes++;

		if (rf.written[SIM_PVS_OUT_COLOR0 + 1] != 15)
		{
			unwritten++;
			continue;
		}

		// the factor from the program's own clip w, in double
		w = rf.out[SIM_PVS_OUT_POS][3];
		ref = (end == start) ? 1.0 : (end - w) / (end - start);
		if (ref < 0.0) ref = 0.0;
		if (ref > 1.0) ref = 1.0;

		if (end == start)
			n_flat++;
		else if (w < 0.0)
			n_behind++;
		else if (ref <= 0.0)
			n_far++;
		else if (ref >= 1.0)
			n_near++;
		else
			n_mid++;

		for (c = 0; c < 4; c++)
		{
			d = fabs (rf.out[SIM_PVS_OUT_COLOR0 + 1][c] - ref);
			if (d > worst) worst = d;
		}
	}

	printf ("%s: %lu instructions, %lu parameters (plain %lu, %lu); %d vertices\n", name,
		fog.ninstr, fog.nparams, plain.ninstr, plain.nparams, N_VERTS);
	printf ("  faults %lu, outputs differing from the plain program %lu, factor unwritten %lu\n",
		faults, diffs, unwritten);
	printf ("  fog factor: worst difference %.2e; cases: in range %lu, nearer than start %lu,\n"
		"  beyond end %lu, behind the eye %lu, end = start %lu\n",
		worst, n_mid, n_near, n_far, n_behind, n_flat);
	printf ("  control: the plain program wrote the secondary colour %lu times (expected 0)\n", plain_writes);

	// the factor: two single-precision operations on a w up to ~6000
	if (faults || diffs || unwritten || plain_writes || worst > 1e-5
	    || !n_mid || !n_near || !n_far || !n_behind || !n_flat)
	{
		printf ("  FAIL\n");
		return 1;
	}

	printf ("  PASS\n");
	return 0;
}

int main (void)
{
	int	fails = 0;

	fails += TestPair ("alerpf.vp", ALERP_RVP, ALERPF_RVP);
	fails += TestPair ("uwarpf.vp", UWARP_RVP, UWARPF_RVP);
	fails += TestPair ("turbf.vp", TURB_RVP, TURBF_RVP);

	printf (fails ? "FAIL\n" : "PASS\n");
	return fails ? 1 : 0;
}
