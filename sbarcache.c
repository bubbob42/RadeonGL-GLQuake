/*
 * sbarcache.c -- the status bar drawn from a cache (2026-12-13).
 *
 * MEASURED (A4000D, 68060/50, RadeonGL 0.61, 640 x 480): skipping Sbar_Draw
 * made every frame of demo1/2/3 1.7-2.0 ms faster, ~6 % of a frame, for about
 * 2.4 KB of commands: the cost is the 68k's, ~50 small pictures and characters
 * a frame, each its own glBegin / 4 x glTexCoord2f + glVertex2f / glEnd and
 * its own texture, though the bar rarely changes.
 *
 * What it does. Sbar_Draw (sbar.c) runs as before, but its helpers
 * (Sbar_DrawPic, Sbar_DrawTransPic, Sbar_DrawCharacter, Sbar_DrawString)
 * and Sbar_DrawFace's fills call Sbar_Rec* here instead of Draw_*. Between
 * Sbar_CacheBegin (Sbar_OneRow) and Sbar_CacheEnd (Sbar_OneRowEnd) they draw
 * nothing; they note what the bar shows, one op per picture or character
 * (x, y and which). At the end of each part of the bar -- the inventory row,
 * the status row: the one-row HUD moves the modelview between them
 * (sbarlate.c), so each is a part of its own -- the ops are compared with the
 * last frame's of that part. Equal: the part's vertex array, built then, is
 * drawn again. Different: it is rebuilt first. The array is drawn with a
 * glDrawElements per texture page.
 *
 * The pictures of the bar and the console characters are copied, as
 * GL_Upload8 / GL_Upload32 made their textures (the palette, the resampling
 * to a power of two, gl_max_size, gl_picmip), into two texture pages: one
 * in gl_solid_format for the pictures without a transparent texel, one in
 * gl_alpha_format for the numbers and the characters (the card stores the
 * two formats differently, so they cannot share a page). Each texture has a
 * one texel border holding what GL_REPEAT, the wrap the separate textures
 * have, would sample beyond its edge, and the filter is the one the pictures
 * were loaded with: the quads sample the same texels with the same weights.
 * The pages are built at the first frame, from copies of the pictures' pixels
 * Sbar_Init took (sbar.c: Draw_PicFromWad is Sbar_PicFromWad there).
 *
 * Draw order is kept. The ops of the two pages are grouped (all of the
 * solid page first) only when no picture of the alpha page overlaps one of the
 * solid page it would then be drawn behind; otherwise a run per change of page.
 *
 * Whatever it cannot do it does the old way, the same Draw_* calls in the
 * same order: a Draw_Fill in the part (the team colours of the deathmatch bar
 * and scoreboard), more than SBC_MAXOPS ops, a picture that is not in the
 * pages (Draw_CachePic's, the pentagram's disc). -nosbarcache and the cvar
 * sbar_cache 0 switch it off.
 *
 * With RadeonGL's GL_RGL_static_arrays and GL_RGL_arrays_tag (the extension
 * string says so) the array carries a white colour per vertex -- the layout
 * the library keys by address in its upload cache -- and is drawn under the
 * static hints with a tag that is new at every rebuild: a part that did not
 * change costs no upload at all. Any other minigl.library gets the plain
 * array (no colour) and sends the vertices each frame.
 *
 * A late module (Makefile.radeongl): linked last, no initialised data, so
 * that no code or data of GLQuake moves.
 */

#include "quakedef.h"
#ifndef QUAKE_AAR
#include <mgl/mglmacros.h>
#endif

#ifdef QUAKE_AAR
#define SBC_COLOR_TYPE	GL_UNSIGNED_BYTE	// white: the byte order does not matter
#else
#define SBC_COLOR_TYPE	MGL_UBYTE_ARGB
#endif

#define SBC_MAXOPS	192
#define SBC_MAXSLOTS	3
#define SBC_MAXSPR	300
#define SBC_TEXRANGE	1024
#define SBC_MAXPAGE	2

