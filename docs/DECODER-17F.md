# Decoder 17f: the paint path for G3 Macs

17f is 17e-stats plus a CPU-only "G3 mode" for Macs without AltiVec (PowerPC 750). It
uses no GPU or vendor code: no ATI overlay, OpenGL, DrawSprocket or RAVE. With G3 mode off,
17f decodes, offers pixel formats and paints exactly as 17e did. Host-proven only; nothing
here has run on a Mac yet (see NEEDS-GUEST).

## Why
Measured on the Pismo (500 MHz G3, QuickTime 6.0.3, Mac OS 9.1, 17e-stats, 640x480): decoding
takes 18-25 ms per frame and fits the 33 ms budget. Painting does not. In Millions our 32-bit
write takes 24.5 ms (about 9 painted fps). In Thousands QuickTime asks for '2vuy': our write
takes 11.8 ms, then QuickTime converts 2vuy to 16-bit outside our timers and flags catch-up
on about 60% of calls (11-16 painted fps).

## What changed
1. **G3 mode** is decided once per instance. A file named **`H264 G3 Mode`** sits next to the log
   (`share:H264 G3 Mode` in the VM, otherwise `Desktop Folder:H264 G3 Mode` on the boot volume).
   Its first character is `0` (off), `1` (on) or `2` (auto). If the file is missing, or holds
   anything else, the mode is auto: on exactly when the CPU has no AltiVec (Gestalt `'ppcf'` bit 4).
   To force the VM (a G4) into G3 behaviour, save a SimpleText file holding `1`.
2. **16-bit RGB first (G3 mode only).** 17e offered `y420, 2vuy, 32` in
   `wantedDestinationPixelTypes`. In G3 mode, when the PreDecompress destination has
   `pixelSize == 16`, 17f offers `16 (k16BE555PixelFormat), y420, 2vuy, 32`. Any other destination
   gets the 17e list unchanged, byte for byte, so 32-bit screens behave exactly as in 17e.
   How QuickTime chooses (from our measurements): the ICM walks our list, and the codec paints
   whatever destination it is handed (BlitPicture dispatches on the destination, not on the
   list). In Millions, QuickTime took 32-bit RGB although y420 and 2vuy came first, so an entry
   that *is* the destination's own format wins. In Thousands nothing matched, so it took the
   first entry it could convert (2vuy). With 16 first, 16 is both the first entry and the
   destination's own format.
3. **`CopyPlanarYUVToRGB16G3`**, the new 16-bit writer, is used for every 16-bit RGB
   destination (`kH264RGB16Fast` 1; set it to 0 to use the v14 writer). It is bit-exact with the
   v14 `CopyPlanarYUVToRGB16`, which stays in the file as its reference. The reference had no flaw.
   (An odd crop *left* would give the second pixel of each pair the wrong chroma column. H.264
   4:2:0 crop offsets are always even, so this never happens. The new writer copies the same
   indexing anyway, so the two stay bit-exact.) How it differs:
   - It does two picture rows per pass, so each Cb/Cr pair is converted once for four pixels.
   - It stores two pixels per 32-bit `stw`.
   - Each component is one `lhz` from a pre-shifted 5-5-5 table (`gR555/gG555/gB555`, 3 x 2 KB,
     built from `gClamp`). The byte offset is `(v >> 7) & ~1`, which equals `(v >> 8) * 2` for
     every value of v.
   - Y uses `298*y - 4640` (one `mulli`).
   - It prefetches the next pass's Y/Cb/Cr rows with `dcbt` every 16 pixels (`H264_DCBT`:
     `__dcbt` under `__MWERKS__`, nothing on the host).
   - All tables together come to 12 KB, well inside the 750's 32 KB L1.
   - It never uses `dcbz`.
   An optional 4-pixels-per-`stfd` path (`kH264RGB16Store64`, default 0) is used only on
   8-byte-aligned addresses and is also proven bit-exact.
