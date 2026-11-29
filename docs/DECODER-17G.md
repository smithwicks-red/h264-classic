# Decoder 17g: ladder across catch-up jumps, 64-bit stores, B decimation, clamps

Built on 17f2. The banner reads `v17g`. **`kH264CodecVersion` is unchanged (0x00010011)**;
H264Codec.h is untouched (remove 17e/17f from Extensions before installing, as for 17f2).
Everything new except the clamps is G3 mode only. With G3 off the paint, the decode calls and the
ladder are 17f2's (host-proven identical).

## Crash hunt: verdict
- **G3 RGB16 writer overrun: NOT FOUND.** A guard-page test (destination flush against PROT_NONE
  pages, both ends; 640x360 exact from coded 640x368 with crop bottom 8 / top 8 / top+bottom /
  left 2 / left+right; 640x368 uncropped; rowBytes 1286; 1024x768 rowBytes 2048 with the movie
  rect touching the bottom edge at x = 0,1,2,3,383,384 and the bottom-right corner) shows no
  write outside the rect for the 17f2 writer and the v14 writer. Both writers use the DISPLAY
  (cropped) size, clipped to the rect QuickTime passes. They overrun only if the rect is larger
  than the pixmap bounds / rowBytes (not the 640x360 case): 17f2 faults there, 17g clamps.
- **set_skip right after reset/flush: safe, not the cause.** avcdec_set_skip only stores two
  avctx fields; avcdec_reset (avcodec_flush_buffers + parser reinit) does not touch them. Still,
  17g defers the reset's set_skip(0) to just before the next decode call (after the reset).
- **New evidence (G3 off / Millions / local file also hang): the cause is in code shared with 17e
  or in the stream, not in the G3 path.** 17g adds the same destination clamp to the 32-bit and
  2vuy writers as generic hardening. Overall verdict: PLAUSIBLE-none; cause NOT FOUND on the host.

## What changed
1. Clamp (all of RGB16-G3, 32-bit, 2vuy): width <= columns left in the row (rowBytes), <= pixmap
   bounds, <= picture; height <= bounds and picture. First clamp is logged once:
   `G3 writer CLAMPED...` / `BLIT CLAMPED to the destination (17g), clamps so far N`.
   Nothing is written if the result is empty. Stats: `G3 writer clamps to the destination`.
2. Jump classes (H264AvJump, G3 mode): **catch-up** = codecConditionCatchUpDiff on this call or
   one of the last 8 calls, or a forward jump under 3 s of movie time: the level is KEPT.
   **seek** = backward, or forward 3 s or more without flags: ladder reset to 0 (17f2).
   Log: `G3 jump class: CATCH-UP, level kept at N` (+ flag/near code: 10 = flagged, 1 = near
   forward, 11 = both; jump ms) or `G3 jump class: SEEK, level was N` then `G3 seek: ladder reset`.
   Stats: `G3 jumps classed catch-up / seek`.
3. 64-bit stores: `kH264RGB16Store64` now defaults to 1 (kill switch: build with 0). G3 writer only,
   per row pair when both rows are 8-aligned (one 32-bit pair first if both are 4 mod 8). Runtime
   kill: a letter `n` right after the digit in "H264 G3 Mode" (e.g. `1n`). Log line
   `G3 mode (17g): RGB16 64-bit stores (1 on ...)`. NEW RISK: stfd to VRAM was never run on a Mac.
   If a hang appears only with 17g, try `1n` first.
4. B decimation, levels 3 (L3a) and 4 (L3b), G3 mode only. After 8 OVER calls at L2 the ladder goes
   to L3a, then L3b (same hysteresis, flap guard and 15-call gap; L3 only if a disposable sample
   was seen). A disposable sample (every slice nal_ref_idc 0, no IDR) is not passed to the library:
   the call returns as a dropped call, no paint (QuickTime keeps the last picture). Bresenham:
   L3a drops every second disposable sample, L3b all. Never a reference sample or a 1-byte tail
   sample. Library skip stays at set_skip(2,0). Stats: `G3 calls at level 3/4`, `disposable
   samples not decoded`, `disposable samples seen`.

## Reading the log
`G3 skip level UP to 3` = L3a, `UP to 4` = L3b. `STATS painted fps x100` is still the number that
matters. A catch-up jump should no longer produce `G3 seek: ladder reset`.

## Proof (host)
Tools: tools/rgb16_test (guard cases), tools/host/g3_suite.sh (jump cases,
section 4), tools/host/g3_bdrop.sh + check_bdrop.py (L3), tools/host/decode_run.c prints L3a/L3b,
b-drops, jump classes, clamps.
