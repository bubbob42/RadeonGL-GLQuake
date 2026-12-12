# Concept: optional card effects through r200shaders.library

2026-12-05 00:25, the user: "can we pimp glquake with optional shaders ?"
The answer that night: yes, optional and cvar-gated, with today's path kept
as the fallback. The order would be the water/lava/slime warp in a vertex
program, then the sky, then alias-model frame interpolation, then extras
that change only the look (caustics, overbright, detail textures). Each
step gets an A/B. The user: "yup, start with a concept".

Status: decided 2026-12-05 (section 9). Nothing is built yet.

## 1. Ground rules

- **Optional.** GLQuake opens `r200shaders.library` (RadeonGL 0.60 and
  later) after its context exists. When the open fails (PiStorm3D's
  MiniGL, midwan's ZZ9000 MiniGL, Warp3D, an older RadeonGL), GLQuake
  draws exactly as today. Command line `-noshaders`: never open it.
- **Every effect has its own cvar**, plus one master cvar. The CPU path
  each effect replaces stays in the source, unchanged, and is what an
  effect falls back to when it is switched off or its program is refused.
- **No slowdown, measured.** GLQuake's speed is RadeonGL's first
  priority. Every step gets an ABBA A/B on Hamiller in two forms:
  - the effect on vs. today's main;
  - the effect built in but switched off vs. today's main. The test
    that decides whether to use the card path is made once per chain,
    never per surface or per vertex.

  A step that is slower either way does not go in.
- **One step at a time.** Each step goes on its own branch, and the next
  step does not start until its A/B is in.

## 2. What r200shaders gives us, and its limits

From `RadeonGL/lib/r2s/README.md` and the 2026-12-03 audit:

- **ARB_vertex_program**:
  - programs are compiled on the host (`tools/vpcompile.py`, also into a
    C array);
  - 64 instructions, 96 parameters, 12 temporaries;
  - inputs are only `vertex.position`, `vertex.normal`, `vertex.color`
    and `vertex.texcoord[n].xy` of units with a texture enabled;
  - `OPTION ARB_position_invariant` is supported;
  - `result.fogcoord` can be written, but on RadeonGL v1 it reaches no
    pixel (corrected 2026-12-12: no code routes it to the fog stage, see
    RadeonGL docs/concept-lerp-effects-2026-12.md, section 2.1). Fog
    under a program goes through the secondary colour's alpha instead:
    `result.color.secondary.w` = the fog factor, which the R200's own fog
    stage reads (GLBench shader.vp.fog, PASS on the card with 0.61).
- **No sine.** ARB_vertex_program has no SIN, and neither does the R200's
  vertex engine. Every warp below needs a sine, so the programs compute
  it with a polynomial: FRC for the range, a parabola, and one refining
  step. That takes 9 instructions, and since the engine works on four
  components at once, three sines cost the same as one.
- **ATI_fragment_shader**:
  - two passes of up to 8 instructions, 6 texture reads a pass;
  - dependent reads in the second pass;
  - constants with 8 bits per component.
- **Speed rules are the fixed function's.** A program reads the
  vertices the draw paths send. Static geometry belongs in locked arrays
  under `GL_RGL_STATIC_ARRAYS_HINT`, keyed by address (and by
  `GL_RGL_ARRAYS_TAG_HINT`, which GLQuake's model fill cache already
  uses).
- **Already there:** `shaders/vp/keyblend.vp`, GLQuake's keyframe blend
  on the card (14 instructions). It was written for step 4 of this
  concept.

## 3. Where the work is today

What is measured (Hamiller, 060 @ 50 MHz):

| Item | Measured |
|---|---|
| Underwater warp (`r_waterwarp 1`, the default) | demo2 at 640 x 480: 30.8 fps; with `r_waterwarp 0`: 38.6 fps. It costs a fifth of the frame. Every submerged surface is left out of the static world chunks and warped on the 68k, three `Q_Sin` per vertex per frame (`R_DrawSequentialPoly`, `DrawGLWaterPoly(Lightmap)`, the underwater queue from b7633ee). |
| demo1 | 34.5 fps at 320 x 240, 33.2 at 640 x 480 (2026-12-04, RadeonGL vram A/B). The 68k is the limit. |
| Model interpolation (`r_interpolations`) | Off by default. With it on, every interpolated frame is new: filled on the 68k and streamed (`GL_RGL_DYNAMIC_ARRAYS_HINT`, +0.7 %), and the model fill cache cannot help. |
| Profile of 1.0 (demo1, 320 x 240) | Library 49 %, world walk 8 %, alias frames 6 %, chunk flush 4.5 %. |

What is not measured yet:

- **Water, lava, slime and teleporters** (`SURF_DRAWTURB`): drawn in
  immediate mode, `GL_POLYGON` by `GL_POLYGON` (`EmitWaterPolys`). Every
  vertex gets two `turbsin` table lookups every frame. The polygons are
  hardly subdivided (`gl_subdivide_size 1024`, against GLQuake's original
  64), so water barely ripples. That is cheaper, but not the original
  look.
- **The sky** (`EmitBothSkyLayers`): a square root per vertex per frame,
  and two passes (the solid layer, then the alpha layer blended over it),
  both in immediate mode.

**Step 0 measures these first:** a qprof profile of demo1, demo2 and
demo3 at 640 x 480, with each item's share of the frame. That decides how
much each effect can win before any code is written.

### Step 0, measured (2026-12-05 09:16-09:20)

Hamiller, GLQuake main (a8b908e) on the released RadeonGL 0.60 library,
640 x 480, PC samples (QuakeProfile; the sampler costs some speed: demo1
30.9 fps, demo2 28.2, demo3 25.9). Shares of all samples, program
functions named through a link map (docs/hw/a4000d/prof_cfx0.sh,
cfx0-demo*.prof in RadeonGL):

| Item | demo1 | demo2 | demo3 |
|---|---|---|---|
| Underwater warp on the 68k (`Q_Sin` + `R_FlushUnderwater`) | -- | 11.5 % | -- |
| ... and its immediate-mode calls in the library (`Hook_GLVertex3fv`, `Hook_GLMultiTexCoord2fvARB`, `Emit`, `Core_Begin`) | -- | about 7 % | -- |
| Water, lava, slime (`EmitWaterPolys`) | 1.1 % | 1.2 % | under 0.4 % |
| Sky (`EmitSkyPolys`, `EmitBothSkyLayers`) | under 0.4 % | under 0.4 % | under 0.4 % |
| Alias model fill (`GL_AliasFill24`, no interpolation in a timedemo) | 2.8 % | 1.6 % | 2.3 % |

- **The underwater warp is a fifth of demo2**, matching the 30.8 vs 38.6
  fps of `r_waterwarp 0`. Step 1 aims at all of it.
- **The turb surfaces cost about 1 %, the sky almost nothing.** Steps 2
  and 3 win little speed: step 2 is worth it for its looks (the finer
  ripple), step 3 hardly at all (question for the user).
- Found on the way, outside this concept: demo3 spends 8.7 % on particles
  (`CL_RunParticles` 4.8 %, `R_DrawParticles` 3.9 %) and 7.5 % in
  `R_MarkLights`. Particle motion is ballistic (origin, velocity, gravity,
  time): a vertex program could move them on the card, a possible later
  step.

## 4. The effects

Steps 1 to 4 move work from the 68k to the card. Players see the same
picture, smoother where it was cut down for speed. Steps L1 to L4 change
only the look.

### Step 1: the underwater warp on the card (`gl_sh_underwater`)

- **Program** `uwarp.vp`, about 21 instructions:
  - angles = (y, x, z) · 0.05 + time, all three in one instruction;
  - three sines;
  - x += 8 · sin(y) · sin(z), y += 8 · sin(x) · sin(z);
  - the MVP;
  - texture and lightmap coordinates passed on unchanged;
  - a fog variant (2026-12-12: `uwarpf.vp`, the factor in
    `result.color.secondary.w`; section 5).
- **Time** is `realtime` wrapped modulo 2π, sent as a local parameter
  once a frame. The sine repeats every 2π, so wrapping changes nothing,
  and it keeps a float precise after hours of play.
- **The game side:** submerged surfaces go into static chunks of their
  own, beside the world's (gl_rsurf.c's chunk builder, which today
  excludes `SURF_UNDERWATER`). They are drawn together, between one
  program enable and one disable. The 68k no longer touches their
  vertices.
