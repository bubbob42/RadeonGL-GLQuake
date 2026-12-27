# GLQuake for minigl.library -- RadeonGL edition 1.11

GLQuake for AmigaOS 3.x on a 68040 or 68060, as a `minigl.library` 29.1
client (dispatch interface ABI 5). It runs on any `minigl.library` 29.1:
PiStorm3D, the Warp3D/MiniGL classic library, RadeonGL. Where the library
is RadeonGL 0.7 or later, it uses that library's own extension and draws the
world faster; RadeonGL 0.8 adds vertical sync and every screen mode of the
card, 0.25 supersampling (Video Options), and 0.28 keeps the card for
GLQuake while its screen is in front. With RadeonGL 0.61, whose
`r200shaders.library` runs vertex programs on the card, the Radeon also
draws the underwater warp, the warp of water, lava and slime, and the
blending of interpolated models (1.10).

It is Dennis Boon's and Steffen Häuser's GLQuake from Aminet
(`game/shoot/MiniGL_Library_Quake1`, 7 October 2026), built for the 68060
and the 68040, with crash fixes, picture fixes and a faster renderer.

## What is new against the Aminet release

**A faster status bar** (1.11)

The status bar -- health, armour, ammo, the weapons, the items, the face --
was some fifty small pictures, each sent to the card on its own in every
frame. Now its pictures sit on two texture pages, and each part of the bar
is drawn in one go and rebuilt only when something on it changes; with
RadeonGL an unchanged bar is not sent again at all. It looks the same.
demo1 at 640 x 480: 33.7 -> 34.3 fps, demo2: 39.4 -> 40.3 fps.
`sbar_cache 0` draws it the old way.

**Card effects on the Radeon** (1.10)

With RadeonGL 0.61 or later, its `r200shaders.library` runs small vertex
programs on the Radeon, and GLQuake hands it work the 68060 did before.
With any other library everything is drawn as before.

- **The underwater warp** on the card: seen from under water the world
  sways as before, but the Radeon moves the vertices. demo2 at 640 x 480,
  whose fight is under water: 31.1 -> 39.5 fps.
- **Water, lava, slime and teleporters** warped on the card, in a finer
  mesh (256 units instead of 1024, `gl_sh_turbsize`): smoother ripples at
  the same speed.
- **Model interpolation** (`r_interpolations 1`): the Radeon blends a
  model's two animation frames, about 1 % cheaper than the 68k's
  blending. Interpolation still costs about 4 %, so it stays off by
  default.
- **Under fog too.** With `gl_fog 1` the effects stay on the card: each
  has a variant that writes the fog factor itself. The variants are three
  small files in the drawer `fogvp` beside GLQuake (the Installer copies
  them); without them fog sends the effects back to the 68k, as before.
  As files they cost nothing with fog off; built into the program they
  made it 0.3-0.7 % slower (its code grew by 10 KB).
- **Video Options** gains two items, Interpolation and Fog (below).

**Start window and menus** (1.2)

- **QuakeLauncher**, the start window. It shows the GLQuake installed beside
  it and offers the game (Quake, the mission packs, or a mod in a drawer
  beside `id1`), the screen size, 16 or 32 bits, vertical sync, sound, the
  game's memory, RadeonGL's command check and further arguments. It keeps
  them in `QuakeLauncher.prefs` and starts the game; its window comes back
  when the game ends. It needs AmigaOS 3.2's ReAction classes; on 3.1 the
  start script `PlayQuake` does the job.
