/* rgb16_types.h -- the fake QuickTime/h264bsd types both test translation units share */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned char  u8;
typedef unsigned int   u32;
typedef unsigned char  Boolean;
typedef char          *Ptr;
#define false 0
#define true  1
#define H264_BACKEND_AVCDEC 0

typedef struct { short top, left, bottom, right; } Rect;
typedef struct { Ptr baseAddr; short rowBytes; Rect bounds; short pixelSize; u32 pixelFormat; } PixMap;
typedef struct { PixMap dstPixMap; Rect dstRect; } CodecDecompressParams;
typedef struct { u32 mbW, mbH, cropFlag, cropL, cropW, cropT, cropH; } FakeDec;
typedef struct { FakeDec *h264; long g3Clamped; Boolean g3Store64Off; } H264Globals;
typedef H264Globals *H264GlobalsPtr;
#define H264_HAVE_DECODER(g) ((g)->h264 != NULL)
static u32 h264bsdPicWidth(FakeDec *d)  { return d->mbW; }
static u32 h264bsdPicHeight(FakeDec *d) { return d->mbH; }
static void h264bsdCroppingParams(FakeDec *d, u32 *f, u32 *l, u32 *w, u32 *t, u32 *h)
{ *f = d->cropFlag; *l = d->cropL; *w = d->cropW; *t = d->cropT; *h = d->cropH; }