- **Fallback:** today's path (the underwater queue and `Q_Sin`),
  unchanged.
- **Expected:** demo2 somewhere between 30.8 and 38.6 fps. How much of
  the gap is the 68k's warp, and how much is leaving the static chunks,
  is not known. Step 0 measures it.
- **Why first:** it is the one item with a measured large cost. The
  user's order put the surface warp (step 2) first, so this is question
  Q1 in section 8.

#### Step 1, measured (2026-12-05 10:14-10:31, branch `shaders-underwater`)

Hamiller, the released RadeonGL 0.60 library, A = GLQuake main (a8b908e),
B = the branch (docs/hw/a4000d/ab_cfx1.sh in RadeonGL):

| Run | A | B |
|---|---|---|
| demo2 640 x 480, ABBA | 31.1, 31.2 fps | **39.6, 39.4 fps (+26.8 %)** |
| demo2, B with `gl_shaders 0` (the off state) | | 31.1 fps (= A) |
| demo2, A with `r_waterwarp 0` (no warp at all) | 38.2 fps | |
| demo1 320 x 240, six pads ABBA | 34.77 fps | 34.70 fps (-0.2 %, noise) |
| demo2 with the checker on, two screenshots | 21.7 fps | 25.8 fps |
| dwords sent (demo2) | 4.87 million | 2.48 million |

