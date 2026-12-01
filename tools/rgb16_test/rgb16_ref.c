/* rgb16_ref.c -- the v14 reference writer in its own translation unit, so the
   alignment sanitizer can be switched off for it alone: it may store misaligned words. */
#include "rgb16_types.h"
#include "rgb16_ref.inc"
void RefWrite(H264GlobalsPtr g, const u8 *yuv, CodecDecompressParams *p)
{ CopyPlanarYUVToRGB16(g, yuv, p); }