- **Options > Video Options** (1.5; Texture filter since 1.6, Anisotropy
  since 1.7, Frame rate since 1.7.1, Supersampling since 1.8,
  Interpolation and Fog since 1.10), nine items:
  - **Choose screenmode** opens the list of the screen modes the library
    offers, switched live with Enter. A mode that does not open says why,
    for example "not enough memory for the back buffer".
  - **Display sync**, how a finished frame reaches the screen, fastest
    first, each with its cost in brackets on the page: `off` (copied at
    once: fast, tears), `ScrollVPort` (fast: three buffers, the screen
    panned; tear-free from RadeonGL 0.15 on: with 0.14 a fast 68060 showed
    torn bands), `vsync` (slower: copied behind the beam; the default
    since 1.5.1), `ChangeScreenBuffer` (slow: three buffers, Intuition
    switches) or `ChangeScreenBuffer` (slow / unsafe: the same without
    waiting for each switch's DispMessage; Picasso96's maintainer says
    that is not safe, and it was no faster). On the A4000D with RadeonGL
    0.14, demo1 at 1280 x 720: 32.2, 32.1, 29.9, 21.6 and 21.6 fps; at
    1920 x 1080: 28.7, 30.6, 22.4, 17.0 and 17.0. ScrollVPort is that fast
    from RadeonGL 0.14 on (0.13: 26.6 and 21.9; 0.15, which stops its
    tearing, measured 31.5 and 27.9 in its own A/B); the unsafe way needs 0.14
    (older versions treat it as the one before it). Live with RadeonGL
    0.12, with an older RadeonGL the three-buffer ways from the next
    start.
  - **Screen depth**, 16 or 32 bit, from the next start.
  - **Texture filter**, live: `Sharp` (square texels up close, the mip
    levels blended: the look of software Quake), `Bilinear` (smooth texels,
    visible bands where the mip level changes; GLQuake's default) or
    `Trilinear` (smooth, no bands). Saved in config.cfg as the
    `gl_texturemode` command; a mode set from the console that is none of
    the three shows as `Custom`. The names hold with RadeonGL 0.18 and
    later: up to 0.17 the card drew Sharp's and Bilinear's mip modes the
    wrong way round.
  - **Anisotropy**, live: `Off`, `2x`, `4x`, `8x` or `16x` (as far as the
    library goes): floors and walls seen at a slant stay sharp much
    further into the distance. Saved in config.cfg as the `gl_anisotropy`
    command. With RadeonGL 0.20 it costs under 1 % even at 1920 x 1080,
    and 16x no more than 8x; with 0.19 about 3 %. The R200 blends no mip
    levels under anisotropy: with Trilinear the mip bands come back, and
    the help line says so. A library without anisotropic filtering shows
    `none`.
  - **Frame rate**, live: `Off` or `On`, the frames a second in the top
    right corner (the `drawfps` setting, saved). A `drawfps 2` from the
    console, which also prints the rate there, shows as `On + console`.
  - **Supersampling**, live (the screen opens anew): `Off`, `2x` or `4x`.
    RadeonGL 0.25 and later draw the picture at twice the height (2x) or
    twice the width and height (4x) and the Radeon filters it down, every
    pixel the mean of two or four: edges stop stepping, textures show
    finer detail, at little cost (demo1 at 640 x 480 with 4x: 33.4 fps
    against 33.7; at 1280 x 720 with 2x: 32.2 against 34.1). The Radeon
    draws at most 2048 pixels a side, so 4x fits screens up to
    1024 x 1024 and 2x up to 1024 tall; a bigger mode
    offers `Off` only, and the Video Modes page shows what the mode under
    the cursor would get. Supersampling copies each frame, so Display
    sync's three-buffer ways do not go with it: choosing it switches
    Display sync to `vsync`, and while it is on Display sync offers `off`
    and `vsync` only. Saved as `vid_supersample`; its default leaves
    RadeonGL's own `RadeonGLSupersample` setting alone, which then shows
    as `(RadeonGL)`. With RadeonGL 0.26 the page shows what the screen
    really got, and why it is off when the card has no room; with 0.25 it
    shows what the setting asks for.
  - **Interpolation**, live: `Off`, or `On` -- the models' animation
    frames blended (`r_interpolations`); `On (card)` while the Radeon
    blends them (RadeonGL 0.61, smooth models on). It costs about 4 %, so
    it is off by default (1.10).
  - **Fog**, live: `Off` or `On` (`gl_fog`, saved; off by default): far
    rooms fade into haze. The card effects stay on the Radeon under fog
    (1.10).
- **Options > Sound Options:** Paula or AHI and the rate, restarted live.
  **Mouse Look** and **Mouse Speed** (down to 0.5) on the Options page; the
  Mouse Look box shows a `+mlook` too.
- **32-bit screens:** `-bpp 32`, or "32 bit" in the start window. The
  picture keeps 8 bits per colour instead of 5/6/5: smoother dark shading
  and blends, no 16-bit dithering. The textures stay as they are; it costs
  about 1% and twice the card memory for the screen.
- **8-bit textures** (1.7): `-rgba8` keeps 8 bits a component in the
  textures too (16 by default): smoother colour gradients, twice the
  texture memory. It asks RadeonGL for a 32 MB texture heap, which
  RadeonGL 0.20 grants where the card has room (demo1 then uses 18 MB);
  with an older RadeonGL big maps lose textures. Off by default; it costs
  up to 0.7 % (demo1 at 1920 x 1080).
- **Frame rate** (1.7): `drawfps 1` shows it in the top right corner.
- **The HUD in one row** (1.8): at Screen size one step below the
  largest (`viewsize 110`), where the screen's 2D is at least 640 wide
  (640 x 480 and up), the weapons and ammo row sits beside the status row
  instead of above it -- more of the picture, the same information; in
  deathmatch the small scoreboard joins them where there is room
  (`sbar_onerow 0`: the stock status row alone).
- **The face cull** (1.9, by Dimitris "midwan" Panokostas): world faces
  and water fragments wholly off the view's sides are no longer queued
  and drawn -- demo1 takes 7.3% less time, with the same picture
  (`-nofacecull` draws them as before, for comparison).
- **Less memory at the start** (1.9): the lightmaps are allocated for the
  format the run uses, not for the largest; the program's own block
  shrank from 15 to 6.7 MB.
- Menus, console and status bar are scaled by whole steps at high
  resolutions, so the 8-pixel font stays sharp and readable.
- The Amiga key, the mouse wheel and Amiga-V (paste into the console) work.

**Fixes**

- **A map's fog colour** (1.10): a fog message from a map or mod
  (`svc_fog`) put its blue into the fog density; fog now gets all three
  colours.
- **No more slowdown under water with a dynamic light** (1.9.1, reported by
  a tester: demo2 slowed down in the fight under water). A surface seen
  under water had its lightmap rebuilt and sent right before it was drawn;
  when a light (a rocket, a muzzle flash) touched a lightmap page that
  several such surfaces share, the Radeon had to finish drawing before
  each further change, and every surface after the first waited. Now they
  are drawn after the world's batches, each page sent once: demo2 at
  640 x 480 went from 29.0 to 30.8 fps, and the library's waits for the
  card in that demo from 1,497 to none.
- **Textures under water again** (1.3). Seen from under water, walls and
  floors were flat colour and stray polygons, where other GLQuakes show
  them textured. A fault in the compiler's own optimiser (bebbo's GCC 6.5,
  the "bbb" pass) made the three loops that warp those vertices read each
  vertex 4 bytes off, in every release up to 1.2. The loops now compute in
  single precision, which the faulty step leaves alone, and 1.3 is built
  with a compiler that has bebbo's fix (`FINDINGS.md`). demo2 at
  1280 x 720 is 15% faster for it: the stray polygons cost fill rate.