4. **G3 skip levels (AVCDecLib build, G3 mode only).** Level 1 = `set_skip(1,0)` (no loop
   filter on non-reference pictures), level 2 = `set_skip(2,0)` (no loop filter on any picture).
   `skip_frame` is always 0. Per call:
   - cost = library decode time + the most recent paint
   - budget = `syncFrameTime` duration (33.4 ms if none)
   - OVER = cost > budget, or lateness >= 66 ms
   - UNDER = cost < 0.7 x budget and not late
   The level goes up after 8 OVER calls in a row. It goes down one level after 60 UNDER calls
   in a row. There is at most one change per 15 calls. Flap guard: a step up within 120 calls
   of a step down doubles the calls needed to step down (60, 120, ... up to 960). The 17e
   paint-skip ladder is unchanged. Its deblocking switch and the G3 level are combined in
   `H264ApplySkip` (the higher of the two wins), which makes exactly 17e's calls when G3 mode
   is off. No library change and no caller-allocated struct changed. Only the component's own
   globals grew (by 192 bytes). Not done here: B-frame decimation (L3).
5. **Version.** The banner reads `v17f`. `kH264CodecVersion` stays 0x00010011: H264Codec.h
   says registration and Media Center's gate depend on it. There is no `'vers'` resource.
   Tool fix: `tools/host/decode_run.c` did not compile for the h264bsd build in 17e
   (`gFailEvery`).

## New log lines
All 17e lines are kept. New lines:
- `G3 mode (17f): ... file says` / `CPU has AltiVec` / `ON`: the decision.
- `G3 PreDecompress: destination pixelSize / pixelFormat`, `offered ...`: what we offered and why.
- `G3 skip level UP|DOWN to N`, followed by the call, cost, budget, lateness and calls needed to
  step down.
- At close:
  - `STATS output format: 2vuy|16-bit RGB|32-bit RGB|y420`: the last destination painted.
  - `STATS blits (all formats)`.
  - `STATS painted fps x100 (blits / wall seconds)`: **the number that matters**. It counts
    painted frames, from the first to the last picture, pauses included. `playback run fps`
    counts decoded pictures, painted or not.
  - `STATS avg/max us between calls`: QuickTime's own time between our return and the next
    call (gaps of 0.5 s or more are left out). In Thousands, this is where QuickTime's
    2vuy-to-16 conversion shows up.
  - `G3 ...`: the mode, the level at close and the highest level, ups, downs, backoffs, calls
    at each level, and pictures decoded at level 1 or 2.

## Proof (host)
- `tools/rgb16_test/run.sh` extracts both writers verbatim and compares them: x86, x86 under
  ASan/UBSan, and 32-bit big-endian PowerPC `-mcpu=750` under `qemu-ppc -cpu 750`, with store64
  both off and on. It covers 22 sizes (1x1 ... 720x480, 640x360, 1280x720), each with 5 fills
  (random, 0, 255, 16/235 and 16/240, edge values) and 3 placements; 600 random geometries
  including odd crops, clips, origins and padded rowBytes; and every (Y,Cb,Cr) triple. Result:
  1161 cases, 0 mismatches, all legs.
- `tools/host/run_all.sh` and `tools/host/stage5/run_suite.sh` give the same output as 17e,
  except `file-calls` (3 -> 8: reading the mode file) and `peak` (+192 bytes of globals).
- 17e and 17f with G3 off give identical pictures, index, destination bytes and summaries in
  60 of 60 simulated-clock runs (2 clips x 10 load cases x 3 formats, rgb16 included).
- `tools/host/g3_suite.sh` checks the mode decision table, the offered lists, and 28 runs of the
  skip ladder: all deterministic, and G3 at level 0 gives the same pictures as G3 off.
  The flap case (`40 2 --sim-skipcost 0.5`, P clip) gives this schedule:
  `14:1 29:2 | 102:1 117:2 | 242:1 257:2 | 502:1 517:2` (interleaved entries are the 17e
  deblocking ladder). The steps down come 60, 120 and 240 calls apart, the same on x86 and
  on big-endian qemu-ppc.

## Converter cost estimate (PowerPC 750)
These counts come from gcc 13 `-O2 -mcpu=750`; CodeWarrior's code may differ.
- v14 writer: 56 instructions per 2 pixels (28 per pixel), of which 17 are loads/stores.
- G3 writer: 98 instructions per 4 pixels (24.5 per pixel), of which 24 are loads/stores
  (6 per pixel instead of 8.5).
- gcc emits `add`+`lhz` where `lhzx` would do. With `lhzx` the G3 loop would be about 86
  instructions (21.5 per pixel).