#define SPR_NONE	0xffff
#define SPR_CHAR	0x8000		// + the character

#define KIND_PIC	0
#define KIND_TRANS	1
#define KIND_CHAR	2

#ifndef GL_RGL_STATIC_ARRAYS_HINT
#define GL_RGL_STATIC_ARRAYS_HINT	0x52474c01
#endif
#ifndef GL_RGL_STATIC_INDICES_HINT
#define GL_RGL_STATIC_INDICES_HINT	0x52474c02
#endif
#ifndef GL_RGL_ARRAYS_TAG_HINT
#define GL_RGL_ARRAYS_TAG_HINT		0x52474c04
#endif

extern byte	*draw_chars;			// gl_draw.c
extern int	gl_filter_max;			// gl_draw.c
extern cvar_t	gl_picmip;			// gl_draw.c
extern const char *gl_extensions;		// gl_vidamiga.c
void GL_ResampleTexture (unsigned *in, int inwidth, int inheight, unsigned *out, int outwidth, int outheight);

typedef struct			// gl_draw.c's glpic_t, laid over a pic's pixels
{
	int	texnum;
	float	sl, tl, sh, th;
} sbcglpic_t;

typedef struct
{
	short		x, y;
	unsigned short	spr;		// the sprite, SPR_CHAR + c, or SPR_NONE
	unsigned short	kind;
} __attribute__((aligned(4))) sbcop_t;	// compared a longword at a time

typedef struct
{
	qpic_t	*pic;			// NULL: the character set
	int	texnum;			// the picture's own texture
	short	w, h;			// on the screen
	short	tw, th;			// its texture, as GL_Upload32 made it
	short	page, px, py;		// its page, and where its first texel is
	float	s0, t0, s1, t1;
	int	alpha;			// has a transparent texel
	byte	*pix;			// w * h palette indexes, until the pages are built
} sbcspr_t;

typedef struct
{
	float		x, y, z, s, t;
	unsigned	c;		// MGL_UBYTE_ARGB, white
} sbcvert_t;

typedef struct
{
	int	page;
	int	first, count;		// vertices
	int	nidx;
} sbcrun_t;

typedef struct
{
	int		valid;
	int		nops;
	sbcop_t		ops[SBC_MAXOPS];
	int		nruns;
	sbcrun_t	runs[SBC_MAXOPS];
	int		tag;
	sbcvert_t	verts[SBC_MAXOPS * 4];
} sbcslot_t;

typedef struct
{
	int	tex;
	int	w, h;
} sbcpage_t;

// no initialised data and no statics: variables are common symbols, which the
// linker puts at the very end (a static's .bss went before the libraries'
// and moved them, measured); a late module, see above
cvar_t		sbar_cache;		// filled in by Sbar_CacheInit

int	sbc_state;		// 0 nothing yet, 1 collecting, 2 pages built, -1 unusable
int	sbc_nspr;
sbcspr_t	sbc_spr[SBC_MAXSPR];
sbcspr_t	sbc_chars;
byte	*sbc_charpix;
short	sbc_bytex[SBC_TEXRANGE];	// texnum - sbc_texlo -> sprite + 1
int	sbc_texlo;
unsigned	sbc_pal[256];
float	sbc_picmip, sbc_maxsize;
int	sbc_filter, sbc_fmt[SBC_MAXPAGE];	// [0] solid, [1] alpha
sbcpage_t sbc_page[SBC_MAXPAGE];

int	sbc_rgl;		// the static hints are there
int	sbc_tagcount;
unsigned short sbc_idx[SBC_MAXOPS * 6];
sbcslot_t sbc_slots[SBC_MAXSLOTS];

int	sbc_rec;		// recording
int	sbc_slotno;
int	sbc_nops;
sbcop_t	sbc_ops[SBC_MAXOPS];
qpic_t	*sbc_oppic[SBC_MAXOPS];	// for the ones that are not sprites