- **The left button of a mouse in the mouse port no longer breaks after
  GLQuake** (1.2, reported by midwan): GLQuake set the port to lowlevel's
  auto-sensing and read it every frame. It now leaves port 0 alone unless a
  joystick is found there, and sets it back to a mouse when it quits.

- **No more guru BF00 0002 or frozen water on a 68060.** The Paula sound
  interrupt used the FPU. On a 68060 that collided with the 68060.library's
  emulation of the FSIN/FCOS instructions (guru `BF00 0002`), and since it
  never restored the FPU status, it could also make the main program take a
  wrong turn and freeze in a water surface. The interrupt now works in
  integers only.
- **No more bright pixels at polygon seams.** `gl_keeptjunctions` is 1 by
  default: the level loader keeps the edge points that close the gaps
  between neighbouring polygons.
- **Mouse look follows the mouse.** The input handler kept only the last
  mouse event of a frame and lost the others, so turning speed depended on
  the frame rate. It now adds up every movement. (Mouse look may feel faster
  at your old `sensitivity`.)
- **Options menu:** no empty row at the bottom, and "Lookstrafe" can be
  reached again.
- **Dynamic lights** no longer light walls through other walls (stale light
  bits of earlier frames).
- **Two crashes in the QuakeC value printer** (a field value without a
  field; the savegame writer uses it) are gone.
- **68040: the underwater warp no longer uses libnix's `sin()`** (1.1). On
  FS-UAE's 68040 with AmigaOS 3.2's `mathieeedoubtrans.library` 47.2 that
  returned wrong values for large angles, and the warp's angles grow with
  the time played. Not checked on a real 68040.

**Speed** (measured on a 68060/50, see the table below)

- **Real play about 15% faster** (1.2): the server's questions to the map
  (what is at this point, does this move hit a wall) answered from exact
  caches and from a compact copy of the map's tree; the light walks on it
  too. A played benchmark of E1M1 (`-playbench`, below) went from 42.6 to
  49.0 frames a second, with the same game to the last bit.

- A build for the 68060 and one for the 68040, each with only instructions
  its CPU has in hardware: no `FSINCOS` (emulated on both), and the 68040
  build without `FINTRZ` (emulated there).
- The world is drawn from one vertex array built at level load, in chunks
  of one texture and lightmap page. With RadeonGL 0.7 the library keeps
  these in video memory and draws whole chunks; the card culls what is
  hidden. Other libraries get the classic batches.