- The card's warp is faster than no warp at all on today's build: the
  submerged surfaces now come from the static chunks (the upload cache keeps
  them on the card) instead of being copied every frame.
- No GL error, no idle wait, no frame dropped, the checker clean; the
  console says "card effects: r200shaders.library 1.0, underwater warp".
- On the host: uwarp.vp in RadeonGL's R200 simulator against the 68k
  formula, 10,000 random vertices: no fault, worst 0.0097 world units
  (tools/test_uwarp.sh).
- The picture, frame-exact (docs/hw/a4000d/dump_cfx1.py in RadeonGL): one
  binary on RadeonGL 0.60's null card, timedemo demo2 frames recorded
  (RadeonGLDump) and rendered on the host by r200view, which runs the
  program. Frame 500 (under water): the card's warp and the 68k's bend the
  same edges by the same amount (their phase differs: `realtime` follows
  each run's speed), no warp shows them straight; nothing missing. Frames
  300 and 340 (above water): the card's and the 68k's renders are
  byte-identical.

### Step 2: water, lava, slime and teleporters on the card (`gl_sh_turb`)

- **Program** `turb.vp`, about 17 instructions:
  - s = (os + 8 · sin(ot/8 + time)) / 64, and t the same with s and t
    swapped: the formula of `EmitWaterPolys`;
  - the sine is computed, not looked up in a 256-step table. The ripple
    is the same, only smoother;
  - `OPTION ARB_position_invariant`: the positions do not change.
- **The game side:** at map load, the turb surfaces go into static
  arrays per texture, drawn with `glDrawElements` inside
  `glLockArraysEXT` under the static hint. This replaces one
  `GL_POLYGON` per polygon every frame. `r_wateralpha` keeps working
  (blending is fixed-function).
- **Looks, optional:** with the card doing the warp, finer subdivision
  costs vertices on the card, not 68k time. `gl_subdivide_size 128` or
  256 would bring back GLQuake's visible ripple. Its own A/B and
  screenshots; question Q6.

#### Step 2, measured (2026-12-05 11:10-12:00, branch `shaders-turb`): NOT usable on 0.60

A = step 1 (750110e), B = step 2, Hamiller, RadeonGL 0.60:

| Run | A | B |
|---|---|---|
| demo2 640 x 480, ABBA | 39.2, 39.1 fps | 30.9, 29.1 fps (5 and 7 hangs) |
| demo2, B with `gl_sh_turb 0` | | 39.5 fps (= A) |
| demo2, B without the underwater program | | 24.7 fps (7 hangs) |
| demo2, B without the program's colour write | | 30.5 fps (5 hangs) |
| demo1 320 x 240, pad 0 | 34.7 fps | 31.7 fps (0 hangs) |

- **demo2 hangs the R200** 5-7 times a run (the watchdog resets the engine,
  about a second each), whatever the program writes and whether the
  underwater program runs too; demo1 never. Something of demo2's water
  (seen from below, bigger, polygons crossing the near plane...) is the
  trigger; RadeonGL's probe GLVPHang does not hang (RadeonGL docs/TODO.md,
  2026-12-05, lead 1).