//=============================================================================

void Sbar_CacheInit (void)
{
	sbar_cache.name = "sbar_cache";
	sbar_cache.string = COM_CheckParm ("-nosbarcache") ? "0" : "1";
	sbar_cache.value = sbar_cache.string[0] == '0' ? 0 : 1;
	sbar_cache.archive = false;
	Cvar_RegisterVariable (&sbar_cache);
}

//=============================================================================
// registering the pictures (Sbar_Init)

static int sbc_scaled (int n)
{
	int	s;

	for (s = 1 ; s < n ; s <<= 1)
		;

	s >>= (int)sbc_picmip;

	if (s > sbc_maxsize)		// as GL_Upload32
		s = (int)sbc_maxsize;

	return s;
}

static int sbc_pow2 (int n)
{
	return n > 0 && (n & (n - 1)) == 0;
}

static int sbc_has255 (const byte *p, int n)
{
	while (n-- > 0)
		if (*p++ == 255)
			return 1;

	return 0;
}

static void sbc_start (void)
{
	int	i;

	sbc_state = 1;
	sbc_picmip = gl_picmip.value;
	sbc_maxsize = gl_max_size.value;
	sbc_filter = gl_filter_max;
	sbc_fmt[0] = gl_solid_format;
	sbc_fmt[1] = gl_alpha_format;

	for (i = 0 ; i < 256 ; i++)
		sbc_pal[i] = d_8to24table[i];

	sbc_charpix = malloc (128 * 128);

	if (!sbc_charpix || !draw_chars)
	{
		sbc_state = -1;
		return;
	}

	memcpy (sbc_charpix, draw_chars, 128 * 128);
	sbc_chars.w = sbc_chars.h = 128;
	sbc_chars.pix = sbc_charpix;
	sbc_chars.alpha = sbc_has255 (sbc_charpix, 128 * 128);
}

/*
 * Draw_PicFromWad, with a copy of the pixels first: Draw_PicFromWad lays its
 * glpic_t over the first 20 of them.
 */
qpic_t *Sbar_PicFromWad (char *name)
{
	qpic_t		*lump, *pic;
	sbcspr_t	*sp;
	sbcglpic_t	*gl;
	byte		*copy;
	int		n, ix;

	if (cls.state == ca_dedicated)
		return Draw_PicFromWad (name);

	if (!sbc_state)
		sbc_start ();

	lump = W_GetLumpName (name);
	n = lump->width * lump->height;
	copy = NULL;

	if (sbc_state > 0 && sbc_nspr < SBC_MAXSPR && n > 0 && (copy = malloc (n)) != NULL)
		memcpy (copy, lump->data, n);

	pic = Draw_PicFromWad (name);

	if (!copy)
		return pic;

	gl = (sbcglpic_t *)pic->data;
	sp = &sbc_spr[sbc_nspr];

	if (!sbc_nspr)
		sbc_texlo = gl->texnum;

	ix = gl->texnum - sbc_texlo;

	if (pic != lump || gl->sl != 0.f || gl->tl != 0.f || gl->sh != 1.f || gl->th != 1.f
		|| ix < 0 || ix >= SBC_TEXRANGE || sbc_bytex[ix])
	{
		free (copy);	// not the plain kind: drawn the old way
		return pic;
	}

	sp->pic = pic;
	sp->texnum = gl->texnum;
	sp->w = pic->width;
	sp->h = pic->height;
	sp->alpha = sbc_has255 (copy, n);
	sp->pix = copy;
	sbc_bytex[ix] = ++sbc_nspr;
	return pic;
}

//=============================================================================
// the pages

static void sbc_dims (sbcspr_t *sp)
{
	sp->tw = sbc_scaled (sp->w);
	sp->th = sbc_scaled (sp->h);
}

