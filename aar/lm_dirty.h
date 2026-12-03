/*
 * AAR lightmap rebuild: store a rebuilt surface into the lightmap page and report which
 * rows really changed.
 *
 * R_RenderBrushPoly / R_RenderDynamicLightmaps rebuild a surface whenever its light style
 * moved or a dynamic light touched it, and used to mark the page dirty at once. A rebuild
 * often stores exactly the bytes that are already there (a light that does not reach the
 * surface, a style step below the 8-bit rounding), and every dirty page is one more
 * glTexSubImage2D across the AAR GL table. Each store function here compares each texel it
 * is about to write with the byte(s) already in the page, in the same pass, and reports the
 * range of rows that differ. Nothing is skipped or reordered: the same values are written
 * as before, in the same order.
 *
 * The functions are the final "bound, invert, and shift" loops of R_BuildLightMap and
 * R_BuildLightMapColor, one per lightmap format, with the compare added. They are plain
 * C with no engine dependency so lightmap-byte-dirty/tests/lm_dirty_test.c can run the real code on the host.
 * dest points at the surface's first texel in the page, stride is the page row length in
 * bytes, bl holds the 8.8 light (1 value per texel, 3 for the colour builder).
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef GLQUAKE_AAR_LM_DIRTY_H
#define GLQUAKE_AAR_LM_DIRTY_H

typedef struct aar_lmrect_s
{
	unsigned char l, t, w, h;
} aar_lmrect_t;

/* Rows [t0, t1) of the surface whose bytes differ; empty when t0 >= t1. */
typedef struct aar_lmrows_s
{
	int t0, t1;
} aar_lmrows_t;

/* Grows the page's dirty rectangle (empty when h == 0) to include l, t, w, h. */
static inline void aar_lm_rect_add (aar_lmrect_t *r, int l, int t, int w, int h)
{
	int right, bottom;

	if (!r->h)
	{
		r->l = l;
		r->t = t;
		r->w = w;
		r->h = h;
		return;
	}

	right = r->l + r->w;
	bottom = r->t + r->h;

	if (l + w > right)
		right = l + w;

	if (t + h > bottom)
		bottom = t + h;

	if (l < r->l)
		r->l = l;

	if (t < r->t)
		r->t = t;

	r->w = right - r->l;
	r->h = bottom - r->t;
}

#define AAR_LM_ROWS_BEGIN(rows, tmax) ((rows)->t0 = (tmax), (rows)->t1 = 0)
#define AAR_LM_ROW_END(rows, i, diff) \
	do { if (diff) { if ((i) < (rows)->t0) (rows)->t0 = (i); (rows)->t1 = (i) + 1; } } while (0)

/* R_BuildLightMap, GL_RGBA: only the alpha byte is the light */
static inline void aar_lm_store_rgba_a (const unsigned *bl, unsigned char *dest, int stride, int smax, int tmax, aar_lmrows_t *rows)
{
	int i, j;
	unsigned t, diff;

	AAR_LM_ROWS_BEGIN (rows, tmax);
	stride -= (smax << 2);

	for (i = 0; i < tmax; i++, dest += stride)
	{
		diff = 0;

		for (j = 0; j < smax; j++)
		{
			t = *bl++;
			t >>= 7;

			if (t > 255)
				t = 0;
			else
				t = 255 - t;

			diff |= dest[3] ^ t;
			dest[3] = t;
			dest += 4;
		}

		AAR_LM_ROW_END (rows, i, diff);
	}
}

/* R_BuildLightMap, GL_ALPHA and GL_LUMINANCE */
static inline void aar_lm_store_l8 (const unsigned *bl, unsigned char *dest, int stride, int smax, int tmax, aar_lmrows_t *rows)
{
	int i, j;
	unsigned t, diff;

	AAR_LM_ROWS_BEGIN (rows, tmax);

	for (i = 0; i < tmax; i++, dest += stride)
	{
		diff = 0;

		for (j = 0; j < smax; j++)
		{
			t = *bl++;
			t >>= 7;

			if (t > 255)
				t = 255;

			diff |= dest[j] ^ t;
			dest[j] = t;
		}

		AAR_LM_ROW_END (rows, i, diff);
	}
}

/* R_BuildLightMap, MGL_UNSIGNED_SHORT_4_4_4_4 (grey) */
static inline void aar_lm_store_4444 (const unsigned *bl, unsigned char *dest, int stride, int smax, int tmax, aar_lmrows_t *rows)
{
	int i, j;
	unsigned t, diff;
	unsigned short v, *short_dest;

	AAR_LM_ROWS_BEGIN (rows, tmax);
	stride -= (smax << 1);

	for (i = 0; i < tmax; i++, dest += stride)
	{
		diff = 0;

		for (j = 0; j < smax; j++)
		{
			t = *bl++;
			t >>= 7;

			if (t > 255)
				t = 255;

			short_dest = (unsigned short *)dest;
			v = (unsigned short)((0xf0 << 8) | ((t & 0xf0) << 4) | (t & 0xf0) | ((t & 0xf0) >> 4));
			diff |= *short_dest ^ v;
			*short_dest = v;
			dest += 2;
		}

		AAR_LM_ROW_END (rows, i, diff);
	}
}