- **demo1 costs 9 % without any hang**: turning texture unit 1 off for the
  water makes RadeonGL 0.60 copy the locked water into the stream at every
  flush (measured with GLVPHang: 11.5 MB against 56 KB, +2.7 ms a frame;
  lead 2). A workaround on the game side: leave unit 1 on for the water
  with a white texture.
- The 68k water path stays; step 2 waits for both leads.

**Both leads closed the same day (12:00-13:00):**
- Lead 2 (demo1's cost): step 2 now keeps unit 1 on with a white texel,
  so the water has the world's vertex layout, which RadeonGL 0.60 caches:
  demo1 34.6 fps against step 1's 34.7.
- Lead 1 (the hangs): RadeonGL lacked an SE_TCL_STATE_FLUSH before the
  SE_VAP_CNTL write that switches a program on or off (Mesa: Doom 3's
  vertex-program lock-ups). Fixed on RadeonGL branch tcl-flush (from 0.60,
  vprog.c only, hot layout unchanged, GLQuake main A/B +0.12 %, neutral).
  Step 2 on it: demo2 0 and 0 hangs, 39.8/39.4 fps -- as fast as step 1,
  no faster (the water was ~1 % of the frame).
- **Consequence:** the card effects must switch on only with a RadeonGL that
  has the flush (a version check once it is released); step 1 makes the
  same on/off switch and is exposed on 0.60 too, although it never hung in
  our runs.
- Step 2's own value is now the finer ripple (gl_subdivide_size 128/256 on
  the card path), the next test.

#### Step 2b, measured (2026-12-05 13:46-14:20): the finer ripple, 256

GLQuake step 2 on RadeonGL tcl-flush (docs/hw/a4000d/ab_cfx2b.sh). The water
at each gl_subdivide_size (null card, -worldvacheck; every surface fits a
chunk, none falls back to the 68k):

| | 1024 | 256 | 128 |
|---|---|---|---|
| demo1 water | 832 vertices, 2 chunks | 1160, 3 | 1888, 3 |
| demo2 water | 1638 vertices, 4 chunks | 2344, 4 | 3448, 5 |
| demo2 640 x 480 | 39.6, 39.6 fps | 39.5, 39.4 (-0.4 %) | 39.0, 39.1 (-1.4 %) |
| demo1 320 x 240 | 34.3, 34.5 fps | 34.6, 34.6 (+0.6 %) | 34.3, 34.5 (0) |

(the sky was subdivided the same way in these runs.) **256 is no slower;
128 costs 1.4 % in demo2.** By the user's decision 256 is now the card
path's default: `gl_sh_turbsize 256` subdivides the water only, and only
when the card will warp it at map load; the sky and the 68k's water keep
gl_subdivide_size (1024). Checked: demo2's water 2344 vertices with the sky
at 1024, demo2 39.6 fps, demo1 34.2 (one run each), no hang. A still frame
cannot show the gain (the ripple's phase follows each run's realtime): it
is in motion -- across a huge polygon the per-vertex warp slides the
texture linearly, smaller polygons wobble it locally, as GLQuake's
original 64-unit water does.