/*
 * First fit on shelves, the tallest first. Items are sprites (their texture
 * and a one texel border all round). ord[] lists the ones of this page,
 * tallest first; fills their page, px, py. 0: does not fit.
 */
static int sbc_pack (sbcspr_t **it, int n, int pw, int ph, int pageno)
{
	short	shx[64], shy[64], shh[64];
	int	ns, i, k, w, h, ny;

	ns = 0;
	ny = 0;

	for (i = 0 ; i < n ; i++)
	{
		w = it[i]->tw + 2;
		h = it[i]->th + 2;

		for (k = 0 ; k < ns ; k++)
			if (h <= shh[k] && shx[k] + w <= pw)
				break;

		if (k == ns)
		{
			if (ns == 64 || ny + h > ph || w > pw)
				return 0;

			shx[ns] = 0;
			shy[ns] = ny;
			shh[ns] = h;
			ny += h;
			ns++;
		}

		it[i]->page = pageno;
		it[i]->px = shx[k] + 1;
		it[i]->py = shy[k] + 1;
		shx[k] += w;
	}

	return 1;
}

static void sbc_place (sbcspr_t *sp, unsigned *page, int pw, unsigned *tmp1, unsigned *tmp2)
{
	unsigned	*tex;
	int		i, x, y, sx, sy, n;

	n = sp->w * sp->h;

	for (i = 0 ; i < n ; i++)
		tmp1[i] = sbc_pal[sp->pix[i]];

	if (sp->tw == sp->w && sp->th == sp->h)
		tex = tmp1;

	else
	{
		GL_ResampleTexture (tmp1, sp->w, sp->h, tmp2, sp->tw, sp->th);
		tex = tmp2;
	}

	// the texture and, round it, what GL_REPEAT would sample beyond its edge
	for (y = -1 ; y <= sp->th ; y++)
	{
		sy = (y + sp->th) % sp->th;

		for (x = -1 ; x <= sp->tw ; x++)
		{
			sx = (x + sp->tw) % sp->tw;
			page[(sp->py + y) * pw + sp->px + x] = tex[sy * sp->tw + sx];
		}
	}
}

static void sbc_sort (sbcspr_t **it, int n)
{
	int		i, j;
	sbcspr_t	*t;

	for (i = 1 ; i < n ; i++)
	{
		t = it[i];

		for (j = i ; j > 0 && (it[j-1]->th < t->th || (it[j-1]->th == t->th && it[j-1]->tw < t->tw)) ; j--)
			it[j] = it[j-1];

		it[j] = t;
	}
}

static void sbc_free (void)
{
	int	i;

	for (i = 0 ; i < sbc_nspr ; i++)
	{
		free (sbc_spr[i].pix);
		sbc_spr[i].pix = NULL;
	}

	free (sbc_charpix);
	sbc_charpix = NULL;
	sbc_chars.pix = NULL;
}

