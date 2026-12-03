# Concept: Quake's original soundtrack through MHI

2026-11-17, the user: "I want an option to play the original NIN soundtrack
of Quake through MHI. It is CDDA originally, but could be converted to mp3
or ogg -- whatever works best. We could bundle a small tool which rips the
original soundtrack from CD and encodes it."

Status: concept for review. Nothing is built.

## 1. What is there today

- **GLQuake plays CD music through the drive.** `cd_amiga.c` sends SCSI
  PLAY AUDIO commands (the TWF layer, `twfsound_cd.c`), and the drive's
  own analog output carries the sound. The device comes from
  `ENV:quake1/cd_device` and `cd_unit`. Few Amigas today have a CD drive
  with its audio cable connected, and **QuakeLauncher always passes
  `-nocdaudio`**: no one hears the soundtrack now.
- **Which track plays is the game's choice.** A map names its track
  (worldspawn `sounds`); the server sends it (`svc_cdtrack`), and the
  client calls `CDAudio_Play(track, looping)`. The console's `cd` command
  and the Options menu's "CD Music Volume" (`bgmvolume`) work the same
  way. All of it goes through seven functions (`cdaudio.h`):
  `CDAudio_Init/Play/Stop/Pause/Resume/Update/Shutdown`.
- **MHI** (MPEG Hardware Interface, Aminet `driver/audio/mhi_dev.lha`)
  is the Amiga's interface to hardware MP3 decoders: a driver library per
  card in `LIBS:MHI/` (the Prisma Megamix's is `mhiprisma.library`, ours;
  other MP3 cards have theirs, the AmiGUS's among them). The
  interface: `MHIAllocDecoder(task, signal)`, `MHIQueueBuffer`,
  `MHIGetEmpty`, `MHIPlay/Stop/Pause`, `MHIGetStatus`, `MHIQuery`,
  `MHISetParam` (volume 0..100). The decoder signals the task whenever it
  has emptied a buffer. **The card decodes: the 68k only reads the file.**
- **The Prisma can encode MP3 in hardware**: `prismadsp.library` +
  `PrismaEncode` (verified on the A4000T, 2026-10-17), about real time.
  Open there: ~1.8 s of silence at the start of each file, and MP3 was
  tested at CBR 128 kbit/s.

## 2. The format: MP3

**MP3, CBR 192 kbit/s, 44.1 kHz, joint stereo.**

- MHI is MPEG audio by definition: its capability queries cover MPEG-1/2/
  2.5, layers 1-3, VBR and joint stereo, and nothing else. **Every MHI
  card plays MP3; none is required to play Ogg.** Some VS10xx-based cards
  happen to decode Ogg Vorbis, but through MHI that is not something a
  program can ask for or rely on.
- CBR rather than VBR: MHI has a query for whether a card copes with a
  variable bit rate at all (`MHIQ_VARIABLE_BITRATE`); CBR needs no card to
  answer yes. And the file's length in time is simple to know.
- 192 kbit/s keeps the soundtrack's quiet passages clean; at that rate an
  hour of music is about 86 MB (160: 72 MB, 128: 58 MB).
- **Files: `<game>/music/trackNN.mp3`** (`id1/music/track02.mp3` and on),
  the names Quakespasm and other ports use. GLQuake looks in the game's
  own drawer first (a mission pack's `hipnotic/music`), then in `id1`.
  Anyone may put their own MP3s there; the ripping tool only fills the
  drawer.

## 3. Playback in GLQuake

A second backend behind the same seven functions, chosen at start:

| Setting `music` | Plays |
|---|---|
| `off` | nothing |
| `cd` | the CD drive's own output, as today |
| `mhi` | `<game>/music/trackNN.mp3` through the chosen MHI driver |

- **A music process of its own** owns the MHI decoder and the open file
  (the background-worker rule: what it opens, it closes). The game sends
  it four commands through a message port: play track N (looping or
  not), stop, pause, resume, plus the volume. The process waits on the
  decoder's signal, refills emptied buffers from the file, and at the
  file's end starts it again when the track loops.
- **No disk reads in the game loop**, so no hitch in a frame. Four
  buffers of 16 KB hold 2.7 s at 192 kbit/s, enough to ride over a level
  load. The process runs at the game's own priority (no raised task
  priority); MHI decodes on the card, so the 68k's cost is reading 24 KB
  a second.
- `bgmvolume` (CD Music Volume) sets `MHIP_VOLUME`.
- A missing file or no MHI driver: one console line ("music: no
  id1/music/track04.mp3"), the game plays on silently.
- Looping: an MP3 file starts and ends with the encoder's padding, so a
  loop has a short gap (some tens of ms). Gapless looping (the LAME tag's
  delay and padding) is a later refinement if it is noticeable.
- Timedemos keep `-nocdaudio` (benchmarks stay comparable).

**Settings.** QuakeLauncher's Sound page: Music `Off / CD drive /
MP3 files (MHI)`, the MHI driver (a chooser over `LIBS:MHI/#?.library`),
and a button "Rip music from CD..." (section 4). In the game, Options >
Sound Options gains the same Music row; it takes effect at once.

## 4. The ripping tool: QuakeMusic

A small program in the GLQuake package (GPL, ours), started from the
launcher's button or on its own (Workbench or Shell).

1. **Find the CD**: the device and unit as GLQuake uses them
   (`ENV:quake1/cd_device`, `cd_unit`), or chosen in its window.
2. **Read the table of contents** (SCSI READ TOC) and show the audio
   tracks with their lengths. Which game's CD it is: Quake, Scourge of
   Armagon or Dissolution of Eternity (each has its own soundtrack), so
   the files go to `id1`, `hipnotic` or `rogue/music`.
3. **Read each audio track** as raw CD audio (SCSI READ CD, 2352-byte
   sectors), straight from the drive -- no audio cable involved -- with a
   re-read when a sector comes back with an error.
4. **Encode** to MP3:
   - **the Prisma's own encoder** when a Prisma Megamix is present
     (`prismadsp.library`): about real time, the 68k free; the 1.8 s silent
     head must be trimmed first (open there);
   - **in software** otherwise: a 68k build of an MP3 encoder (shine,
     fixed point, fast; or LAME, better but slow on a 68060) -- the
     speed on the A4000D decides, measured first;
   - **WAV files** for people who would rather encode on another machine.
5. **Write `trackNN.mp3`** and tell the launcher (it fills in Music:
   MP3 files).

The window: the drive, the CD's tracks with lengths and a tick each, the
encoder and its bit rate, Start, and per-track progress with an estimate
of the time left. Cancel stops after the current sector and deletes the
half-written file.

**Time.** Reading should be the quick part (how fast the A4000D's drive
reads audio over its IDE port is measured in step 1). Encoding sets the
pace: the Prisma about one hour per hour of music; a software encoder on
a 68060 is to be measured (on a PiStorm far faster).

## 5. What is not done

- **No music is shipped.** The soundtrack belongs to id Software and its
  composer; the tool reads the user's own CD, as the installer takes the
  game data from it.
- No software MP3 playback through AHI in this step: on a 68060 it would
  take CPU from the game, which is what MHI avoids. A later option if
  people without an MHI card ask for it.

## 6. Steps

1. **Probe** (measure before building): read audio from the A4000D's CD
   drive with READ CD (does the drive and its device do it, how fast);
   play one MP3 through `mhiprisma.library` beside GLQuake (the game's fps
   with and without, the bus load).
2. **Playback**: `cd_mhi.c` and the music process, `music` setting,
   launcher and menu rows. Usable at once with MP3s the user makes
   anywhere.
3. **QuakeMusic** with WAV output and the Prisma encoder.
4. **Software encoder**, if the probe's speed allows.
5. Documentation (ReadMe, guide), Installer offers the tool after the
   game data.

## 7. Open questions (each with a recommendation)

- **Q1. MP3 at CBR 192 kbit/s?** Recommendation: yes (section 2). Ogg
  only if a later step adds a software decoder.
- **Q2. The `<game>/music/trackNN.mp3` convention?** Recommendation: yes,
  the same names as Quakespasm, so files made for other ports work.
- **Q3. QuakeMusic as its own program, started from the launcher?**
  Recommendation: yes: the launcher stays small, and the tool also works
  from a Shell.
- **Q4. Encoders: Prisma when present, a software encoder otherwise,
  WAV always?** Recommendation: yes; the software encoder chosen after the
  probe (shine if LAME is too slow on the 68060).
- **Q5. Choosing the MHI driver: a chooser over `LIBS:MHI/`, the first
  one found preselected?** Recommendation: yes, stored in the launcher's
  prefs and passed to GLQuake as `+set mhi_driver <name>`.
- **Q6. The mission packs' soundtracks too?** Recommendation: yes, same
  tool, the game chosen in its window (each CD has its own tracks).
- **Q7. Loop gaps: accept them in the first version?** Recommendation:
  yes; gapless looping later if the gap is audible.