### Step 3: the sky on the card (`gl_sh_sky`)

- **Program** `sky.vp`, about 9 instructions:
  - dir = vertex − view origin, z · 3;
  - RSQ for the length (the 68k uses `sqrt`);
  - both layers' coordinates from the same `dir`, `speedscale/128` and
    `local_ss/128` as local parameters;
  - `ARB_position_invariant`.
- **One pass instead of two.** Unit 0 draws the solid layer (REPLACE)
  and unit 1 the alpha layer (DECAL), all fixed-function. No fragment
  shader is needed.
- **Static arrays** like step 2.
- **Skybox maps** (`R_DrawSkyBox`) stay as they are.

### Step 4: model frame interpolation on the card (`gl_sh_lerp`)

- **Program** `keyblend.vp`, which exists:
  - pose A in `vertex.position`, pose B in `vertex.normal`;
  - each pose's shade in `vertex.color` x and y;
  - the blend factor, shadelight and ambient as local parameters.
- **The game side:** the model fill cache's key grows by pose B. A fill
  is keyed by model, chunk, pose A, pose B, shadedots and alpha.
  Animation cycles are short, so pairs repeat and stay cached on the
  card: an interpolated draw costs about what a plain draw costs today.
  The record grows from 24 to 36 bytes (pose B), so it needs a ring of
  its own.
- **Passes over the same model use the same program:** the fullbright
  pass, `gl_doubleeyes` and the player colours. Otherwise depth could
  differ between passes. Shadows (`r_shadows`) blend on the 68k as today
  (off by default).
- **Then** `r_interpolations` can be on by default when the card does
  it: smoother monsters at no cost (question Q3).

#### Step 4, measured (2026-12-05 14:45-15:16, branch `shaders-lerp`): works, saves nothing yet