static void sbc_build (void)
{
	static const short	dims[][2] = {{512, 256}, {512, 512}, {1024, 512}, {1024, 1024}};
	sbcspr_t	*it[SBC_MAXSPR + 1];
	int		cnt[SBC_MAXPAGE];
	unsigned	*buf, *tmp1, *tmp2;
	int		pg, i, k, n, d, ok, maxn, maxt;

	if (sbc_state != 1 || !sbc_nspr)
	{
		sbc_state = -1;
		sbc_free ();
		return;
	}

	// sizes, and the checks that make a page equal to the separate textures
	sbc_dims (&sbc_chars);
	ok = sbc_pow2 (sbc_chars.tw) && sbc_pow2 (sbc_chars.th);

	for (i = 0 ; i < sbc_nspr ; i++)
	{
		sbc_dims (&sbc_spr[i]);
		ok = ok && sbc_pow2 (sbc_spr[i].tw) && sbc_pow2 (sbc_spr[i].th);
	}

	maxn = sbc_chars.w * sbc_chars.h;
	maxt = sbc_chars.tw * sbc_chars.th;

	for (i = 0 ; i < sbc_nspr ; i++)
	{
		if (sbc_spr[i].w * sbc_spr[i].h > maxn)
			maxn = sbc_spr[i].w * sbc_spr[i].h;

		if (sbc_spr[i].tw * sbc_spr[i].th > maxt)
			maxt = sbc_spr[i].tw * sbc_spr[i].th;
	}

	tmp1 = ok ? malloc (maxn * 4) : NULL;
	tmp2 = ok ? malloc (maxt * 4) : NULL;
	sbc_page[0].tex = sbc_page[1].tex = 0;

	if (!ok || !tmp1 || !tmp2)
		goto fail;

	for (pg = 0 ; pg < SBC_MAXPAGE ; pg++)
	{
		n = 0;

		for (i = 0 ; i < sbc_nspr ; i++)
			if (sbc_spr[i].alpha == pg)
				it[n++] = &sbc_spr[i];

		if (pg == 1)
			it[n++] = &sbc_chars;

		cnt[pg] = n;

		if (!n)
			continue;

		sbc_sort (it, n);

		for (d = 0 ; d < 4 ; d++)
			if (sbc_pack (it, n, dims[d][0], dims[d][1], pg))
				break;

		if (d == 4)
			goto fail;

		sbc_page[pg].w = dims[d][0];
		sbc_page[pg].h = dims[d][1];
		buf = calloc (dims[d][0] * dims[d][1], 4);

		if (!buf)
			goto fail;

		for (i = 0 ; i < n ; i++)
		{
			sbc_place (it[i], buf, dims[d][0], tmp1, tmp2);
		}

		sbc_page[pg].tex = texture_extension_number++;
		GL_Bind (sbc_page[pg].tex);
		glTexImage2D (GL_TEXTURE_2D, 0, sbc_fmt[pg], dims[d][0], dims[d][1], 0, GL_RGBA, GL_UNSIGNED_BYTE, buf);
		glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, sbc_filter);
		glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, sbc_filter);
		free (buf);

		for (i = 0 ; i < n ; i++)
		{
			float	iw = 1.f / (float)dims[d][0], ih = 1.f / (float)dims[d][1];

			it[i]->s0 = (float)it[i]->px * iw;
			it[i]->t0 = (float)it[i]->py * ih;
			it[i]->s1 = (float)(it[i]->px + it[i]->tw) * iw;
			it[i]->t1 = (float)(it[i]->py + it[i]->th) * ih;
		}
	}

	free (tmp1);
	free (tmp2);
	sbc_free ();

	for (k = 0 ; k < SBC_MAXOPS ; k++)
	{
		sbc_idx[k*6+0] = k*4;
		sbc_idx[k*6+1] = k*4 + 1;
		sbc_idx[k*6+2] = k*4 + 2;
		sbc_idx[k*6+3] = k*4;
		sbc_idx[k*6+4] = k*4 + 2;
		sbc_idx[k*6+5] = k*4 + 3;
	}

	sbc_rgl = gl_extensions && strstr (gl_extensions, "GL_RGL_static_arrays")
		&& strstr (gl_extensions, "GL_RGL_arrays_tag") && !COM_CheckParm ("-nosbarstatic");

	sbc_state = 2;
	Con_DPrintf ("Status bar cache: pages %dx%d %dx%d, %d sprites%s\n", sbc_page[0].w, sbc_page[0].h,
		sbc_page[1].w, sbc_page[1].h, sbc_nspr, sbc_rgl ? ", static arrays" : "");
	return;

fail:
	free (tmp1);
	free (tmp2);
	sbc_free ();
	sbc_state = -1;
	Con_DPrintf ("Status bar cache: not usable, the old way\n");
}

//=============================================================================
// the ops

static sbcspr_t *sbc_sprof (const sbcop_t *o)
{
	return (o->spr & SPR_CHAR) ? &sbc_chars : &sbc_spr[o->spr];
}