- 8-bit lightmaps by default (id's own default): finer light steps and half
  the data to upload. `-lm_4444` gives the old 16-bit ones.
- Underwater surfaces (1.1): their wobble takes three sines a vertex every
  frame, now GLQuake's own instead of calls into
  `mathieeedoubtrans.library`: demo2 +17% against 1.0.
- The world walk: frustum clip flags, an inline frustum test, no recursion.
- Alias models: one colour per normal instead of per vertex; the light
  under a model that does not move is not traced again every frame.
- Dynamic lights in integer arithmetic, only inside the light's square.
- 2D text: one draw per line instead of one per character.
- Sound: the mixing loop through pointers, four samples a pass on the 68060.

## Requirements

- AmigaOS 3.1 or newer (tested on 3.2); the start window QuakeLauncher
  needs 3.2.
- A 68060 (`GLQuake`) or a 68040 (`GLQuake040`, also runs on a 68060), with
  FPU. Each build refuses a CPU it is not made for; `-anycpu` overrides.
- A `minigl.library` 29.1 for your graphics hardware.
  For RadeonGL's faster world drawing: RadeonGL 0.7 or later; for vertical
  sync and every screen mode of the card: RadeonGL 0.8; for ScrollVPort
  without tearing: RadeonGL 0.15; for Texture filter's Sharp and Bilinear
  to look as named: RadeonGL 0.18; for Anisotropy without its 3 % and for
  `-rgba8`'s texture memory: RadeonGL 0.20; for Supersampling: RadeonGL
  0.25 (0.26 for the Video Options page to show what the screen got).
  RadeonGL 0.28 is recommended: GLQuake keeps the card while its screen is
  in front (a notification or another program's window can no longer take
  it), and when textures did not fit into the card's memory a requester
  says so at the end. For the card effects (the underwater warp, water,
  interpolation on the Radeon): RadeonGL 0.61, with its
  `r200shaders.library`; under fog also the drawer `fogvp`.
- The Quake data: the `id1` drawer with `pak0.pak` (shareware) and, for the
  full game, `pak1.pak`. They are not part of this package.

## Installing and starting it

Double-click `Install` in the package: the Installer asks for the drawer
that holds Quake's data drawer `id1` and copies the build for your
processor (`GLQuake` on a 68060, `GLQuake040` on a 68040), the start window
`QuakeLauncher`, the start script `PlayQuake`, the drawer `fogvp` (the
card effects' programs for fog) and this ReadMe (as `GLQuakeR200.ReadMe`)
there. A GLQuake already in that drawer that is not
this edition (Aminet's, for example) is kept as `GLQuake.old`. After a
processor upgrade, install again.

Then double-click `QuakeLauncher`, set the options and click Play. From a
Shell, `PlayQuake` starts the installed build with RadeonGL's command check
off; anything after its name goes to GLQuake.

By hand: copy the build for your processor, `QuakeLauncher`, `PlayQuake`
and the drawer `fogvp` from the package's `Files` drawer beside `id1`. From a Shell,
in that drawer: `GLQuake` (or `GLQuake040`) with Quake's usual options, for
example `-width 640 -height 480`.

GLQuake makes its own stack; no `Stack` command is needed. The
`minigl.library` comes separately: RadeonGL (`driver/video/RadeonGL`) for
R200 Radeons.

## Options

New or changed against the Aminet release:

| Option | What |
|---|---|
| `-anycpu` | start a build on a CPU it is not made for |
| `-bpp 32` | a 32-bit screen (16 is the default; RadeonGL falls back to 16 where a size has no 32-bit mode) |
| `gl_videosync 0` / `1` | vertical sync off / on (saved as `vid_vsync`, on by default; RadeonGL 0.8) |
| `vid_sync 0` / `1` / `2` / `3` / `4` | Display sync: off / vsync (the default) / ScrollVPort / ChangeScreenBuffer / ChangeScreenBuffer without the DispMessage wait, unsafe (saved as `vid_vsync` and `vid_flipmode`; live with RadeonGL 0.12; `-buf 2`/`-buf 3` still wins) |
| `drawfps 1` / `2` | the frame rate in the top right corner, counted over each second (saved; Video Options > Frame rate switches 0 and 1); 2 also prints it to the console |
| `gl_texturemode <mode>` | the texture filter, any of GL's six (Video Options offers three; saved in config.cfg); without a mode it names the running one |
| `gl_anisotropy 1` / `2` / `4` / `8` / `16` | anisotropic filtering: sharper floors and walls seen at a slant (Video Options > Anisotropy; 1 is off, the default; live; saved in config.cfg; needs a minigl.library with GL_EXT_texture_filter_anisotropic, RadeonGL 0.17 or later; the R200 blends no mip levels under anisotropy, so with Trilinear the mip bands come back. Speed: with RadeonGL 0.20 under 1 % even at 1920 x 1080, 16x no more than 8x; with 0.19 about 3 % (the library's route, not the card)) |
| `vid_supersample -1` / `0` / `2` / `4` | Video Options > Supersampling: -1 leaves RadeonGL's own `RadeonGLSupersample` alone (the default), 0 off, 2 twice as tall (RadeonGL's `1x2`), 4 twice as wide and tall (`2x2`); set before the screen opens, so from the console it applies from the next start; the menu switches it live (saved; RadeonGL 0.25 and later) |
| `sbar_onerow 1` / `0` | at Screen size one step below the largest (`viewsize 110`), the weapons and ammo row beside the status row in one row, where the screen's 2D is at least 640 wide (640 x 480 and up, 1280 x 720, 1920 x 1080); in deathmatch the small scoreboard to their right when there is room; 0 is the stock 110: the status row alone (1 is the default; saved) |
| `sbar_cache 1` / `0` | the status bar drawn from its two texture pages and rebuilt only when it changes (1, the default), or picture by picture as before (0, for comparisons); `-nosbarcache` starts with 0, `-nosbarstatic` leaves RadeonGL's static arrays out of it (1.11) |
| `menu_video` | opens the Video Modes page (for a key binding) |
| `gl_shaders 0` / `1` | the card effects off / on (1.10; on by default where RadeonGL 0.61's `r200shaders.library` opens; `-noshaders` does not open it at all) |
| `gl_sh_underwater`, `gl_sh_turb`, `gl_sh_lerp` `0` / `1` | each card effect on its own: the underwater warp, water/lava/slime/teleporters, model interpolation (all 1, saved) |
| `gl_sh_turbsize N` | the water mesh while the card warps it (256; read at map load; the 68k keeps 1024) |
| `gl_sh_lerpbatch 0` / `1` | the blending program kept on from one interpolated model to the next (1) or switched off after each (0, for comparisons) |
| `gl_fog 0` / `1` | fog off / on (Video Options > Fog; saved; off by default; the card effects stay on the Radeon under fog where `fogvp` is installed) |
| `-playbench N` | plays E1M1 from `id1/playbench.txt` (frame, command lines) with a fixed frame time, times N frames, prints the speed and a checksum of the game, and quits (with `+host_framerate 0.03 +map e1m1`) |
| `-lm_4444` | the old 16-bit lightmaps (8-bit is the default now; `-litfiles` still uses 16 bit) |
| `-rgba8` | textures with 8 bits a component (16 is the default): smoother gradients, twice the texture memory and upload time; asks RadeonGL for a 32 MB texture heap (RadeonGL 0.20 or later; with 0.19 the 16 MB heap is too small and big maps lose textures); not with an 8-bit paletted texture path |
| `gl_keeptjunctions 0` | the old behaviour: fewer vertices, cracks at seams |
| `-timedemoquit` | quit after `timedemo` (for benchmarks) |
| `-noworldva` | no static world array: the classic batches |
| `-noworldvahint`, `-noworldvawhole` | with RadeonGL: without its address keys / without whole chunks |
| `-worldva`, `-worldvafull` | the static world array without RadeonGL's extension (slower; for tests) |
| `-worldvacheck` | compares every drawn world polygon with its source (tests) |
| `-nostringn`, `-noinlinebops`, `-recursivewalk` | the old ways of text, frustum test and world walk (comparisons) |
| `-nofacecull` | no face cull: world faces and water fragments wholly off the view's sides are queued and drawn as before (a comparison; the cull is about 7 % faster in demo1 with the same picture) |

## Speed

GLQuake's `timedemo`, all frames, no sound, on an A4000D: 68060 at 50 MHz
(CyberStorm MK II), Mediator, Radeon 9200, AmigaOS 3.2, Picasso96 3.6,
RadeonGL with its command check off (`RadeonGLCheck=0`). Frames a second:

| Demo | Screen | Aminet source (68060 build), RadeonGL 0.6 | 1.1, RadeonGL 0.7 | 1.2, RadeonGL 0.8 | 1.3, RadeonGL 0.11 | 1.5, RadeonGL 0.14 | **1.9, RadeonGL 0.28** | 1.9 against the source |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| demo1 | 320 x 240 | 24.4 | 29.4 | 33.5 | 33.0 | 32.5 | **34.8** | +43% |
| demo1 | 640 x 480 | 23.7 | 28.7 | 32.5 | 32.2 | 31.8 | **33.8** | +43% |
| demo1 | 1280 x 720 | 23.3 | 28.0 | 32.9 | 31.1 | 32.0 | **34.2** | +47% |
| demo2 | 320 x 240 | 21.7 | 28.9 | 30.6 | 29.6 | 29.1 | **29.8** | +37% |
| demo2 | 1280 x 720 | 17.9 | 23.5 | 26.0 | 28.4 | 28.5 | **29.1** | +63% |
| demo3 | 320 x 240 | 21.4 | 25.6 | 28.9 | 28.6 | 28.0 | **29.3** | +37% |
| demo3 | 1280 x 720 | 19.9 | 24.0 | 27.5 | 25.4 | 26.9 | **28.0** | +41% |

Each column was measured on its own day with the RadeonGL of its time;
the 1.3 column on 9 November 2026 after a fresh boot, the 1.5 column on
14 November 2026 (the release build, two buffers, vertical sync off, no
fresh boot), the 1.9 column on 2 December 2026 after a fresh boot (the
release builds, two buffers, vertical sync off), each figure the mean of
three runs at different load addresses. Most of 1.9's gain in demo1 is the
face cull (by Dimitris "midwan" Panokostas): world faces wholly off the
view's sides are no longer drawn, which took 7.3% off demo1's time in an
interleaved A/B on one day (`-nofacecull` turns it off for comparison).
1.9 is built with GCC 6.5 corrected for two code-generation faults; built
with the old and with the corrected compiler, it ran demo1 in exactly the
same time (27.92 seconds, six load addresses taken in turn).
1.9.1 changes only how surfaces seen under water are drawn: demo2, whose
fight is under water, went from 29.0 to 30.8 fps at 640 x 480; demo1 stayed
within its noise (-0.3 % in an interleaved A/B).
1.10's card effects need RadeonGL 0.61. The underwater warp on the card
took demo2 at 640 x 480 from 31.1 to 39.5 fps (5 December 2026, RadeonGL
0.60, interleaved A/B); water on the card and the finer water mesh cost
nothing measurable; with fog and interpolation off the fog work costs
nothing (12 December 2026, RadeonGL 0.61, rotated series over six load
addresses). Interpolation blended by the card is about 1 % cheaper than
the 68k's blending; under fog 0.7 % (demo1) and 0.8 % (demo2).
1.11's status bar from a cache took demo1 at 640 x 480 from 33.7 to
34.3 fps (1.7 % less time) and demo2 from 39.4 to 40.3 fps (2.2 %); with
the cache off (`sbar_cache 0`) the new build runs at 1.10's speed
(13 December 2026, RadeonGL 0.61, rotated series over four load
addresses, eight runs each). On a PiStorm, with PiStorm3D's
`minigl.library`, it gains about as much: demo1 at 640 x 480 206 -> 211
fps, demo2 184 -> 188 fps (18 December 2026, two runs each).

**Display sync in 1.5** (demo1, RadeonGL 0.14, the same session):

| Display sync | 1280 x 720 | 1920 x 1080 (50 Hz) |
|---|---:|---:|
| off (tears) | 32.0 | 28.6 |
| ScrollVPort | 31.9 | 30.8 |
| **vsync** (the default since 1.5.1) | **29.8** | **22.7** |

Columns from different days compare only roughly: the machine itself varies by a few per cent from
one session to the next (RadeonGL 0.8 ran demo1 at 1280 x 720 at 32.9 fps
on 7 November and at 30.8 on 9 November). GLQuake also runs about 1.5%
slower on RadeonGL 0.11 than on 0.8 (interleaved on 9 November: demo1
29.03 against 29.53 seconds at 320 x 240), but not because the library
does more: profiles show the same work in the library, and an identical
routine taking twice the time at another address. The library grew from
118 to 191 KB, its hot code moved, and on the 68060's small caches
GLQuake's and the library's hot code now collide more (a change that only
moved data cost 0.8% by itself). demo3 at 1280 x 720 varied most, 40.9 to
43.9 seconds. The fair comparison of 1.2 and 1.3 is the one below.

**demo2 in 1.3** (9 November 2026). 1.2 lost the textures of the
surfaces seen under water: a compiler fault made it read their vertices 4
bytes off, so they were drawn as stray polygons, which cost most at high
resolutions. The fix against 1.2 in one series, both on RadeonGL 0.11,
vertical sync off, each the mean of three runs at different load
addresses:

| Demo | Screen | 1.2 | **1.3** | |
|---|---|---:|---:|---:|
| demo2 | 320 x 240 | 29.5 | **29.8** | +1% |
| demo2 | 1280 x 720 | 24.6 | **28.3** | +15% |

The 1.3 release build (the fixed compiler) against the build of that
series, back to back at three more load addresses: the same within 0.2%.

1.2 and 1.3 were measured with vertical sync off (`+gl_videosync 0`): a
timedemo measures speed. With it on, the default, a frame waits for the beam; in
played E1M1 at 800 x 600 that cost about 2%. Real play (the server running
too, which a timedemo skips) gained about 15% more in 1.2.

The left column is the Aminet source as RadeonGL measured it before this
edition: already built for the 68060 and with the sound interrupt fixed.
The Aminet binary itself is built for the 68020 and slower still on a
68060: a tester's 68060/75 ran it at 27 fps in demo1 at 320 x 240, and
this edition's 68060 build (1.0) at 43.0.

The 68060 sets the pace, not the Radeon: a frame at 1280 x 720 costs
little more than one at 320 x 240.

## Building

The build lives in RadeonGL's tree (it brings the minigl.library 29.1 SDK
and the AHI and CyberGraphX headers). With this repository beside it as
`../RadeonGL-GLQuake`:

```sh
gmake glquake                # dist/Quake/GLQuake     (68060), dist/Quake/QuakeLauncher
gmake glquake QCPU=040       # dist/Quake/GLQuake040  (68040)
gmake glquake-data           # the id1 data for tests (never committed)
```

Toolchain: m68k-amigaos-gcc 6.5 with libnix (`-noixemul`), GAS for the
`*_gas.s` files. The rules are in `Makefile.radeongl`.
QuakeLauncher (`launcher/quakelauncher.c`) is 68000 code in C89; it also
builds with SAS/C 6.58. `tools/make_mason_icons.py` makes the package's
Quake icons from Mason's art in `package/art/`.
`tools/scan_emul.py` lists every instruction of a binary that a 68040 or
68060 would have to emulate. `FINDINGS.md` holds the audit notes and
`PLAN.md` the work plan.

### Optional ZZ9000 AAR build

The AAR target runs GLQuake on the ZZ9000's ARM core. It builds from source
and is not part of the 68k release archives. It needs the
[AAR SDK at `21fecd397f9ba56f433085d94ce7d3a08989963c`](https://github.com/BlitterStudio/aar/tree/21fecd397f9ba56f433085d94ce7d3a08989963c)
and its A32 toolchain and position-independent newlib sysroot.

```sh
make -f Makefile.aar AAR_SDK=/path/to/aar check
```

Set `AAR_SYSROOT_A32` if it is not already set by the SDK environment.
`check` builds and validates `build/aar/glquake.elf`. On the Amiga, run
`aar-run` with that ELF from a Quake drawer containing your own `id1` game
data. Build with `AAR_LIGHTMAP_NO_GENERATE_MIPMAP=0` if the renderer does
not support `GL_GENERATE_MIPMAP` on individual textures.

Tested on an A4000/68060 with a Zorro III ZZ9000 and RasterIX: firmware
`a6570e5c9ba3`, `MINIGL.ZZM` build `35825aaa3f5b2e9cd7ad5bc18ee696bc2554e0c5`.

## History

- **1.11** (18.12.2026): the status bar drawn from a cache: its pictures
  on two texture pages, each part of the bar drawn in one go and rebuilt
  only when it changes (demo1 at 640 x 480 33.7 -> 34.3 fps, demo2 39.4
  -> 40.3 fps; `sbar_cache 0` for the old way).
- **1.10** (12.12.2026): card effects on the Radeon with RadeonGL 0.61's
  `r200shaders.library`: the underwater warp (demo2 at 640 x 480 31.1 ->
  39.5 fps), water, lava, slime and teleporters in a finer mesh, and model
  interpolation blended by the card; they stay on the card under fog (the
  drawer `fogvp`). Video Options gains Interpolation and Fog. Fix: a fog
  message's blue went into the fog density.
- **1.9.1** (5.12.2026): no more slowdown under water with a dynamic
  light: surfaces seen under water are drawn after the world's batches,
  so a lightmap page that a light changes is sent once instead of
  stalling the card before each surface (demo2 at 640 x 480 29.0 ->
  30.8 fps; demo1 unchanged within its noise, -0.3 %).
- **1.9** (2.12.2026): faster -- the face cull by Dimitris "midwan"
  Panokostas leaves out world faces and water fragments wholly off the
  view's sides (demo1 7.3% less time, the same picture; `-nofacecull`
  for comparison). The lightmaps are allocated for the run's format: 8 MB
  less memory at the start. Built with GCC 6.5 corrected for two
  code-generation faults (the same speed). On the test machine with
  RadeonGL 0.28: demo1 34.8 fps at 320 x 240, 34.2 at 1280 x 720.
- **1.8** (1.12.2026): Supersampling under Video Options (Off, 2x, 4x,
  live, saved as `vid_supersample`): RadeonGL 0.25 and later draw the
  picture at twice the size and the Radeon filters it down -- smooth
  edges at little cost; Display sync's three-buffer ways step aside while
  it is on; with RadeonGL 0.26 the page shows what the screen got, or
  why it is off. The HUD in one row at `viewsize 110` where the 2D is at
  least 640 wide (`sbar_onerow`). Speed as 1.7.1: the new code is linked
  behind the game's, which keeps its place.
- **1.7.1** (25.11.2026): Frame rate under Video Options: the frame
  counter in the top right corner switched on and off from the menu
  (live, saved as `drawfps`).
- **1.7** (25.11.2026): Anisotropy under Video Options (Off to 16x, live,
  saved as `gl_anisotropy`); `-rgba8` for textures with 8 bits a
  component (with RadeonGL 0.20's 32 MB texture heap); the frame rate
  (`drawfps`) in the top right corner.
- **1.6** (22.11.2026): Texture filter under Video Options: Sharp,
  Bilinear (the default) or Trilinear, switched at once and saved in
  config.cfg (as the `gl_texturemode` command). Sharp and Bilinear look as
  named with RadeonGL 0.18, which fixed two swapped mipmap filters.
- **1.5.1** (14.11.2026): Display sync is `vsync` by default again, also
  for a config.cfg that 1.5 saved with ScrollVPort: on a fast 68060 (60
  MHz) ScrollVPort showed torn bands, while RadeonGL's cause is
  investigated. ScrollVPort stays one choice away under Video Options.
- **1.5** (13.11.2026): Video Options rebuilt: Choose screenmode (its own
  page), Display sync (off, ScrollVPort, vsync, ChangeScreenBuffer, and
  ChangeScreenBuffer without the DispMessage wait, marked unsafe, fastest
  first: one chooser instead of two items that read as independent;
  ScrollVPort, now the fastest without tearing, by default), Screen depth;
  Display sync "off" stays off after a restart; the RadeonGL edition and
  its author on the credits page.
- **1.4** (12.11.2026): Buffering on the Video Modes page (two buffers with
  vertical sync, or three by panning or ChangeScreenBuffer; live with
  RadeonGL 0.12); the installed Quake drawer opens with its icons in one
  row, its own window, only icons shown; the package drawer shows COPYING.
- **1.3** (9.11.2026): textures under water again (a compiler fault read
  the warped vertices 4 bytes off); demo2 at 1280 x 720 15% faster.
- **1.2** (7.11.2026): the start window QuakeLauncher; the Installer puts
  in only the build for the processor; the Video Modes, Sound and Mouse
  Look pages; vertical sync, on by default; 32-bit screens; refused screen
  modes say why; the mouse port's left button after GLQuake; real play about
  15% faster.
- **1.1** (6.11.2026): underwater surfaces with GLQuake's own sine (demo2
  +17%; on a 68040 no longer through `mathieeedoubtrans.library`'s `sin()`).
- **1.0** (6.11.2026): first release.

## Made with AI

This edition was made with the help of AI. Claude, an AI model by
Anthropic, wrote most of the changes, the tests and this documentation,
working under the direction of Marcus Gerards, who made the design
decisions. Every change was measured and tested on real hardware.

## Credits

- **id Software:** Quake, and its source under the GNU GPL.
- **Frank Wille and Steffen Häuser:** the Amiga port (2000).
- **Christian Michael:** the Amiga GLQuake (2001).
- **Cowcat:** years of work on the Amiga GLQuake.
- **Surgeon, LordHavoc, johnfitz, Hedeon, MH** and the other authors whose
  improvements this source carries.
- **Dennis Boon and Steffen Häuser:** GLQuake for `minigl.library`, and
  `minigl.library` 29.1 itself.
- **Martin "Mason" Merz:** the Quake icons (the Quake drawer and
  QuakeLauncher), the Install icon (AmigaOS 3.2's installer icon) and the
  ReadMe and COPYING icons (3.2's text icon), used with his permission.
- **Dimitris "midwan" Panokostas:** the face cull (world faces and water
  fragments off the view's sides are not drawn), from his ZZ9000 AAR port.
- **Marcus Gerards:** this RadeonGL edition.

## Licence

GNU General Public License, version 2: see `COPYING`. Quake is copyright
id Software. The game data is not covered by it and is not included.
