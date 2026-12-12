/*
 * test_alerp.c -- shaders/alerp.vp (card effects step 4) against GLQuake's
 * own model interpolation (gl_aliasfill.h, lerp), on the host: the compiled program (uwarp_rvp.h) runs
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
#include "../shaders/alerp_rvp.h"

#define N_VERTS 10000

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
	const unsigned char	*b = ALERP_RVP;
	unsigned long	ninstr, nparams, nbind, i, at_bind, at_const;
	double		worst = 0.0, worst_tc = 0.0;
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
		double	d, blend, sh, lr, lg, lb, al;
		double	pa[3], pb[3];
		int	j;
		unsigned	shb;

		// two poses (trivertx bytes 0..255), a blend, pose 1's shade byte
		// (shadedots / 2 as GLQuake's fill will store it), a light and alpha
		for (j = 0; j < 3; j++)
		{
			seed = seed * 1103515245u + 12345u;
			pa[j] = (seed >> 8) & 255;
			seed = seed * 1103515245u + 12345u;
			pb[j] = (seed >> 8) & 255;
		}
		seed = seed * 1103515245u + 12345u;
		blend = ((seed >> 8) & 1023) / 1023.0;
		seed = seed * 1103515245u + 12345u;
		shb = (seed >> 8) & 255;
		sh = shb / 255.0;
		seed = seed * 1103515245u + 12345u;
		lr = 2.0 * ((seed >> 8) & 255) / 255.0;
		lg = 2.0 * ((seed >> 16) & 255) / 255.0;
		lb = 2.0 * ((seed >> 4) & 255) / 255.0;
		al = ((seed >> 12) & 255) / 255.0;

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
				dst[0] = (float) blend;
			else if (kind == RVP_BIND_LOCAL && a == 1)
			{
				dst[0] = (float) lr;
				dst[1] = (float) lg;
				dst[2] = (float) lb;
				dst[3] = (float) al;
			}
			else if (kind == RVP_BIND_MATRIX && a == RVP_MTX_MVP)
				dst[row] = 1.0f;
		}

		memset (in, 0, sizeof(in));
		for (j = 0; j < 3; j++)
		{
			in[R2PVS_IN_POS * 4 + j] = (float) pa[j];
			in[R2PVS_IN_NORMAL * 4 + j] = (float) pb[j];
		}
		in[R2PVS_IN_POS * 4 + 3] = 1.0f;
		in[R2PVS_IN_NORMAL * 4 + 3] = 1.0f;
		in[R2PVS_IN_COLOR0 * 4 + 0] = (float) sh;
		in[R2PVS_IN_COLOR0 * 4 + 1] = (float) sh;
		in[R2PVS_IN_COLOR0 * 4 + 2] = (float) sh;
		in[R2PVS_IN_COLOR0 * 4 + 3] = 1.0f;
		in[R2PVS_IN_TEX0 * 4 + 0] = 0.25f;
		in[R2PVS_IN_TEX0 * 4 + 1] = -3.5f;

		faults += Sim_PvsRun (instr, ninstr, params, nparams, in, &res);

		if (res.errors && faults == (int) res.errors)
			printf ("  first fault: %s at instruction %lu\n", Sim_PvsFaultName (res.first),
				(unsigned long) res.first_at);

		// the 68k's lerp and its colour, in double
		for (j = 0; j < 3; j++)
		{
			d = fabs (res.out[SIM_PVS_OUT_POS][j] - (pa[j] + blend * (pb[j] - pa[j])));
			if (d > worst) worst = d;
		}
		d = fabs (res.out[SIM_PVS_OUT_POS][3] - 1.0);
		if (d > worst) worst = d;
		{
			double	er = sh * lr > 1 ? 1 : sh * lr;
			double	eg = sh * lg > 1 ? 1 : sh * lg;
			double	eb = sh * lb > 1 ? 1 : sh * lb;

			d = fabs (res.out[SIM_PVS_OUT_COLOR0][0] - er) + fabs (res.out[SIM_PVS_OUT_COLOR0][1] - eg)
			  + fabs (res.out[SIM_PVS_OUT_COLOR0][2] - eb) + fabs (res.out[SIM_PVS_OUT_COLOR0][3] - al)
			  + fabs (res.out[SIM_PVS_OUT_TEX0][0] - 0.25) + fabs (res.out[SIM_PVS_OUT_TEX0][1] + 3.5);
			if (d > worst_tc) worst_tc = d;
		}
	}

	printf ("alerp.vp: %lu instructions, %lu parameters; %d vertices\n", ninstr, nparams, N_VERTS);
	printf ("  faults %d, worst position difference %.5f, colour and texture coordinates %.6f\n",
		faults, worst, worst_tc);

	// positions 0..255 in single precision; colours a float's rounding
	if (faults || worst > 0.0005 || worst_tc > 0.0001)
	{
		printf ("FAIL\n");
		return 1;
	}

	printf ("PASS\n");
	return 0;
}