alerp.vp (12 instructions; host test: positions within 0.00002, colour
exact) and an interpolated model fill cache keyed by both poses (36-byte
records: pose 1, pose 2 in the normal, pose 1's shade). Null card, checker
on: 0 errors. On RadeonGL tcl-flush, ab_cfx4.sh, mirrored order:

| | interpolation off | the 68k blends | the card blends |
|---|---|---|---|
| demo1 320 x 240 | 34.7, 34.6 fps | 32.7, 32.7 (-5.6 %) | 32.4, 32.0 (-7.1 %) |
| demo2 640 x 480 | 39.4, 39.5 fps | 37.1, 37.2 (-5.8 %) | 36.9, 37.1 (-6.2 %) |

- The card's cache works: demo1's stream 13.35 MB (the 68k) -> 10.07 MB,
  about the 10.3 MB of no interpolation. But it is no faster than the
  68k: the vertex fill is not where interpolation's ~6 % goes, and a
  program switched on and off per model adds ~260 dwords a frame.
- Suspects for the 6 %: the interpolated path places each model with six
  matrix calls (R_RotateInterpolatedForEntity + translates and the scale)
  where the plain path uses one matrix (R_MultModelMatrix); the per-entity
  origin/angle blending; the fill cache's misses on pose changes. A profile
  of the three decides (prof_cfx4.sh).
- Interpolation stays off by default (the user's rule: on only at no cost).

#### Step 4, where it goes (2026-12-05 16:41-16:50, Hamiller fresh, RadeonGL tcl-flush 978ec04)

PC-sample profiles of GLQuake-cfx4, demo1 320 x 240 (prof_cfx4.sh): no
interpolation 5795 samples, the 68k blending 6135 (+340), the card 6239
(+444). Against no interpolation:

| | the 68k blends | the card blends |
|---|---|---|
| GL_DrawAliasArrayBlendedFrame (the blend) | +135 | -77 |
| the stream: card.o + core_array.o | +144 | +7 |
| Core_PackLit (new pose pairs packed: the generic lit packer, 36-byte records) | 0 | +80 |
| the fill cache's lookups (folded into R_ClearModelFillCache) | -14 | +50 |
| program on/off per model: Send, Comp, R2E_Vectors, Mat_Mul | +2 | ~+90 |
| the interpolated placement: Core_Sin, Core_Translatef, R_RotateInterpolatedForEntity | +38 | +49 |

(Functions under ~30 samples move by about that much between runs.)

One matrix for the interpolated placement (R_InterpolatedPlacement,
uncommitted; ab/GLQuake-cfx4m, ab_cfx4m.sh, demo1 320 x 240, mirrored):
off 28.2/27.8 s, the 68k 29.2/29.2 (-4.1 %, was -5.6 %), the card 29.8/29.8
(-6.1 %, was -7.1 %). It helps both; the card is still behind the 68k.
What the card path could still win: the program switched on once for a
frame's interpolated models instead of per model (RadeonGL sends the whole
program at every activation, and since 978ec04 the fixed function's MVP
after every disable), and a cheaper pack of new pairs (a keyed fast packer
for the 36-byte layout in RadeonGL: hot path, A/B).

#### Step 4, the card path pushed (2026-12-05 17:47-18:53, Hamiller)

Two changes, each measured on its own, one binary (ab/GLQuake-cfx4b):
- **gl_sh_lerpbatch 1** (GLQuake, default): the blending program stays on
  from one interpolated model to the next and over the view model;
  every fixed-function draw in between switches it off first
  (Sh_LerpFlush: the 68k model path, models without batch chunks, the
  shadows). While on, only the blend and the light go across (a bind,
  even of the same program, makes RadeonGL send it all again).
- **RadeonGL lerp-pack** (f75e83e, from tcl-flush): the 36-byte layout
  packed straight through (arraylit.c PackXyzNArgbSt) instead of
  Core_PackLit's Fetch per vertex.

Picture check (null card, checker on, frames 300 and 600 of demo1: the
weapon; a monster in a fight, torches): the program per model, batched,
and batched on lerp-pack pixel-identical, 0 checker errors.

| demo, 320x240 / 640x480 | off | the 68k | card, per model | card, batched | batched + lerp-pack |
|---|---|---|---|---|---|
| demo1 (s) | 28.05 | 29.50 (+5.2 %) | 29.95 (+6.8 %) | 29.70 (+5.9 %) | 29.25 (+4.3 %) |
| demo2 (s) | 25.10 | 26.40 (+5.2 %) | 26.70 (+6.4 %) | 26.40 (+5.2 %) | 26.15 (+4.2 %) |

The card path is now about 1 % cheaper than the 68k's; interpolation
still costs ~4 %, so it stays off by default (the user's rule). ⚠
lerp-pack measured GLQuake main (no interpolation, never reaches the new
code) 0.78 % slower than 0.60 (six pads, all pairs slower or equal;
tcl-flush alone +0.21 % +- 0.20 %): the code hunk grew 380 bytes more,
the hot functions stayed in place -- a layout effect to settle before it
can go anywhere (a direct A/B against tcl-flush, then a pad).

### Looks only (each off by default, chosen after steps 1 to 4)

- **L1 Overbright** (`gl_overbright`): lightmaps built at half
  intensity and multiplied by 2 on the card (`ARB_texture_env_combine`
  `RGB_SCALE`, or a shader's `2X`). This gives the brightness range of
  software Quake: light above white instead of a clamp. It changes the
  look of the whole game. The 16-bit screen may band: screenshots in 16
  and 32 bit.
- **L2 Caustics under water** (`gl_caustics`): a light pattern drawn
  over submerged surfaces (the same chunks as step 1). It is a texture
  generated at startup, so no new game files are needed. The
  coordinates come from world x/y plus time in `uwarp.vp`, and an extra
  texture unit adds it. It costs fill on submerged surfaces only.
- **L3 Per-pixel water ripple** (`gl_waterripple`): software Quake
  warps water per pixel, GLQuake per vertex. A fragment shader can do it
  per pixel:
  - pass 1 reads a sine texture twice, with coordinates from `turb.vp`;
  - pass 2 reads the water texture at its coordinates plus that offset
    (a dependent read).

  To check first: the shader registers' range. Texture coordinates
  through a register must stay small, so each polygon's coordinates are
  rebased by whole repeats at load. That does not change the picture
  under `GL_REPEAT`. A small test program measures the range on the card
  before anything is built.
- **L4 Detail textures:** a fine noise texture over the world, close up.
  **Not recommended:** it costs fill and a texture unit on every world
  pixel, in the path where speed matters most.

## 5. How it fits into GLQuake

- **The new module `gl_shaders.c` / `gl_shaders.h`** does the following:
  - opens and closes the library in the order the README gives (after
    the context, from the drawing task, before the context goes);
  - loads the programs from C arrays generated from `shaders/*.vp`;
  - registers the cvars and answers "card path for this effect?" with
    one flag per effect, read once per chain.
- **A video mode switch** (the Video Modes page switches live, U6) makes
  a new context. The programs are loaded again with it, and every effect
  stays on its fallback until they are.
- **A refused program** gets one console line with
  `r2sGetProgramErrorStringARB()`, and that effect stays on its
  fallback.
- **Fog** (`gl_fog 1`; corrected 2026-12-12): every program has a
  variant -- `alerpf.vp`, `uwarpf.vp`, `turbf.vp` -- with four more
  instructions that write the fog factor clamp((end - d) / (end -
  start), 0, 1), d = clip w (the eye distance: GLQuake projects with
  glFrustum only), into `result.color.secondary.w`. The R200's fog stage
  mixes by that alpha, as it does for the fixed function.
  `result.fogcoord`, planned here first, reaches no pixel on RadeonGL v1.
  `Sh_BeginFrame` picks each effect's program for the frame -- the
  variant while `gl_fog` is on -- into `sh_underwater`, `sh_turb` and
  `sh_lerp` (0: the 68k), which the On functions bind, so they keep
  shaders-menu's code and addresses; the variants'
  parameter `program.env[0]` = (-1 / (end - start), end / (end
  - start), 0, 1) is set once a frame from `gl_fogstart` and `gl_fogend`.
  The variants are files, `fogvp/uwarpf.rvp`, `turbf.rvp` and
  `alerpf.rvp` beside GLQuake (the release installs them), read at
  `Sh_Init` by the late module `shaderlate.c`; a variant that is missing
  or refused leaves its effect on the 68k under fog, as every effect did
  before, and the console names it. **Why files** (MEASURED on Hamiller,
  2026-12-12, fog and interpolation off, rotated series of six load
  addresses): with the three programs as arrays in the program, GLQuake
  was 0.3-0.7 % slower than shaders-menu, although every function that
  runs a frame sat at shaders-menu's address (candidate C: no better). A
  control with nothing but 10.65 KB of dead code linked last -- the
  arrays' size -- was as slow (demo1 +0.59 %, t 3.5); the build that reads
  the files (code hunk +1.7 KB) was as fast as shaders-menu (demo1
  -0.33 %, demo2 -0.27 %). The code hunk's size moves where its data
  lands against it, which the load-address pads do not randomize.
- **Build:** the `.vp` sources live in `shaders/`. The generated `.h`
  arrays are committed, so a GLQuake build needs no Python. RadeonGL's
  `gmake glquake` gets a rule to regenerate them. The 68040 build gains
  the same: it is more CPU-bound than the 060 one.

## 6. How each step is checked

- **On the host:** each program runs in RadeonGL's R200 simulator
  (r200sim, which runs PVS programs) against GLQuake's own C formula,
  for 10,000 random vertices. The program must agree within a float's
  rounding plus the polynomial sine's error (about 0.1 % of the
  amplitude, under a hundredth of a texel).
- **On Hamiller** (the standing rules: fragmentation check, USBGuard
  HOLD, Herald and the blanker quit):
  - ABBA A/B of demo1, demo2 and demo3 at 320 x 240 and 640 x 480;
  - the off-state A/B;
  - screenshots of the card path and the 68k path at the same frames,
    compared;
  - the checker on, and the library log clean.
- **The audit's item H:** the fixed function after a program was
  unbound is a cost GLQuake never paid so far. Step 1's A/B is the first
  to show it.

## 7. Steps

| Step | Branch | Does | A/B |
|---|---|---|---|
| 0 | (none) | qprof profile, shares of underwater, turb, sky and interpolation | (none) |
| 1 | `shaders-underwater` | `gl_shaders.c`, `uwarp.vp`, submerged chunks | demo2 above all |
| 2 | `shaders-turb` | `turb.vp`, static turb arrays; the subdivision test | demos with water |
| 3 | `shaders-sky` | `sky.vp`, one pass | demos with sky |
| 4 | `shaders-lerp` | `keyblend.vp`, the fill cache's second pose | `r_interpolations 1` |
| 5 | `shaders-menu` | the Details page lines (below), the ReadMe | (none) |
| L1-L3 | one each | the extras the user picks | each |

The menu (the Details page, `M_Detail`, under its present lines). Only
when the library opened; otherwise one line says "card effects  n/a":

```
   card effects     on
     water warp     card
           sky      card
  interpolation     card
    overbright      off
      caustics      off
```

## 8. Questions

1. **Order: the underwater warp first?** It is the only item with a
   measured large cost (a fifth of demo2's frame). The surface warp the
   user named first is step 2. *Recommended: underwater first, then the
   order as the user gave it.*
2. **Defaults.** *Recommended:* steps 1 to 3 on by default when the
   library opens and their A/B is no slower. They show the same picture,
   faster. The looks extras L1 to L3 are off by default.
3. **Interpolation on by default with the card path?** That changes how
   monsters move (smoother). *Recommended: yes, once step 4's A/B shows
   no cost.* `r_interpolations 0` brings back the classic stepping.
4. **Which looks extras to plan in detail?** *Recommended: L1
   (overbright) and L2 (caustics). L3 after the register range is
   measured. L4 not.*
5. **Menu:** *Recommended: the Details page lines only. QuakeLauncher
   gets no new checkbox (the cvars are archived in config.cfg).*
6. **Finer water with the card path** (`gl_subdivide_size` 128 or 256
   instead of 1024): GLQuake's original visible ripple. *Recommended: make
   it the card path's default if its A/B is no slower; the 68k path keeps
   1024.*

## 9. Decisions (the user, 2026-12-05)

- Branches: **every change goes to an experimental branch based on 0.60.**
  RadeonGL changes branch from RadeonGL 0.60 (a4bdde0), not from main.
  GLQuake branches start from GLQuake main (a8b908e: 1.9 plus the
  underwater-lightmaps merge, which step 1 builds on) and are measured
  against the released RadeonGL 0.60 library.
- Order: **the underwater warp first** (step 1), then water/lava/slime,
  sky, interpolation.
- Defaults: **steps 1 to 3 on** when the library opens and their A/B is no
  slower; the looks extras off.
- Interpolation: **on by default with the card path**, once step 4's A/B
  shows no cost.
- Extras to plan in detail: **L1 overbright and L2 caustics.** Not L3 or L4
  for now.
- Menu: **the Details page only.**
- Water mesh: **the finer subdivision (128 or 256) becomes the card path's
  default if its A/B is no slower**; the 68k path keeps 1024.
- Next: **step 0 (the profile), then step 1.**
- 2026-12-05 11:03, after step 1: **next is step 2** (water, lava, slime);
  **step 3 (the sky) is dropped** -- the profile puts the sky under 0.4 % of
  every demo's frame. Step 2 branches from step 1 (`shaders-turb` from
  `shaders-underwater`: it needs gl_shaders.c); its A/B compares against the
  step 1 build.
- 2026-12-06 evening, after watching the card effects on Hamiller
  (PlayQuakeFX: shaders-lerp cd24d51 on RadeonGL 0.61): **"interpolation
  looks great and deserves an entry in video options"** -- a line for
  `r_interpolations` (card path) in the Video Options page, beside the
  Details page's card-effect lines of step 5. The default stays off while
  it costs (~5 %, the user's rule: on by default only at no cost).
