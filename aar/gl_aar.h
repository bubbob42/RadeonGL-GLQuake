/*
 * GL tokens and libaar declarations for the A32 GLQuake build.
 * Token numbers only. No Khronos header text.
 *
 * The gl* symbols are defined by libaar (they call the aar_gl table).
 * This header does not implement GL.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef GLQUAKE_GL_AAR_H
#define GLQUAKE_GL_AAR_H

#include <aar/gl.h>

typedef uint32_t GLenum;
typedef uint8_t  GLboolean;
typedef uint32_t GLbitfield;
typedef int32_t  GLint;
typedef int32_t  GLsizei;
typedef uint32_t GLuint;
typedef float    GLfloat;
typedef float    GLclampf;
typedef double   GLdouble;
typedef double   GLclampd;
typedef uint8_t  GLubyte;
typedef int8_t   GLbyte;
typedef int16_t  GLshort;
typedef uint16_t GLushort;
typedef void     GLvoid;
#define GL_FALSE 0
#define GL_TRUE  1

#define GL_BYTE           0x1400
#define GL_UNSIGNED_BYTE  0x1401
#define GL_SHORT          0x1402
#define GL_UNSIGNED_SHORT 0x1403
#define GL_INT            0x1404
#define GL_UNSIGNED_INT   0x1405
#define GL_FLOAT          0x1406

#define GL_VERTEX_ARRAY        0x8074
#define GL_NORMAL_ARRAY        0x8075
#define GL_COLOR_ARRAY         0x8076
#define GL_TEXTURE_COORD_ARRAY 0x8078

#define GL_POINTS         0x0000
#define GL_LINES          0x0001
#define GL_LINE_LOOP      0x0002
#define GL_LINE_STRIP     0x0003
#define GL_TRIANGLES      0x0004
#define GL_TRIANGLE_STRIP 0x0005
#define GL_TRIANGLE_FAN   0x0006
#define GL_QUADS          0x0007
#define GL_QUAD_STRIP     0x0008
#define GL_POLYGON        0x0009

#define GL_ZERO 0
#define GL_ONE  1

#define GL_DEPTH_BUFFER_BIT 0x00000100u
#define GL_COLOR_BUFFER_BIT 0x00004000u

#define GL_SRC_COLOR           0x0300
#define GL_ONE_MINUS_SRC_COLOR 0x0301
#define GL_SRC_ALPHA           0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_DST_ALPHA           0x0304
#define GL_ONE_MINUS_DST_ALPHA 0x0305
#define GL_DST_COLOR           0x0306
#define GL_ONE_MINUS_DST_COLOR 0x0307

#define GL_NEVER    0x0200
#define GL_LESS     0x0201
#define GL_EQUAL    0x0202
#define GL_LEQUAL   0x0203
#define GL_GREATER  0x0204
#define GL_NOTEQUAL 0x0205
#define GL_GEQUAL   0x0206
#define GL_ALWAYS   0x0207

#define GL_FRONT          0x0404
#define GL_BACK           0x0405
#define GL_FRONT_AND_BACK 0x0408

#define GL_CULL_FACE  0x0B44
#define GL_DEPTH_TEST 0x0B71
#define GL_ALPHA_TEST 0x0BC0
#define GL_BLEND      0x0BE2
#define GL_DITHER     0x0BD0

#define GL_MODELVIEW  0x1700
#define GL_PROJECTION 0x1701
#define GL_TEXTURE    0x1702

#define GL_MODELVIEW_MATRIX  0x0BA6
#define GL_PROJECTION_MATRIX 0x0BA7
#define GL_VIEWPORT          0x0BA2

#define GL_COLOR_INDEX 0x1900
#define GL_RED         0x1903
#define GL_GREEN       0x1904
#define GL_BLUE        0x1905
#define GL_ALPHA       0x1906
#define GL_RGB         0x1907
#define GL_RGBA        0x1908
#define GL_LUMINANCE   0x1909
#define GL_LUMINANCE_ALPHA 0x190A

#define GL_FLAT   0x1D00
#define GL_SMOOTH 0x1D01

#define GL_FILL  0x1B02
#define GL_LINE  0x1B01
#define GL_POINT 0x1B00

#define GL_REPLACE  0x1E01
#define GL_MODULATE 0x2100
#define GL_DECAL    0x2101

#define GL_TEXTURE_ENV      0x2300
#define GL_TEXTURE_ENV_MODE 0x2200

#define GL_TEXTURE_2D 0x0DE1

#define GL_NEAREST 0x2600
#define GL_LINEAR  0x2601
#define GL_NEAREST_MIPMAP_NEAREST 0x2700
#define GL_LINEAR_MIPMAP_NEAREST  0x2701
#define GL_NEAREST_MIPMAP_LINEAR  0x2702
#define GL_LINEAR_MIPMAP_LINEAR   0x2703

#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_WRAP_S     0x2802
#define GL_TEXTURE_WRAP_T     0x2803
#define GL_GENERATE_MIPMAP    0x8191
#define GL_REPEAT             0x2901
#define GL_CLAMP              0x2900

#define GL_VENDOR     0x1F00
#define GL_RENDERER   0x1F01
#define GL_VERSION    0x1F02
#define GL_EXTENSIONS 0x1F03

#define GL_DONT_CARE 0x1100
#define GL_FASTEST   0x1101
#define GL_NICEST    0x1102
#define GL_PERSPECTIVE_CORRECTION_HINT 0x0C50

#define GL_NO_ERROR          0
#define GL_INVALID_ENUM      0x0500
#define GL_INVALID_VALUE     0x0501
#define GL_INVALID_OPERATION 0x0502
#define GL_STACK_OVERFLOW    0x0503
#define GL_STACK_UNDERFLOW   0x0504
#define GL_OUT_OF_MEMORY     0x0505

#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_UNPACK_ROW_LENGTH 0x0CF2
#define GL_PACK_ALIGNMENT   0x0D05
#define GL_MAX_TEXTURE_SIZE 0x0D33

#define GL_RGBA4     0x8056
#define GL_INTENSITY 0x8049

#ifndef GL_COLOR_INDEX8_EXT
#define GL_COLOR_INDEX8_EXT 0x80E5
#endif

#define GL_FOG                 0x0B60
#define GL_FOG_DENSITY         0x0B62
#define GL_FOG_START           0x0B63
#define GL_FOG_END             0x0B64
#define GL_FOG_MODE            0x0B65
#define GL_FOG_COLOR           0x0B66
#define GL_STENCIL_TEST        0x0B90
#define GL_STENCIL_BUFFER_BIT  0x0400
#define GL_KEEP                0x1E00
#define GL_INCR                0x1E02
#define GL_POLYGON_OFFSET_FILL 0x8037
#define GL_EXP                 0x0800
#define GL_EXP2                0x0801
#define GL_TEXTURE0_ARB        0x84C0
#define GL_TEXTURE1_ARB        0x84C1
#define GL_TEXTURE_MAX_ANISOTROPY_EXT     0x84FE
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF


/* MiniGL's context-first polygon helpers only use the public calls. */
typedef void *GLcontext;
typedef uint32_t ULONG;
typedef uint16_t UWORD;
typedef int32_t LONG;
#define mini_CurrentContext ((GLcontext)0)
#define GLTexCoord2f(ctx, s, t)               glTexCoord2f((s), (t))
#define GLVertex3fv(ctx, v)                   glVertex3fv(v)
#define GLMultiTexCoord2fARB(ctx, unit, s, t) glMultiTexCoord2fARB((unit), (s), (t))

#define GLROT_100 1, 0, 0
#define GLROT_010 0, 1, 0
#define GLROT_001 0, 0, 1
#define glRotatefEXT(angle, axis) glRotatef((angle), axis)
#define glTexEnv glTexEnvi

/* Packed lightmap formats named by the shared renderer. */
#define MGL_UNSIGNED_SHORT_4_4_4_4 0x8033
#define MGL_UNSIGNED_SHORT_5_6_5   0x8363

/* True only when the active GL table has all the array calls Quake needs. */
extern int aar_gl_arrays;

#include "gl_scope.h"

#endif
