/*
 * test_turb.c -- shaders/turb.vp (card effects step 2) against GLQuake's
 * own water warp (EmitWaterPolys, its 256-step turbsin table), on the host: the compiled program (uwarp_rvp.h) runs
 * in RadeonGL's R200 simulator (test/host/r200sim.c, Sim_PvsRun) with the
 * MVP set to the identity, so its position is the warped vertex; the 68k
 * formula (R_DrawUnderwaterQueued) runs in double precision beside it.
 *
 * Build and run from a RadeonGL checkout (0.60 or later):
 *   cc -O2 -std=c99 -ffp-contract=off -Itest/host/shim -Isrc/r200 -Itest/host \
 *      ../RadeonGL-GLQuake-cfx/tools/test_uwarp.c test/host/r200sim.c \
 *      build/host/<R200 objects as test_pvs links> -lm -o /tmp/test_uwarp
 * (tools/test_uwarp.sh does that.)
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "r200sim.h"
#include "r2pvs.h"
#include "../shaders/turb_rvp.h"
#include <float.h>

static const float turbsin[] = {
#include "../gl_warp_sin.h"
};

#define N_VERTS 10000

#ifndef M_PI
#define M_PI 3.14159265358979323846	// strict C99 hosts (glibc) do not define it
#endif

static float BlobFloat (const unsigned char *b, unsigned long dw)
{
	unsigned long	u = RVP_GET32 (b, dw);
	float		f;

	memcpy (&f, &u, 4);
	return f;
}

int main (void)
{
	static ULONG	instr[128 * 4];
	static float	params[192 * 4];
	static float	in[16 * 4];
	struct SimPvsResult	res;
	const unsigned char	*b = TURB_RVP;
	unsigned long	ninstr, nparams, nbind, i, at_bind, at_const;
	double		worst = 0.0, worst_tc = 0.0, worst_tab = 0.0;
	int		faults = 0;
	unsigned	seed = 12345;
	int		v;

	if (RVP_GET32 (b, 0) != RVP_MAGIC)
	{
		printf ("not an RVP blob\n");
		return 2;
	}

	ninstr = RVP_HI (RVP_GET32 (b, 2));
	nparams = RVP_LO (RVP_GET32 (b, 2));
	nbind = RVP_LO (RVP_GET32 (b, 3));

	for (i = 0; i < ninstr * 4; i++)
		instr[i] = RVP_GET32 (b, RVP_HDR_SIZE / 4 + i);

	at_bind = RVP_HDR_SIZE / 4 + ninstr * 4;
	at_const = at_bind + nbind * 2;

	for (v = 0; v < N_VERTS; v++)
	{
		double	os, ot, t, d, es, et, ts, tt;
		double	turns;
		float	time;

		// texture coordinates in texels (a surface's s, t: +-4096 and more) and
		// a realtime of up to a day
		seed = seed * 1103515245u + 12345u;
		os = (double) ((int) ((seed >> 8) % 16384) - 8192) + ((seed & 255) / 256.0);
		seed = seed * 1103515245u + 12345u;
		ot = (double) ((int) ((seed >> 8) % 16384) - 8192) + ((seed & 255) / 256.0);
		seed = seed * 1103515245u + 12345u;
		t = (seed >> 8) % 86400 + ((seed & 255) / 256.0);

		turns = t * (1.0 / (2.0 * M_PI));
		time = (float) ((turns - (double) (long) turns) * (2.0 * M_PI));

		memset (params, 0, sizeof(params));

		for (i = 0; i < nbind; i++)
		{
			unsigned long	d0 = RVP_GET32 (b, at_bind + 2 * i);
			unsigned long	d1 = RVP_GET32 (b, at_bind + 2 * i + 1);
			unsigned long	p = RVP_HI (d0), kind = RVP_LO (d0), a = RVP_HI (d1), row = RVP_LO (d1) & 3;
			float		*dst = params + 4 * p;
			int		c;

			if (kind == RVP_BIND_CONST)
				for (c = 0; c < 4; c++)
					dst[c] = BlobFloat (b, at_const + 4 * a + c);
			else if (kind == RVP_BIND_LOCAL && a == 0)
				dst[0] = time;
			else if (kind == RVP_BIND_LOCAL && a == 1)
			{
				dst[0] = dst[1] = dst[2] = 1.0f;
				dst[3] = 0.5f;
			}
			else if (kind == RVP_BIND_MATRIX && a == RVP_MTX_MVP)
				dst[row] = 1.0f;
		}

		memset (in, 0, sizeof(in));
		in[R2PVS_IN_POS * 4 + 0] = 100.0f;
		in[R2PVS_IN_POS * 4 + 1] = -200.0f;
		in[R2PVS_IN_POS * 4 + 2] = 300.0f;
		in[R2PVS_IN_POS * 4 + 3] = 1.0f;
		in[R2PVS_IN_TEX0 * 4 + 0] = (float) os;
		in[R2PVS_IN_TEX0 * 4 + 1] = (float) ot;

		faults += Sim_PvsRun (instr, ninstr, params, nparams, in, &res);

		if (res.errors && faults == (int) res.errors)
			printf ("  first fault: %s at instruction %lu\n", Sim_PvsFaultName (res.first),
				(unsigned long) res.first_at);

		// the exact warp, in double
		es = ((float) os + 8 * sin ((float) ot * 0.125 + t)) / 64.0;
		et = ((float) ot + 8 * sin ((float) os * 0.125 + t)) / 64.0;
		// the 68k's table (EmitWaterPolys), for scale
		ts = ((float) os + turbsin[(int) (((float) ot * 0.125 + t) * (256.0 / (2 * M_PI))) & 255]) / 64.0;
		tt = ((float) ot + turbsin[(int) (((float) os * 0.125 + t) * (256.0 / (2 * M_PI))) & 255]) / 64.0;

		// in texels (x 64), as the warp moves the texture
		d = fabs (res.out[SIM_PVS_OUT_TEX0][0] - es) * 64;
		if (d > worst) worst = d;
		d = fabs (res.out[SIM_PVS_OUT_TEX0][1] - et) * 64;
		if (d > worst) worst = d;
		d = fabs (ts - es) * 64;
		if (d > worst_tab) worst_tab = d;
		d = fabs (tt - et) * 64;
		if (d > worst_tab) worst_tab = d;

		d = fabs (res.out[SIM_PVS_OUT_POS][0] - 100.0) + fabs (res.out[SIM_PVS_OUT_POS][1] + 200.0)
		  + fabs (res.out[SIM_PVS_OUT_POS][2] - 300.0) + fabs (res.out[SIM_PVS_OUT_POS][3] - 1.0)
		  + fabs (res.out[SIM_PVS_OUT_COLOR0][3] - 0.5) + fabs (res.out[SIM_PVS_OUT_COLOR0][0] - 1.0)
		  + fabs (res.out[SIM_PVS_OUT_TEX0][2]) + fabs (res.out[SIM_PVS_OUT_TEX0][3] - 1.0);
		if (d > worst_tc) worst_tc = d;
	}

	printf ("turb.vp: %lu instructions, %lu parameters; %d vertices\n", ninstr, nparams, N_VERTS);
	printf ("  faults %d, worst difference from the exact warp %.4f texels (the 68k's table: %.4f), position and colour %.6f\n",
		faults, worst, worst_tab, worst_tc);

	// the polynomial sine: 8 x 0.0011 texels; single-precision coordinates
	// near 8192 carry about 0.001 of rounding
	if (faults || worst > 0.015 || worst_tc > 1e-6)
	{
		printf ("FAIL\n");
		return 1;
	}

	printf ("PASS\n");
	return 0;
}