// the ops so far, the old way (a part it cannot do, a fill, too many)
static void sbc_replay (void)
{
	int		i;
	const sbcop_t	*o;
	qpic_t		*pic;

	for (i = 0, o = sbc_ops ; i < sbc_nops ; i++, o++)
	{
		if (o->kind == KIND_CHAR)
		{
			Draw_Character (o->x, o->y, o->spr - SPR_CHAR);
			continue;
		}

		pic = (o->spr == SPR_NONE) ? sbc_oppic[i] : sbc_spr[o->spr].pic;

		if (o->kind == KIND_TRANS)
			Draw_TransPic (o->x, o->y, pic);

		else
			Draw_Pic (o->x, o->y, pic);
	}

	sbc_nops = 0;
}

static void sbc_abort (void)
{
	sbc_replay ();
	sbc_rec = 0;	// the rest of the bar the old way, until the next Sbar_CacheBegin
}

static unsigned sbc_sprite (qpic_t *pic)
{
	sbcglpic_t	*gl;
	int		ix, s;

	gl = (sbcglpic_t *)pic->data;
	ix = gl->texnum - sbc_texlo;

	if (ix >= 0 && ix < SBC_TEXRANGE)
	{
		s = sbc_bytex[ix];

		if (s && sbc_spr[s-1].pic == pic)
			return s - 1;
	}

	return SPR_NONE;
}

static int sbc_room (void)
{
	if (sbc_nops < SBC_MAXOPS)
		return 1;

	sbc_abort ();
	return 0;
}

void Sbar_RecPic (int x, int y, qpic_t *pic)
{
	sbcop_t		*o;

	if (!sbc_rec || !sbc_room ())
	{
		Draw_Pic (x, y, pic);
		return;
	}

	o = &sbc_ops[sbc_nops];
	o->x = x;
	o->y = y;
	o->kind = KIND_PIC;
	o->spr = sbc_sprite (pic);
	sbc_oppic[sbc_nops++] = pic;
}

void Sbar_RecTransPic (int x, int y, qpic_t *pic)
{
	sbcop_t		*o;

	if (!sbc_rec || !sbc_room ())
	{
		Draw_TransPic (x, y, pic);
		return;
	}

	if (x < 0 || (unsigned)(x + pic->width) > vid.width || y < 0 || (unsigned)(y + pic->height) > vid.height)
		Sys_Error ("Draw_TransPic: bad coordinates");

	o = &sbc_ops[sbc_nops];
	o->x = x;
	o->y = y;
	o->kind = KIND_TRANS;
	o->spr = sbc_sprite (pic);
	sbc_oppic[sbc_nops++] = pic;
}

void Sbar_RecChar (int x, int y, int num)
{
	sbcop_t		*o;

	if (!sbc_rec)
	{
		Draw_Character (x, y, num);
		return;
	}

	if (num == 32 || y <= -8)
		return;		// as Draw_Character

	if (!sbc_room ())
	{
		Draw_Character (x, y, num);
		return;
	}

	o = &sbc_ops[sbc_nops++];
	o->x = x;
	o->y = y;
	o->kind = KIND_CHAR;
	o->spr = SPR_CHAR + (num & 255);
}

void Sbar_RecString (int x, int y, char *str)
{
	if (!sbc_rec)
	{
		Draw_String (x, y, str);
		return;
	}

	for ( ; *str ; str++, x += 8)
		Sbar_RecChar (x, y, *str & 255);	// a part with too many ops is given up: the rest is drawn
}

void Sbar_RecFill (int x, int y, int w, int h, int c)
{
	if (sbc_rec)
		sbc_abort ();

	Draw_Fill (x, y, w, h, c);
}

//=============================================================================
// a part of the bar: the vertices of its ops, and drawing them

