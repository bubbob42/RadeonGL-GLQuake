/*
 * test_uwarp.c -- shaders/uwarp.vp (card effects step 1) against GLQuake's
 * own underwater warp, on the host: the compiled program (uwarp_rvp.h) runs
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
#include "../shaders/uwarp_rvp.h"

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
	const unsigned char	*b = UWARP_RVP;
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
		double	x, y, z, t, temp, wx, wy, d;
		double	turns;
		float	time;

		// a world vertex (Quake maps are +-4096) and a realtime of up to a day
		seed = seed * 1103515245u + 12345u;
		x = (double) ((int) ((seed >> 8) % 8192) - 4096) + ((seed & 255) / 256.0);
		seed = seed * 1103515245u + 12345u;
		y = (double) ((int) ((seed >> 8) % 8192) - 4096) + ((seed & 255) / 256.0);
		seed = seed * 1103515245u + 12345u;
		z = (double) ((int) ((seed >> 8) % 8192) - 4096) + ((seed & 255) / 256.0);
		seed = seed * 1103515245u + 12345u;
		t = (seed >> 8) % 86400 + ((seed & 255) / 256.0);

		// the parameter as Sh_UnderwaterOn sends it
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
			{
				for (c = 0; c < 4; c++)
					dst[c] = BlobFloat (b, at_const + 4 * a + c);
			}
			else if (kind == RVP_BIND_LOCAL && a == 0)
			{
				dst[0] = time;
			}
			else if (kind == RVP_BIND_MATRIX && a == RVP_MTX_MVP)
			{
				dst[row] = 1.0f;	// the identity
			}
		}

		memset (in, 0, sizeof(in));
		in[R2PVS_IN_POS * 4 + 0] = (float) x;
		in[R2PVS_IN_POS * 4 + 1] = (float) y;
		in[R2PVS_IN_POS * 4 + 2] = (float) z;
		in[R2PVS_IN_POS * 4 + 3] = 1.0f;
		in[R2PVS_IN_TEX0 * 4 + 0] = 0.25f;
		in[R2PVS_IN_TEX0 * 4 + 1] = -3.5f;
		in[(R2PVS_IN_TEX0 + 1) * 4 + 0] = 0.75f;
		in[(R2PVS_IN_TEX0 + 1) * 4 + 1] = 12.0f;

		faults += Sim_PvsRun (instr, ninstr, params, nparams, in, &res);

		if (res.errors && faults == (int) res.errors)
			printf ("  first fault: %s at instruction %lu\n", Sim_PvsFaultName (res.first),
				(unsigned long) res.first_at);

		// the 68k's warp (R_DrawUnderwaterQueued), in double
		temp = sin ((float) z * 0.05 + t);
		wx = (float) x + 8 * sin ((float) y * 0.05 + t) * temp;
		wy = (float) y + 8 * sin ((float) x * 0.05 + t) * temp;

		if (getenv ("UWARP_DEBUG") && v < 3)
			printf ("  v%d (%.2f %.2f %.2f) t %.2f: card (%.4f %.4f %.4f %.4f) 68k (%.4f %.4f %.4f); s (%.4f %.4f %.4f) sin (%.4f %.4f %.4f)\n",
				v, x, y, z, t, res.out[SIM_PVS_OUT_POS][0], res.out[SIM_PVS_OUT_POS][1],
				res.out[SIM_PVS_OUT_POS][2], res.out[SIM_PVS_OUT_POS][3], wx, wy, z,
				res.tmp[2][0], res.tmp[2][1], res.tmp[2][2],
				sin ((float) y * 0.05 + t), sin ((float) x * 0.05 + t), temp);

		d = fabs (res.out[SIM_PVS_OUT_POS][0] - wx);
		if (d > worst) worst = d;
		d = fabs (res.out[SIM_PVS_OUT_POS][1] - wy);
		if (d > worst) worst = d;
		d = fabs (res.out[SIM_PVS_OUT_POS][2] - (float) z);
		if (d > worst) worst = d;
		d = fabs (res.out[SIM_PVS_OUT_POS][3] - 1.0);
		if (d > worst) worst = d;

		d = fabs (res.out[SIM_PVS_OUT_TEX0][0] - 0.25) + fabs (res.out[SIM_PVS_OUT_TEX0][1] + 3.5)
		  + fabs (res.out[SIM_PVS_OUT_TEX0 + 1][0] - 0.75) + fabs (res.out[SIM_PVS_OUT_TEX0 + 1][1] - 12.0);
		if (d > worst_tc) worst_tc = d;
	}

	printf ("uwarp.vp: %lu instructions, %lu parameters; %d vertices\n", ninstr, nparams, N_VERTS);
	printf ("  faults %d, worst position difference %.4f world units, texture coordinates %.6f\n",
		faults, worst, worst_tc);

	// single-precision positions near 4096 carry about 0.0005 of rounding,
	// the polynomial sine at most 0.018 in the warp (shaders/uwarp.vp)
	if (faults || worst > 0.025 || worst_tc != 0.0)
	{
		printf ("FAIL\n");
		return 1;
	}

	printf ("PASS\n");
	return 0;
}