- On a 2-issue 750: roughly 14 vs 11-12 cycles per pixel, so about 8.6 vs 7 ms of compute at
  640x480 / 500 MHz. The real gain in Thousands is skipping QuickTime's 2vuy -> 16 pass and
  writing 614 KB instead of 1.2 MB per frame. The cost of memory traffic is NEEDS-GUEST.

## NEEDS-GUEST (only the Pismo / VM can settle)
1. Does PreDecompress see the 16-bit screen (`pixelSize 16`) in Thousands? If it sees an
   offscreen buffer or 0, 17f offers the 17e list and QuickTime keeps taking 2vuy. The log
   shows it in `G3 PreDecompress: destination pixelSize`.
2. Does QuickTime then pick 16? It could still pick 2vuy if it needs a transfer it cannot
   build for 16. Check `STATS output format` and `blits to 16-bit RGB`.
3. Real cost: `avg us in blit` for RGB16 vs 11.8 ms for 2vuy; `avg us between calls` (should
   drop without QuickTime's conversion); `painted fps x100`; catch-up count.
4. `dcbt` benefit; whether misaligned 32-bit stores (odd destination x, also done by v14) are
   slow on VRAM; `kH264RGB16Store64` on VRAM.
5. Skip levels on real decode times: how much L1/L2 actually save on the 750, and whether
   the picture loss at L2 is acceptable.
6. CodeWarrior: `__dcbt` intrinsic and the inner-loop code generation (the `mulli`, `lhzx`).
7. VM with an `H264 G3 Mode` file holding `1`: the mode is forced on, and the log shows the list.

## 17f2 fix round (an independent review applied; the banner still says v17f, version 0x00010011)
- **Install note: remove 17e from Extensions before installing 17f/17f2.** The version number is
  the same (0x00010011); the first file loaded wins silently (H264Startup.c), and Media Center
  cannot tell 17e from 17f.
- M1: `CopyPlanarYUVToRGB16G3` never stores a 32-bit word at a non-4-aligned address. A row whose
  address is 2 mod 4 gets a 16-bit store for its first pixel, then pairs (x, x+1) with x odd (each
  pair straddles two chroma columns: chroma is indexed (left>>1) + (x>>1), as in the v14 reference),
  then a 16-bit store for a last single pixel (`H264Row16Mis`). Two-row passes run only when both
  rows are 4-aligned. The `stfd` path (default off) still runs only at 8-aligned addresses.
  `rgb16_test` now runs with the alignment sanitizer ON for the new writer; the v14 reference is
  its own translation unit (`rgb16_ref.c`) without alignment checking.
- M2: a jump seen by `H264AvJump` (seek, loop, scrub) resets the G3 ladder: streaks and cooldown to
  0, the next step up is not judged a flap, level 0 (set_skip re-applied), `g3DownNeed` is kept.
  Log: "G3 seek: ladder reset to level 0"; stats: "G3 ladder resets at seeks".
- L1: 16-bit RGB is offered first only for pixelSize 16 and pixel format 0 or 16 (as BlitPicture).
- L2: the new writer is used only when G3 mode is on; G3 off calls the v14 writer, as 17e.
- L3: painted fps x100 = blits * 10000 / centiseconds via a double (no 32-bit product); wall time
  from the full 64-bit `Microseconds` value (16-bit long division, no `long long`); the gap-average
  sum is a double. NOT fixed: the "playback run" figures still use 32-bit microseconds (wrap at 71.6 min).
- L4: "H264 G3 Mode" skips a UTF-8 BOM, spaces, tabs, CR, LF; the first digit 0/1/2 decides, anything
  else is auto. The log shows the bytes read and the deciding byte.
- L5: without `set_skip` the ladder stays at level 0 and logs once "G3 ladder unavailable (no set_skip)".
- L8: with the file = 1 on an AltiVec CPU, the component's existing init path (flags argument of
  the library's `init`, `AVCDEC_FLAG_ALTIVEC`) is given no AltiVec flag, so the VM decodes like a G3.
  No new library call. Log: "G3 forced on an AltiVec CPU: library AltiVec OFF".
- L6: `set_skip(2,0)` (level 2) is host-proven only via `tools/host/g3_suite.sh` (the decode_run
  harness); `AVCDecTest` has never run it, and neither has any guest.
- L7: no code change (see the install note).