static void sbc_rect (const sbcop_t *o, int *w, int *h)
{
	if (o->spr & SPR_CHAR)
		*w = *h = 8;

	else
	{
		*w = sbc_spr[o->spr].w;
		*h = sbc_spr[o->spr].h;
	}
}

static int sbc_overlap (const sbcop_t *a, const sbcop_t *b)
{
	int	aw, ah, bw, bh;

	sbc_rect (a, &aw, &ah);
	sbc_rect (b, &bw, &bh);
	return a->x < b->x + bw && b->x < a->x + aw && a->y < b->y + bh && b->y < a->y + ah;
}

static void sbc_rebuild (sbcslot_t *s)
{
	int		order[SBC_MAXOPS];
	int		i, j, n, k, nsolid, ok;
	sbcvert_t	*v;
	const sbcop_t	*o;
	sbcspr_t	*sp;
	float		fx, fy, s0, t0, s1, t1, fw, fh, iw, ih;
	int		w, h, pg, last;
	int		pgof[SBC_MAXOPS];

	n = sbc_nops;
	nsolid = 0;

	for (i = 0 ; i < n ; i++)
	{
		pgof[i] = sbc_sprof (&sbc_ops[i])->alpha;
		nsolid += !pgof[i];
	}

	// all of the solid page first, if nothing it then passes lies under an alpha one
	ok = nsolid > 0 && nsolid < n;

	for (i = 0 ; ok && i < n ; i++)
		if (pgof[i])
			for (j = i + 1 ; j < n ; j++)
				if (!pgof[j] && sbc_overlap (&sbc_ops[i], &sbc_ops[j]))
				{
					ok = 0;
					break;
				}

	if (ok)
	{
		for (i = 0, k = 0 ; i < n ; i++)
			if (!pgof[i])
				order[k++] = i;

		for (i = 0 ; i < n ; i++)
			if (pgof[i])
				order[k++] = i;
	}

	else
	{
		for (i = 0 ; i < n ; i++)
			order[i] = i;
	}

	s->nruns = 0;
	last = -1;
	v = s->verts;

	for (k = 0 ; k < n ; k++, v += 4)
	{
		i = order[k];
		o = &sbc_ops[i];
		sp = sbc_sprof (o);
		pg = sp->alpha;

		if (pg != last)
		{
			last = pg;
			s->runs[s->nruns].page = pg;
			s->runs[s->nruns].first = k * 4;
			s->runs[s->nruns].count = 0;
			s->runs[s->nruns].nidx = 0;
			s->nruns++;
		}

		s->runs[s->nruns-1].count += 4;
		s->runs[s->nruns-1].nidx += 6;

		fx = (float)o->x;
		fy = (float)o->y;

		if (o->spr & SPR_CHAR)
		{
			int	c = o->spr - SPR_CHAR;

			iw = 1.f / (float)sbc_page[pg].w;
			ih = 1.f / (float)sbc_page[pg].h;
			s0 = (float)(sp->px + (c & 15) * 8) * iw;
			t0 = (float)(sp->py + (c >> 4) * 8) * ih;
			s1 = (float)(sp->px + (c & 15) * 8 + 8) * iw;
			t1 = (float)(sp->py + (c >> 4) * 8 + 8) * ih;
			w = h = 8;
		}

		else
		{
			s0 = sp->s0;
			t0 = sp->t0;
			s1 = sp->s1;
			t1 = sp->t1;
			w = sp->w;
			h = sp->h;
		}

		fw = (float)w;
		fh = (float)h;

		v[0].x = fx;		v[0].y = fy;		v[0].s = s0;	v[0].t = t0;
		v[1].x = fx + fw;	v[1].y = fy;		v[1].s = s1;	v[1].t = t0;
		v[2].x = fx + fw;	v[2].y = fy + fh;	v[2].s = s1;	v[2].t = t1;
		v[3].x = fx;		v[3].y = fy + fh;	v[3].s = s0;	v[3].t = t1;

		for (j = 0 ; j < 4 ; j++)
		{
			v[j].z = 0;
			v[j].c = 0xffffffff;
		}
	}

	memcpy (s->ops, sbc_ops, n * sizeof(sbcop_t));
	s->nops = n;
	s->tag = 0x53424300 + (++sbc_tagcount);
	s->valid = 1;
}

