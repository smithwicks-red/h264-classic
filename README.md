# H.264 for Mac OS 9

A native H.264 video decoder for QuickTime 6 on classic Mac OS. Apple only
ever shipped H.264 for Mac OS X; this lets a PowerPC Mac running Mac OS 9.2.2
play H.264 movies in QuickTime Player, with AAC sound handled by QuickTime
itself.

The decoder is [h264bsd](https://github.com/oneam/h264bsd), a small portable
C decoder, wrapped as a QuickTime image decompressor component and built with
CodeWarrior Pro 8.3 under Mac OS 9. As far as we know nothing else like it
exists for Mac OS 9.

## 1.1: H.264 `.mp4` files open directly

**H264 Classic 1.1** adds a movie importer to the same `H264 Decoder` file: an H.264
`.mp4` or `.m4v` now opens and plays in QuickTime Player 6 with File > Open or a
double-click, AAC sound included, with no rewrapping. The 1.0 decoder below is unchanged.
Fragmented MP4 (DASH/CMAF) is refused. See [`docs/RELEASE_NOTES-1.1.md`](docs/RELEASE_NOTES-1.1.md)
and the design in [`docs/MP4-IMPORTER.md`](docs/MP4-IMPORTER.md). Upgrading: remove
`H264 Decoder 1.0` from Extensions, put in `H264 Decoder 1.1`, keep `AVCDecLib`.

## 1.0: one decoder for G3 and G4

**H264 Classic 1.0** plays **Baseline, Main and High profile** H.264 (8-bit 4:2:0,
progressive, B-frames, CABAC, 8x8 transform) in QuickTime 6 on Mac OS 9, on a G4 and on
a G3. Two files, both in System Folder:Extensions:

| File | What it is | Licence |
|---|---|---|
| **H264 Decoder 1.0** | The QuickTime 6 decompressor component (build 17g), version 0x00010011 (65553). | MIT (no h264bsd code; built with h264bsd's `basetype.h` typedefs, notice kept) |
| **AVCDecLib** | A separate CFM shared library ('shlb'): FFmpeg 0.8.15's H.264 decoder, cut down to H.264 only, with AltiVec code chosen at run time. Version 0x00080F02 (r2), unchanged since 17d. | LGPL 2.1 or later |

- **Remove any older `H264 Decoder ...` from Extensions first** (17d/17e/17f or v15): 1.0
  keeps the same version number, and if two are installed the first one loaded wins silently.
- **G4:** the AltiVec library and 17d's output path. A Mac mini G4 (1.25 GHz) plays High
  640x480 with B-frames at about 15.6 ms per frame, 320x240 at about 5 ms.
- **G3: G3 mode switches on by itself** (no AltiVec): 16-bit output at Thousands of colours,
  a G3-tuned colour converter, and skip levels (loop filter, then steady B-frame thinning)
  when the decoder falls behind. On a 500 MHz PowerBook G3, 320x240 plays at full or near
  full rate; 640x480 manages about 9-12 painted frames per second, limited by how fast the
  machine can write to its screen. An optional `H264 G3 Mode` file overrides it.
- **Memory:** give QuickTime Player about 32 MB for 640x480 Main/High with B-frames
  (Get Info > Memory: preferred 32768 K, minimum 16384 K; 24576 K on a Mac short of RAM).
  Too little memory makes QuickTime warn "running low on memory" and can freeze the Mac.
- B-frames on QuickTime 6, by design: plain files lose their last N pictures (N = the
  stream's reorder delay, usually 1 or 2), and files with negative `ctts` offsets play
  N frames late. [Classic Media Center](https://github.com/smithwicks-red/classic-media-center)
  rewrites such files so that neither happens. Details: [`docs/DECODER-17.md`](docs/DECODER-17.md).
- Release notes: [`docs/RELEASE_NOTES-1.0.md`](docs/RELEASE_NOTES-1.0.md). G3 mode and the
  log lines: [`docs/DECODER-17F.md`](docs/DECODER-17F.md), [`docs/DECODER-17G.md`](docs/DECODER-17G.md).
  Earlier: [17d](docs/RELEASE_NOTES-17d.md), [17c](docs/RELEASE_NOTES-17c.md).
- **Classic Media Center**, the browser that streams films from the Internet Archive, NASA,
  PeerTube and YouTube (https included, through an in-app proxy) into QuickTime Player with
  this decoder, lives in its own repository:
  [smithwicks-red/classic-media-center](https://github.com/smithwicks-red/classic-media-center).

**AVCDecLib's source.** `avcdeclib/` holds everything we wrote for the library (API,
shims, libc, scripts, configuration and our patches to FFmpeg). The 17d release assets
carry the complete corresponding source as one tarball (`b21a-avcdeclib-r2-src.tgz`:
the patched FFmpeg 0.8.15 tree, the five libgcc objects, MakePEF), with the LGPL text,
rebuild notes and how to swap in your own build; the library is unchanged in 1.0. The
FFmpeg tree itself (36 MB unpacked) is not kept in this repository.

The sections below also cover the older h264bsd decoder (v15) and its tools.

## What is in this release

| Part | Version | Status |
|---|---|---|
| **H264 Decoder 1.0** + **AVCDecLib** | 1.0 (build 17g) + r2 | The main thing: Baseline, Main and High, G3 and G4. |
| **H264 Decoder** (h264bsd, one file) | v15 | Baseline only. Kept for reference; 1.0 replaces it. |
| **mp4fixer** (application) | from the v14 kit | Converts a standard `.mp4` into a `.mov` QuickTime 6 will open, with sound. |
| **H264 Stream** (application) | 1.2 | **Experimental.** Plays an `.mp4` straight from a plain `http://` address. |

Ready-to-use binaries are in the release assets as BinHex (`.hqx`) files (no zip). Decode
them on the Mac with StuffIt Expander. 1.1 comes as `H264 Classic 1.1.image.hqx`, a Disk
Copy image with everything (both Extensions files, READ ME FIRST and the release notes),
and `H264 Decoder 1.1.hqx`, the decoder alone for people upgrading from 1.0 who already
have AVCDecLib.

## Requirements

- A **PowerPC** Mac (G3 or G4). Not 68k, not Carbon/Mac OS X.
- **Mac OS 9.2.2** (also seen working on 9.1 on a PowerBook G3).
- **QuickTime 6.0.3**, the last QuickTime for Mac OS 9. Earlier QuickTime is
  untested.
- StuffIt Expander, to decode the `.hqx` files.

## Limits

- **Profiles depend on which decoder you install.**
  - **H264 Decoder 1.0 + AVCDecLib** plays Baseline, Main and High (8-bit 4:2:0,
    progressive). **Every** film, Baseline included, is decoded by AVCDecLib: h264bsd is
    not in the component at all (it is chosen at build time, `H264_BACKEND_AVCDEC`).
    Without AVCDecLib installed, it shows a black picture with sound and logs
    "AVCDecLib not found". 10-bit, 4:2:2/4:4:4 and interlaced video are not supported.
  - **The h264bsd decoder** (`H264 Decoder`, v15 and earlier) is Baseline only: no CABAC,
    no B-frames, no 8x8 transform. It recognises Main/High files and declines them.
  - **H264 Stream 1.2** still checks for Baseline and refuses Main/High films, even with
    1.0 installed. Use [Classic Media Center](https://github.com/smithwicks-red/classic-media-center)
    for Main/High films.
- **Plain HTTP only** (H264 Stream). QuickTime 6 has no TLS, so it cannot
  fetch `https://` media. H264 Stream fetches only the movie's index over
  `http://` and lets QuickTime stream the rest; if a server redirects to
  https it stops and says "This item needs HTTPS".
- **1.1 opens standard `.mp4` files directly.** Under 1.0 they needed converting with
  mp4fixer first: QuickTime 6's MPEG-4 importer predates H.264 and throws away the part of
  the file the decoder needs (error -8971). 1.1's importer replaces it for H.264 files.
- **Speed on a G3.** On a 500 MHz PowerBook G3, 320x240 is fine; 640x480 Main/High paints
  about 9-12 frames per second (screen-write bound), with the skip levels trading
  sharpness and frames for smoothness. Prefer 320x240 to 480x360 on a G3.

## What it was tested on

- **QEMU** Mac OS 9.2.2 emulator (UTM on an Apple Silicon Mac): 1.0 (build 17g) with G3
  mode forced on and off, every picture of the kit clip bit-exact; earlier builds and
  H264 Stream 1.2 the same way, checked against FFmpeg via the host harness in `tools/host/`.
- **Mac mini G4**, Mac OS 9.2.2, QuickTime 6.0.3: the 17d release, streaming and local
  Main/High films. 1.0's G4 path is host-proven identical to it apart from statistics lines.
- **PowerBook G3 (Pismo)**, Mac OS 9.1: G3 mode and 16-bit output (build 17f), frame rates
  above, a 13-minute 640x360 Main film played to the end. Builds 17g's 64-bit stores and
  B-frame thinning have not yet run on a real G3.

## Known issues

### Fragmented `.mp4` files are refused (1.1)

With 1.1, a normal H.264 `.mp4` opens directly (the old QuickTime error -8971 is gone;
it came from Apple's MPEG-4 importer, which predates H.264 and dropped the `avcC` box).
**Fragmented MP4** (DASH segments, some web downloads) is not supported: QuickTime
reports that it could not find a movie. Rewrap it without re-encoding on any computer
with ffmpeg:

`ffmpeg -i in.mp4 -c copy -movflags +faststart out.mp4`

(or `-f mov out.mov`). Also in 1.1: local files only (use Classic Media Center for
streaming), and `.m4a` audio-only files are left to Apple's importer. With 1.0 or earlier,
`.mp4` files still need `mp4fixer` or an `ffmpeg -c copy -f mov` rewrap.

### Freezes when video plays with AAC sound (being investigated)

Reported on real hardware: some Macs freeze when a film plays with **AAC sound** together
with its video. On our PowerBook G3 (Pismo, Mac OS 9.1) the whole machine locks up (white
or frozen screen; even the programmer's switch does nothing). Testing narrowed it down:

- H.264 video with no sound: plays fine. AAC sound on its own: plays fine.
- H.264 video **with** AAC sound: hangs. MPEG-4 video (Apple's own decoder) with AAC
  sound: **also hangs**.

So it is not RAM, heat or the H.264 decoder itself (an earlier note here guessed RAM or
heat; testing ruled both out). Our working theory is that QuickTime's AAC sound
decoding, which runs at interrupt time, stalls when the processor is fully busy decoding
video. We are also checking whether QuickTime Player freezes seen on an iBook G3 and a
Mac mini G4 (both films had AAC sound) are the same problem.

This is being investigated for a future release; the fixes under consideration include
converting AAC to plain PCM sound before playback and a dedicated AAC decoder.

**If it happens to you, please report it in this repository's Issues**: which Mac, Mac OS
and QuickTime versions, RAM and QuickTime Player's memory size, colour depth, which film
(and whether it has sound), and the log files if you have them. Logs can contain your IP
address inside YouTube links: remove it before posting.

### Performance on G3 machines

On a G3 (no AltiVec), 640-wide Main/High-profile video sits right
at the edge of real time. The decoder drops frames to keep sync, so
expect some stutter. For smooth playback, use Thousands of colours
with G3 mode on, or re-encode to about 480×270 (or 512×288 Baseline).

### Other

- Lock-ups during playback: see "Freezes when video plays with AAC sound" above. If 1.0
  misbehaves on a G3 where 17f did not, put `1n` in an `H264 G3 Mode` file (turns off the
  64-bit stores) and send a report.
- v15 (h264bsd) only: after a seek that lands exactly on a key frame, the following frames
  up to the next key frame can show small decoding errors.

## How to build

Everything is built with **Metrowerks CodeWarrior Pro 8.3** under Mac OS 9
(classic PPC targets, not Carbon). The full click-by-click history,
including every dead end, is in [`docs/PORTING_NOTES.md`](docs/PORTING_NOTES.md)
and [`docs/CHANGES-v14.md`](docs/CHANGES-v14.md); each source file's header
comment also has its own build notes.

### Apple's QuickTime headers (not included)

The component needs Apple's QuickTime component headers, which are Apple's
copyright and are **not** in this repository. They come with
**Apple Universal Interfaces 3.4.x** (developed against 3.4.1), which
CodeWarrior Pro 8 installs in its `MacOS Support` folder. The files used are:

- `ImageCodec.h`, `ImageCodec.k.h`, `ImageCompression.h`
- `ComponentDispatchHelper.c`
- `Components.r`

If your CodeWarrior install lacks them, get Universal Interfaces 3.4.x or
the QuickTime 6 SDK for Mac OS from a classic Mac software archive.

### The decoder (`H264 Decoder`)

1. New **Empty Project**, PPC target. Project type **Shared Library**,
   file type `'thng'`, output file name `H264 Decoder` (not the same as the
   project's name). PPC Linker → Entry Points → **Main left empty**.
   Exports via `#pragma export` (already in `H264Codec.c`).
2. Add `codec-src/H264Codec.c`, `codec-src/avcC_parse.c`, all of
   `decoder-src/*.c`, plus `MSL_All_PPC.Lib`, `InterfaceLib` and
   `QuickTimeLib`. Access paths: `codec-src`, `decoder-src`.
3. Optimisation level 4 is what the release uses (checked bit-exact against
   level 0).
4. Make. Then, on any machine with Python 3, turn CodeWarrior's output into
   the one-file component:
   `python3 tools/kit/make_onefile.py "H264 Decoder" OUTDIR`
   (it adds the `'thng'` resource and points the code fragment at the
   dispatcher; see its header).

### H264 Decoder 1.1 (1.0 plus the `.mp4` importer)

Build the 1.0 project below, and add three more files to it: `codec-src/MP4Import.c`,
`codec-src/MP4ImportCore.c` and `codec-src/AVCReorder.c` (with `codec-src` on the access
path). `H264Codec.c` does not change. Wrap the PEF with
`H264_THNG_VERSION=0x00010011 python3 tools/kit/make_onefile.py <pef> OUTDIR "H264 Decoder 1.1"`,
which makes the importer the file's main entry and adds its three `'eat '` components.
Full steps: [`docs/MP4-IMPORTER-BUILD.md`](docs/MP4-IMPORTER-BUILD.md). Host tests:
`tools/mp4import/` (`sh make_media.sh`, then `sh run_all.sh`).

### H264 Decoder 1.0 (build 17g, AVCDecLib backend)

Same project as above, with the backend switched to AVCDecLib:

1. Put `#define H264_BACKEND_AVCDEC 1` before anything else in `H264Codec.c` (the 17c-17g
   release builds did exactly this; a prefix file works too). Leave the macro
   **undefined** for the h264bsd build: `H264Codec.h` is also read by Rez, which only
   understands `#ifdef` there, so `-DH264_BACKEND_AVCDEC=0` would select the wrong
   version number. With the macro defined, `kH264CodecVersion` is 0x00010011 and the
   timing trace is on.
2. Remove `decoder-src/*.c` from the project (17d references no h264bsd function; 17c
   still needed them). Keep `decoder-src/` on the access path for `basetype.h`, and
   `AVCDecAPI.h` too.
3. Make, then wrap the output with the version in the `'thng'` resource:
   `H264_THNG_VERSION=0x00010011 python3 tools/kit/make_onefile.py "H264 Decoder" OUTDIR "H264 Decoder 1.0"`
4. AVCDecLib is built separately with Retro68: see [`avcdeclib/README.md`](avcdeclib/README.md).

### mp4fixer

"C Console Classic" stationery (Mac OS PPC, not Carbon), remove
HelloWorld.c, add `codec-src/MP4Fix.c`; no prefix file. Details in the
file's header.

### H264 Stream 1.2

"C Console Classic" stationery (Mac OS PPC, not Carbon). Remove
HelloWorld.c and add `codec-src/H264Stream.c` and `codec-src/AVCProfile.c`
(the H.264 profile check 1.2 runs before it plays a file), plus `OpenTransportLib`,
`OpenTptInternetLib` (stub libraries), `OpenTransportAppPPC.o` and
`OpenTptInetPPC.o` (static glue). Access path: `codec-src`.
No prefix file; Require Prototypes off. `AVCProfile.c` and its tests also
build on any Unix: `sh tools/avcprofile/run_tests.sh`.

### Line endings

Sources are stored with Unix (LF) line endings. CodeWarrior 8 reads them,
but if your editor or transfer tool insists on classic Mac CR endings,
convert with `tr '\n' '\r'`.

### Host-side tools (`tools/`)

Python 3 and C tools that run on a modern machine:

- `tools/host/` builds the whole of `H264Codec.c` against a stand-in for
  the Toolbox and checks every decoded picture against FFmpeg
  (`run_all.sh MOVIE`); `g3_suite.sh`, `g3_bdrop.sh` and `stats_test.sh` prove G3 mode
  (skip levels, jump classes, B-frame thinning, statistics) against a simulated clock.
- `tools/rgb16_test/` proves the G3 colour converter bit-exact with the reference, with
  guard pages and the alignment sanitizer, on x86 and (if installed) a PowerPC 750 under
  `qemu-ppc`.
- `tools/kit/` makes the `.hqx` files and the HFS disk image (`make_kit.py`
  needs `pip install machfs`).
- `tools/h264stream_hosttest.c` runs the real `H264Stream.c` against a fake
  web server; `tools/avcprofile/` tests its profile check.
- `tools/qtify.py` does on a modern machine what mp4fixer does on the Mac.
- `tools/make_test_clip.sh` regenerates the kit's test movie (needs
  FFmpeg with libx264).

`codec-src/` also holds a few unfinished experiments that are not part of
any build yet (`GetMovie.c`, `QTProxy.c`, `OTProbe.c`, `ostls_classic_shim.h`,
the `*Probe.c` diagnostics). They are kept because the porting notes refer
to them.

## Test movie

The kit's `H264 test movie.mov` is a 30-second synthetic test pattern with a
beeping tone, generated from scratch with FFmpeg (`tools/make_test_clip.sh`).
It contains nobody's footage and is dedicated to the public domain (CC0).

## Licences

- **The port's own code** (`codec-src/`, `tools/`, `docs/`):
  MIT, see [`LICENSE`](LICENSE).
- **AVCDecLib** (the shared library built from `avcdeclib/` and FFmpeg 0.8.15): LGPL
  2.1 or later, as FFmpeg 0.8.15 configured without its GPL parts. The files in
  `avcdeclib/` that we wrote are MIT. The library contains FFmpeg's `jrevdct.c`, so:
  this software is based in part on the work of the Independent JPEG Group. It also
  contains five libgcc helpers, covered by the GCC Runtime Library Exception. It is a
  separate file that the component loads by name, so users can replace it with their
  own build. See the 17d release's `LICENCE AUDIT.md`.
- **h264bsd** (`decoder-src/`): Apache License 2.0 for the code derived from
  the Android Open Source Project, and MIT for h264bsd's own wrapper code
  (Copyright (c) 2013-2022 Sam Leitch). See
  [`decoder-src/H264BSD-LICENSE.md`](decoder-src/H264BSD-LICENSE.md) and
  [`decoder-src/LICENSE-Apache-2.0.txt`](decoder-src/LICENSE-Apache-2.0.txt).
  Files changed for this port say so in their header and mark each change
  "Mac OS 9 port".
- QuickTime, Mac OS and CodeWarrior are trademarks of their owners. No
  Apple headers or libraries are included.

## Built with AI assistance

This project was built with substantial help from an AI assistant
(Anthropic's Claude), which wrote most of the code and documentation and
ran the builds and tests in the emulator, under the direction of a human
maintainer who tested it on real hardware. The porting notes keep the
whole record, mistakes included.

## Contributing and reports

Reports from real hardware are the most useful thing you can send: which
Mac, which colour depth, and the `H264 Decoder Log` file (see `READ ME
FIRST.txt` in the kit for how to make one).