/* R_BuildLightMap, MGL_UNSIGNED_SHORT_5_6_5 (grey) */
static inline void aar_lm_store_565 (const unsigned *bl, unsigned char *dest, int stride, int smax, int tmax, aar_lmrows_t *rows)
{
	int i, j;
	unsigned t, diff;
	unsigned short v, *short_dest;

	AAR_LM_ROWS_BEGIN (rows, tmax);
	stride -= (smax << 1);

	for (i = 0; i < tmax; i++, dest += stride)
	{
		diff = 0;

		for (j = 0; j < smax; j++)
		{
			t = *bl++;
			t >>= 7;

			if (t > 255)
				t = 255;

			short_dest = (unsigned short *)dest;
			v = (unsigned short)(((t & 0xf8) << 8) | ((t & 0xfc) << 3) | ((t & 0xf8) >> 3));
			diff |= *short_dest ^ v;
			*short_dest = v;
			dest += 2;
		}

		AAR_LM_ROW_END (rows, i, diff);
	}
}

/* R_BuildLightMapColor, GL_RGBA */
static inline void aar_lm_store_color_rgba (const unsigned *bl, unsigned char *dest, int stride, int smax, int tmax, aar_lmrows_t *rows)
{
	int i, j;
	unsigned t, diff;

	AAR_LM_ROWS_BEGIN (rows, tmax);
	stride -= (smax << 2);

	for (i = 0; i < tmax; i++, dest += stride)
	{
		diff = 0;

		for (j = 0; j < smax; j++)
		{
			t = *bl++ >> 7; if (t > 255) t = 255; diff |= *dest ^ t; *dest++ = t;
			t = *bl++ >> 7; if (t > 255) t = 255; diff |= *dest ^ t; *dest++ = t;
			t = *bl++ >> 7; if (t > 255) t = 255; diff |= *dest ^ t; *dest++ = t;
			diff |= *dest ^ 255;
			*dest++ = 255;
		}

		AAR_LM_ROW_END (rows, i, diff);
	}
}

/* R_BuildLightMapColor, GL_ALPHA and GL_LUMINANCE: the mean of the three channels */
static inline void aar_lm_store_color_l8 (const unsigned *bl, unsigned char *dest, int stride, int smax, int tmax, aar_lmrows_t *rows)
{
	int i, j;
	unsigned t, diff;

	AAR_LM_ROWS_BEGIN (rows, tmax);

	for (i = 0; i < tmax; i++, dest += stride)
	{
		diff = 0;

		for (j = 0; j < smax; j++)
		{
			t = ((bl[0] + bl[1] + bl[2]) * 85) >> 15;
			bl += 3;

			if (t > 255)
				t = 255;

			diff |= dest[j] ^ t;
			dest[j] = t;
		}

		AAR_LM_ROW_END (rows, i, diff);
	}
}

/* R_BuildLightMapColor, MGL_UNSIGNED_SHORT_4_4_4_4 */
static inline void aar_lm_store_color_4444 (const unsigned *bl, unsigned char *dest, int stride, int smax, int tmax, aar_lmrows_t *rows)
{
	int i, j;
	unsigned r, g, b, diff;
	unsigned short v, *short_dest;

	AAR_LM_ROWS_BEGIN (rows, tmax);
	stride -= (smax << 1);

	for (i = 0; i < tmax; i++, dest += stride)
	{
		diff = 0;

		for (j = 0; j < smax; j++)
		{
			r = *bl++ >> 7; if (r > 255) r = 255;
			g = *bl++ >> 7; if (g > 255) g = 255;
			b = *bl++ >> 7; if (b > 255) b = 255;

			short_dest = (unsigned short *)dest;
			v = (unsigned short)((0xf0 << 8) | ((r & 0xf0) << 4) | (g & 0xf0) | ((b & 0xf0) >> 4));
			diff |= *short_dest ^ v;
			*short_dest = v;
			dest += 2;
		}

		AAR_LM_ROW_END (rows, i, diff);
	}
}

/* R_BuildLightMapColor, MGL_UNSIGNED_SHORT_5_6_5 */
static inline void aar_lm_store_color_565 (const unsigned *bl, unsigned char *dest, int stride, int smax, int tmax, aar_lmrows_t *rows)
{
	int i, j;
	unsigned r, g, b, diff;
	unsigned short v, *short_dest;

	AAR_LM_ROWS_BEGIN (rows, tmax);
	stride -= (smax << 1);

	for (i = 0; i < tmax; i++, dest += stride)
	{
		diff = 0;

		for (j = 0; j < smax; j++)
		{
			r = *bl++ >> 7; if (r > 255) r = 255;
			g = *bl++ >> 7; if (g > 255) g = 255;
			b = *bl++ >> 7; if (b > 255) b = 255;

			short_dest = (unsigned short *)dest;
			v = (unsigned short)(((r & 0xf8) << 8) | ((g & 0xfc) << 3) | ((b & 0xf8) >> 3));
			diff |= *short_dest ^ v;
			*short_dest = v;
			dest += 2;
		}

		AAR_LM_ROW_END (rows, i, diff);
	}
}

#endif