static void sbc_draw (const sbcslot_t *s)
{
	int			r;
	const sbcvert_t		*v;

	if (sbc_rgl)
	{
		glHint (GL_RGL_STATIC_ARRAYS_HINT, GL_NICEST);
		glHint (GL_RGL_STATIC_INDICES_HINT, GL_NICEST);
		glEnableClientState (GL_COLOR_ARRAY);
	}

	else
		glDisableClientState (GL_COLOR_ARRAY);

	glEnableClientState (GL_TEXTURE_COORD_ARRAY);
	glEnableClientState (GL_VERTEX_ARRAY);

	for (r = 0 ; r < s->nruns ; r++)
	{
		v = s->verts + s->runs[r].first;

		GL_Bind (sbc_page[s->runs[r].page].tex);
		glVertexPointer (3, GL_FLOAT, sizeof(sbcvert_t), &v->x);
		glTexCoordPointer (2, GL_FLOAT, sizeof(sbcvert_t), &v->s);

		if (sbc_rgl)
		{
			glColorPointer (4, SBC_COLOR_TYPE, sizeof(sbcvert_t), &v->c);
			glHint (GL_RGL_ARRAYS_TAG_HINT, s->tag);
		}

		glLockArrays (0, s->runs[r].count);
		glDrawElements (GL_TRIANGLES, s->runs[r].nidx, GL_UNSIGNED_SHORT, sbc_idx);
		glUnlockArrays ();
	}

	glDisableClientState (GL_TEXTURE_COORD_ARRAY);
	glDisableClientState (GL_VERTEX_ARRAY);

	if (sbc_rgl)
	{
		glDisableClientState (GL_COLOR_ARRAY);
		glHint (GL_RGL_STATIC_INDICES_HINT, GL_DONT_CARE);
		glHint (GL_RGL_STATIC_ARRAYS_HINT, GL_DONT_CARE);
	}
}

static int sbc_same (const sbcslot_t *s)
{
	const unsigned	*a, *b;
	int		i, n;

	if (!s->valid || s->nops != sbc_nops)
		return 0;

	a = (const unsigned *)s->ops;
	b = (const unsigned *)sbc_ops;
	n = sbc_nops * 2;	// 8 bytes an op

	for (i = 0 ; i < n ; i++)
		if (a[i] != b[i])
			return 0;

	return 1;
}

//=============================================================================
// the frame (sbarlate.c calls these)

void Sbar_CacheBegin (void)
{
	sbc_rec = 0;
	sbc_nops = 0;
	sbc_slotno = 0;

	if (!sbar_cache.value || sbc_state < 0 || cls.state == ca_dedicated)
		return;

	if (sbc_state == 1)
		sbc_build ();

	if (sbc_state != 2)
		return;

	sbc_rec = 1;
}

// the ops of this part are done; the modelview changes next (or the bar ends)
void Sbar_CacheFlush (void)
{
	sbcslot_t	*s;
	int		i;

	if (!sbc_rec)
		return;

	s = &sbc_slots[sbc_slotno < SBC_MAXSLOTS ? sbc_slotno : SBC_MAXSLOTS - 1];
	sbc_slotno++;

	if (!sbc_nops)
		return;

	for (i = 0 ; i < sbc_nops ; i++)
		if (sbc_ops[i].spr == SPR_NONE)
		{
			sbc_replay ();	// a picture that is not in the pages
			return;
		}

	if (!sbc_same (s))
		sbc_rebuild (s);

	sbc_draw (s);
	sbc_nops = 0;
}

void Sbar_CacheEnd (void)
{
	Sbar_CacheFlush ();
	sbc_rec = 0;
}
