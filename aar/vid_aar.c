/*
 * AAR display and GL binding, adapted from the ZZ9000 GLQuake port.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "quakedef.h"
#include <aar/app.h>
#include <aar/ext_zz9000.h>
#include <limits.h>

unsigned d_8to24table[256];
float gldepthmin, gldepthmax;
int texture_extension_number = 1;
qboolean gl_mtexable;
qboolean gl_force_fake_multitex;
/* The native cache stores host-endian mesh data. Do not share it with 68k. */
qboolean cachetris = false;
qboolean fixboundbox;
qboolean quadtex;
cvar_t gl_ztrick = {"gl_ztrick", "0"};
cvar_t gl_gamma = {"gl_gamma", "0.7", true};
const char *gl_vendor, *gl_renderer, *gl_version, *gl_extensions;
int aar_gl_arrays;

static int vid_width = 640;
static int vid_height = 480;
static uint32_t surface_id;
static qboolean surface_open;

void VID_Shutdown(void)
{
	if (surface_open) {
		aar_gl_unbind();
		aar_display_close(surface_id);
		surface_open = false;
	}
}

void VID_SetPalette(unsigned char *palette)
{
	int i;

	/* Load as RGBA bytes on little-endian ARM. Palette index 255 is transparent. */
	for (i = 0; i < 256; ++i) {
		unsigned char *rgba = (unsigned char *)&d_8to24table[i];
		memcpy(rgba, palette + 3 * i, 3);
		rgba[3] = i == 255 ? 0 : 255;
	}
}

static void check_gamma(unsigned char *pal)
{
	int i = COM_CheckParm("-gamma");
	double gamma = i && i < com_argc - 1 ? Q_atof(com_argv[i + 1]) : gl_gamma.value;

	for (i = 0; i < 768; ++i) {
		double value = pow((pal[i] + 1) / 256.0, gamma) * 255.0 + 0.5;
		pal[i] = value >= 255.0 ? 255 : (unsigned char)value;
	}
}

static void GL_Init(void)
{
	gl_vendor = (const char *)glGetString(GL_VENDOR);
	gl_renderer = (const char *)glGetString(GL_RENDERER);
	gl_version = (const char *)glGetString(GL_VERSION);
	gl_extensions = (const char *)glGetString(GL_EXTENSIONS);
	if (!gl_vendor)
		gl_vendor = "";
	if (!gl_renderer)
		gl_renderer = "";
	if (!gl_version)
		gl_version = "";
	if (!gl_extensions)
		gl_extensions = "";

	Con_Printf("GL_VENDOR: %s\n", gl_vendor);
	Con_Printf("GL_RENDERER: %s\n", gl_renderer);
	Con_Printf("GL_VERSION: %s\n", gl_version);
	Con_Printf("GL_EXTENSIONS: %s\n", gl_extensions);

	glClearColor(0, 0, 0, 0);
	glCullFace(GL_FRONT);
	glEnable(GL_TEXTURE_2D);
	glEnable(GL_ALPHA_TEST);
	glAlphaFunc(GL_GREATER, 0.666f);
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	glShadeModel(GL_FLAT);
	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
}

void GL_BeginRendering(int *x, int *y, int *width, int *height)
{
	*x = 0;
	*y = 0;
	*width = vid_width;
	*height = vid_height;
}

void GL_EndRendering(void)
{
	aar_gl_swap();
}

static int dimension(const char *arg, int fallback, int minimum, int maximum)
{
	int i = COM_CheckParm((char *)arg);
	int value = i && i < com_argc - 1 ? Q_atoi(com_argv[i + 1]) : fallback;
	return value < minimum ? minimum : value > maximum ? maximum : value;
}

void VID_Init(unsigned char *palette)
{
	int k;	/* the 2D scale, below */
	aar_surface surface;
	const aar_gl *gl;
	uint32_t bind_flags = 0;
	int fullbright;

	Cvar_RegisterVariable(&gl_ztrick);
	fixboundbox = COM_CheckParm("-fixboundbox") != 0;
	quadtex = COM_CheckParm("-quadtex") != 0;
	vid.maxwarpwidth = 320;
	vid.maxwarpheight = 200;
	vid.colormap = host_colormap;
	memcpy(&fullbright, vid.colormap + 2048 * sizeof fullbright, sizeof fullbright);
	vid.fullbright = 256 - LittleLong(fullbright);

	vid_width = dimension("-width", vid_width, 320, INT_MAX);
	vid_height = dimension("-height", vid_height, 200, INT_MAX);
	if (aar_display_open(vid_width, vid_height, AAR_FMT_RGB565,
	                     COM_CheckParm("-novsync") ? AAR_DISPLAY_LATEST : AAR_DISPLAY_VSYNC,
	                     &surface) != AAR_OK)
		Sys_Error("aar_display_open failed (%d x %d)", vid_width, vid_height);
	surface_id = surface.id;
	surface_open = true;
	if (aar_display_pointer(surface_id, AAR_POINTER_HIDDEN, NULL) != AAR_OK)
		Con_Printf("Could not hide the system pointer\n");
	vid_width = surface.width;
	vid_height = surface.height;

	if (COM_CheckParm("-directpresent"))
		bind_flags |= AAR_ZZ9000_GL_BIND_DIRECT_PRESENT;
	if (COM_CheckParm("-syncpresent"))
		bind_flags |= AAR_ZZ9000_GL_BIND_SYNC_PRESENT;
	gl = bind_flags ? aar_zz9000_gl_bind_flags(surface_id, bind_flags) : aar_gl_bind(surface_id);
	if (!gl)
		Sys_Error("aar_gl_bind failed");

#define HAS_GL(slot) (AAR_GL_COVERS(gl, slot) && gl->slot)
	aar_gl_arrays = HAS_GL(VertexPointer) && HAS_GL(TexCoordPointer) &&
		HAS_GL(ColorPointer) && HAS_GL(EnableClientState) && HAS_GL(DisableClientState) &&
		HAS_GL(DrawArrays) && HAS_GL(DrawElements) && HAS_GL(LockArrays) && HAS_GL(UnlockArrays);
#undef HAS_GL

	/* The 2D at a whole multiple of the surface's pixels on both axes, as
	 * gl_vidamiga.c's VID_SetSizes: R_SetupGL scales the 3D view by
	 * glwidth / vid.width and glheight / vid.height in integers, so a
	 * 640 x 480 console on 1280 x 720 (1.5) left the top third of the
	 * surface undrawn -- each panned page showed its own stale console. */
	k = vid_width / 640;
	if (k < 1)
		k = 1;
	while (k > 1 && (vid_width / k < 320 || vid_height / k < 200))
		k--;
	vid.conwidth = dimension("-conwidth", (vid_width / k) & ~7, 320, vid_width) & ~7;
	vid.conheight = dimension("-conheight", vid_height / k, 200, vid_height);
	vid.width = vid.conwidth;
	vid.height = vid.conheight;
	vid.aspect = (float)vid.height / vid.width * (320.0f / 240.0f);
	vid.numpages = 2;
	vid.recalc_refdef = true;

	check_gamma(palette);
	VID_SetPalette(palette);
	GL_Init();
}
