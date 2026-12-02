/*
 * r_facecull.h -- exact side-plane rejection of opaque world faces and water
 * fragments (2026-12-01).
 *
 * A world polygon whose every vertex lies behind one side plane of the view
 * pyramid draws no pixel: the clipper discards it whole. R_RecursiveWorldNode /
 * R_WalkWorld only test BSP node and leaf boxes, so a face that a visible leaf
 * marks (a floor or a wall spanning many leaves) is queued, drawn in both the
 * texture and the lightmap pass and has its dynamic lightmap checked even when
 * it lies wholly off screen to one side. This tests the face's own bounds
 * (made once at level load) or, for water fragments, the vertices.
 *
 * The test uses the frustum planes of R_SetFrustum, tilted outward by
 * R_FACECULL_MARGIN_PX pixels at the viewport edge (guard against rounding
 * in the rasteriser and in the plane set; the node walk itself uses none). A
 * face is rejected only when it is strictly behind a widened plane, so
 * everything the viewport can show is kept.
 *
 * Only for faces whose vertices the renderer draws unmoved: not sky, not the
 * underwater warp (SURF_UNDERWATER while r_waterwarp), not a mirror pass.
 *
 * Pure float code with no engine dependencies: tests/facecull_test.c includes
 * it as it is.
 */
#ifndef R_FACECULL_H
#define R_FACECULL_H

#define R_FACECULL_MARGIN_PX	4.0f

typedef struct
{
	int	active;		/* 0: reject nothing (mirror, stereo, wire modes, -nofacecull) */
	float	n[4][3];	/* widened inward normals, frustum[i] order (not unit length) */
	float	dist[4];
	int	corner[4][3];	/* index into a face box float[6] (mins[3] maxs[3]): the corner farthest along n */
} facecull_t;

/*
 * normals: R_SetFrustum's four inward unit normals (0,1: left/right, 2,3: top/bottom).
 * vpn: the view forward vector, origin: r_origin.
 * halfw, halfh: half the viewport's size in pixels.
 * Tilting n by k*(n.vpn)*vpn scales tan(half angle) by (1+k) for planes through the eye,
 * k = margin / half-size, i.e. the plane moves out by margin pixels at the viewport edge.
 */
static inline void R_FaceCullSetup (facecull_t *fc, const float normals[4][3], const float *vpn,
	const float *origin, float halfw, float halfh)
{
	int	i, k;
	float	m, d;

	for (i = 0 ; i < 4 ; i++)
	{
		m = R_FACECULL_MARGIN_PX / (i < 2 ? halfw : halfh);
		d = normals[i][0]*vpn[0] + normals[i][1]*vpn[1] + normals[i][2]*vpn[2];

		for (k = 0 ; k < 3 ; k++)
		{
			fc->n[i][k] = normals[i][k] + m * d * vpn[k];
			fc->corner[i][k] = (fc->n[i][k] < 0) ? k : 3 + k;
		}

		fc->dist[i] = fc->n[i][0]*origin[0] + fc->n[i][1]*origin[1] + fc->n[i][2]*origin[2];
	}

	fc->active = 1;
}

/* box[6] = mins[3], maxs[3]. mask: bit i set = test plane i (the others are known to hold the box) */
static inline int R_FaceCullBox (const facecull_t *fc, const float *box, int mask)
{
	int	i;

	for (i = 0 ; i < 4 ; i++)
	{
		if (!(mask & (1 << i)))
			continue;

		if (fc->n[i][0]*box[fc->corner[i][0]] + fc->n[i][1]*box[fc->corner[i][1]] + fc->n[i][2]*box[fc->corner[i][2]] < fc->dist[i])
			return 1;
	}

	return 0;
}

/* vertices: numverts positions, stride floats apart */
static inline int R_FaceCullVerts (const facecull_t *fc, const float *v, int numverts, int stride)
{
	int		i, j;
	const float	*p;

	for (i = 0 ; i < 4 ; i++)
	{
		for (j = 0, p = v ; j < numverts ; j++, p += stride)
			if (fc->n[i][0]*p[0] + fc->n[i][1]*p[1] + fc->n[i][2]*p[2] >= fc->dist[i])
				break;

		if (j == numverts && numverts > 0)
			return 1;
	}

	return 0;
}

#endif
