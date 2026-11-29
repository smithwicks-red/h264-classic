/*
    rgb16_test.c -- v17f: the G3 16-bit writer (CopyPlanarYUVToRGB16G3) must
    produce exactly the bytes of the v14 writer (CopyPlanarYUVToRGB16), for
    every picture, size, crop, clip, origin and rowBytes. Both functions are
    extracted verbatim from H264Codec.c (extract.py), compiled here with the
    h264bsd geometry path (which carries crop offsets) and run on the same
    planes into two destinations filled with the same guard pattern; the
    WHOLE destination, guard bytes included, must match.

    Build/run: see run.sh (x86, and big-endian PowerPC under qemu-ppc).
    Usage: rgb16_test [random-cases] [exhaustive-cr-step]
*/
#define _DEFAULT_SOURCE 1
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <setjmp.h>
#include <unistd.h>
#include <sys/mman.h>

#include "rgb16_types.h"
#include "rgb16_new.inc"
/* the v14 reference lives in its own translation unit (rgb16_ref.c): it stores
   misaligned words, the new writer must not. */
extern void RefWrite(H264GlobalsPtr, const u8 *, CodecDecompressParams *);


static unsigned long gRng = 12345;
static u32 rnd(void) { gRng = gRng * 1103515245UL + 12345UL; return (u32)((gRng >> 8) & 0xFFFFFF); }

/* fill: 0 random, 1 all 0, 2 all 255, 3 video range 16/235 (Y) 16/240 (C),
   4 random from {0,1,15,16,17,128,234,235,236,239,240,241,254,255} */
static void Fill(u8 *p, long n, int mode, int chroma)
{
    static const u8 edge[] = {0,1,15,16,17,128,234,235,236,239,240,241,254,255};
    long i;
    for (i = 0; i < n; i++)
        switch (mode) {
        case 0: p[i] = (u8)rnd(); break;
        case 1: p[i] = 0; break;
        case 2: p[i] = 255; break;
        case 3: p[i] = (u8)((rnd() & 1) ? (chroma ? 240 : 235) : 16); break;
        default: p[i] = edge[rnd() % sizeof(edge)]; break;
        }
}

static long gCases, gBytes, gFails;

/* One comparison. Destination: (originY + rows) x rowBytes plus 64 guard bytes each side. */
static void RunCase(u32 mbW, u32 mbH, int crop, u32 cl, u32 cw, u32 ct, u32 ch,
                    long rectW, long rectH, long ox, long oy, long padBytes, int fill)
{
    FakeDec d; H264Globals g; CodecDecompressParams p;
    long srcW = mbW * 16, srcH = mbH * 16, ySize = srcW * srcH, rowBytes, rows, total;
    u8 *pic = (u8 *)malloc(ySize * 3 / 2 + 64), *a, *b;
    long width = crop ? cw : srcW;
    Fill(pic, ySize, fill, 0); Fill(pic + ySize, ySize / 2, fill, 1);
    d.mbW = mbW; d.mbH = mbH; d.cropFlag = crop; d.cropL = cl; d.cropW = cw; d.cropT = ct; d.cropH = ch;
    memset(&g, 0, sizeof g); g.h264 = &d;
    rowBytes = (ox + (width < rectW ? width : rectW)) * 2 + padBytes;
    if (rowBytes > 0x3FFF) rowBytes = 0x3FFF & ~1L;
    rows = oy + rectH;
    total = rows * rowBytes + 128;
    a = (u8 *)malloc(total + 8); b = (u8 *)malloc(total + 8);
    memset(a, 0xA5, total + 8); memset(b, 0xA5, total + 8);
    memset(&p, 0, sizeof(p));
    p.dstPixMap.rowBytes = (short)(rowBytes | 0x8000);   /* high bit set, as on a Mac */
    p.dstPixMap.bounds.left = 3; p.dstPixMap.bounds.top = 5;
    p.dstPixMap.bounds.right = (short)(3 + rowBytes / 2); p.dstPixMap.bounds.bottom = (short)(5 + rows);
    p.dstPixMap.pixelSize = 16; p.dstPixMap.pixelFormat = 16;
    p.dstRect.left = (short)(3 + ox); p.dstRect.top = (short)(5 + oy);
    p.dstRect.right = (short)(p.dstRect.left + rectW); p.dstRect.bottom = (short)(p.dstRect.top + rectH);
    p.dstPixMap.baseAddr = (Ptr)(a + 64);
    RefWrite(&g, pic, &p);
    p.dstPixMap.baseAddr = (Ptr)(b + 64);
    CopyPlanarYUVToRGB16G3(&g, pic, &p);
    gCases++; gBytes += total;
    if (memcmp(a, b, total + 8) != 0)
    {
        long i; for (i = 0; i < total && a[i] == b[i]; i++) ;
        if (gFails < 10)
            printf("MISMATCH mb %ux%u crop %d %u,%u %ux%u rect %ldx%ld origin %ld,%ld pad %ld fill %d: first diff at byte %ld (row %ld)\n",
                   mbW, mbH, crop, cl, ct, cw, ch, rectW, rectH, ox, oy, padBytes, fill, i - 64, (i - 64) / rowBytes);
        gFails++;
    }
    free(pic); free(a); free(b);
}

/* A display size W x H as H.264 codes it: macroblock-aligned, cropped at the right/bottom. */
static void Size(long W, long H, int fill)
{
    u32 mbW = (u32)((W + 15) / 16), mbH = (u32)((H + 15) / 16);
    int crop = (W != mbW * 16 || H != mbH * 16);
    RunCase(mbW, mbH, crop, 0, (u32)W, 0, (u32)H, W, H, 0, 0, 0, fill);          /* exact fit */
    RunCase(mbW, mbH, crop, 0, (u32)W, 0, (u32)H, W + 7, H + 3, 1, 1, 6, fill);  /* bigger rect, odd origin, padded rows */
    if (W > 1 && H > 1)
        RunCase(mbW, mbH, crop, 0, (u32)W, 0, (u32)H, W - 1, H - 1, 2, 3, 2, fill); /* clipped by one */
}

/* v17f2: odd origin x and rowBytes = 2 mod 4, every combination, with and without crop. */
static void Misaligned(void)
{
    static const long ws[] = {1,2,3,4,5,6,7,8,15,16,17,33,64,65,200,641};
    static const long hs[] = {1,2,3,5,16,17,34};
    long wi, hi, ox, pad, f;
    for (wi = 0; wi < (long)(sizeof(ws)/sizeof(ws[0])); wi++)
    for (hi = 0; hi < (long)(sizeof(hs)/sizeof(hs[0])); hi++)
    for (ox = 0; ox < 4; ox++)
    for (pad = 0; pad < 8; pad += 2)
    for (f = 0; f < 5; f += 4)
    {
        long W = ws[wi], H = hs[hi];
        u32 mbW = (u32)((W + 15) / 16), mbH = (u32)((H + 15) / 16);
        int crop = (W != (long)mbW * 16 || H != (long)mbH * 16);
        RunCase(mbW, mbH, crop, 0, (u32)W, 0, (u32)H, W, H, ox, ox & 1, pad, (int)f);
        RunCase(mbW, mbH, crop, 0, (u32)W, 0, (u32)H, W + 3, H + 1, ox, 1 + (ox & 1), pad, (int)f);
        if (mbW * 16 > (u32)W + 1)   /* crop left 1 and 2 (2: what H.264 can code; 1: reference parity) */
        {
            RunCase(mbW, mbH, 1, 1, (u32)W, 0, (u32)H, W, H, ox, 0, pad, (int)f);
            RunCase(mbW, mbH, 1, 2, (u32)W, 0, (u32)H, W, H, ox, 1, pad, (int)f);
        }
    }
    printf("misaligned (odd origin x, rowBytes 2 mod 4, crop lefts): cases %ld fails %ld\n", gCases, gFails);
}

/* Every (Y, Cb, Cr): one 512x512 picture per Cr value (step crStep). */
static void Exhaustive(int crStep)
{
    FakeDec d; H264Globals g; CodecDecompressParams p;
    long W = 512, H = 512, ySize = W * H, x, y, cr;
    u8 *pic = (u8 *)malloc(ySize * 3 / 2), *a = (u8 *)malloc(W * H * 2), *b = (u8 *)malloc(W * H * 2);
    d.mbW = 32; d.mbH = 32; d.cropFlag = 0; memset(&g, 0, sizeof g); g.h264 = &d;
    for (y = 0; y < H; y++) for (x = 0; x < W; x++)
        pic[y * W + x] = (u8)((4 * (y >> 1) + 2 * (y & 1) + (x & 1)) & 255);
    for (y = 0; y < H / 2; y++) for (x = 0; x < W / 2; x++) pic[ySize + y * (W / 2) + x] = (u8)x;
    memset(&p, 0, sizeof(p));
    p.dstPixMap.rowBytes = (short)(W * 2); p.dstPixMap.pixelSize = 16; p.dstPixMap.pixelFormat = 16;
    p.dstPixMap.bounds.right = (short)W; p.dstPixMap.bounds.bottom = (short)H;
    p.dstRect = p.dstPixMap.bounds;
    for (cr = 0; cr < 256; cr += crStep)
    {
        memset(pic + ySize + ySize / 4, (int)cr, ySize / 4);
        memset(a, 0, W * H * 2); memset(b, 0xFF, W * H * 2);
        p.dstPixMap.baseAddr = (Ptr)a; RefWrite(&g, pic, &p);
        p.dstPixMap.baseAddr = (Ptr)b; CopyPlanarYUVToRGB16G3(&g, pic, &p);
        gCases++; gBytes += W * H * 2;
        if (memcmp(a, b, W * H * 2) != 0) { if (gFails < 10) printf("MISMATCH exhaustive Cr %ld\n", cr); gFails++; }
    }
    free(pic); free(a); free(b);
}


/* ---- v17g: crash hunt. The destination sits flush against PROT_NONE pages (end of the last
   row at a page boundary; second placement: start of the first row right after a guard page).
   Any write past the buffer faults; bytes in the buffer outside the movie rect must keep the
   0xA5 pattern; inside the rect the G3 writer must equal the v14 reference. ---- */
static sigjmp_buf gJmp;
static void OnSegv(int sig) { (void)sig; siglongjmp(gJmp, 1); }
typedef void (*WriterFn)(H264GlobalsPtr, const u8 *, CodecDecompressParams *);
static void WRef(H264GlobalsPtr g, const u8 *p, CodecDecompressParams *c) { RefWrite(g, p, c); }
static void WG3(H264GlobalsPtr g, const u8 *p, CodecDecompressParams *c) { CopyPlanarYUVToRGB16G3(g, p, c); }
static long gGuardCases;

/* rowBytes/rows: the pixmap; ox,oy,rectW,rectH: the movie rect inside it; bW,bH: the pixmap
   bounds QuickTime states (normally = rowBytes/2, rows); expectClamp: rect larger than bounds. */
static void Guard(const char *name, WriterFn w, int isG3, u32 mbW, u32 mbH, int crop, u32 cl, u32 cw, u32 ct, u32 ch,
                  long rowBytes, long rows, long ox, long oy, long rectW, long rectH, long bW, long bH,
                  int fill, int expectClamp, int tail)
{
    FakeDec d; H264Globals g; CodecDecompressParams p;
    long srcW = mbW * 16, srcH = mbH * 16, ySize = srcW * srcH, total = rows * rowBytes;
    long pg = sysconf(_SC_PAGESIZE), span = (total + pg - 1) / pg * pg, r, x, dW, dH, bad = 0;
    u8 *pic = (u8 *)malloc(ySize * 3 / 2 + 64), *map, *dst, *refd;
    struct sigaction sa, old;
    int faulted = 0;

    Fill(pic, ySize, fill, 0); Fill(pic + ySize, ySize / 2, fill, 1);
    memset(&d, 0, sizeof d); d.mbW = mbW; d.mbH = mbH; d.cropFlag = crop; d.cropL = cl; d.cropW = cw; d.cropT = ct; d.cropH = ch;
    memset(&g, 0, sizeof g); g.h264 = &d;
    map = (u8 *)mmap(NULL, (size_t)(span + 2 * pg), PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (map == (u8 *)MAP_FAILED) { printf("mmap failed\n"); gFails++; return; }
    mprotect(map, (size_t)pg, PROT_NONE); mprotect(map + pg + span, (size_t)pg, PROT_NONE);
    dst = tail ? map + pg + span - total : map + pg;
    memset(dst, 0xA5, (size_t)total);
    refd = (u8 *)malloc((size_t)total + 8); memset(refd, 0xA5, (size_t)total);
    memset(&p, 0, sizeof p);
    p.dstPixMap.rowBytes = (short)(rowBytes | 0x8000); p.dstPixMap.pixelSize = 16; p.dstPixMap.pixelFormat = 16;
    p.dstPixMap.bounds.left = 0; p.dstPixMap.bounds.top = 0; p.dstPixMap.bounds.right = (short)bW; p.dstPixMap.bounds.bottom = (short)bH;
    p.dstRect.left = (short)ox; p.dstRect.top = (short)oy; p.dstRect.right = (short)(ox + rectW); p.dstRect.bottom = (short)(oy + rectH);
    dW = crop ? (long)cw : srcW; dH = crop ? (long)ch : srcH;
    if (dW > rectW) dW = rectW;
    if (dH > rectH) dH = rectH;
    if (dW > bW - ox) dW = bW - ox;
    if (dH > bH - oy) dH = bH - oy;
    if (dW > rowBytes / 2 - ox) dW = rowBytes / 2 - ox;
    memset(&sa, 0, sizeof sa); sa.sa_handler = OnSegv; sigemptyset(&sa.sa_mask); sigaction(SIGSEGV, &sa, &old); sigaction(SIGBUS, &sa, NULL);
    if (sigsetjmp(gJmp, 1) == 0)
    {
        p.dstPixMap.baseAddr = (Ptr)dst; w(&g, pic, &p);
    }
    else faulted = 1;
    sigaction(SIGSEGV, &old, NULL);
    gGuardCases++; gCases++;
    if (faulted) { printf("GUARD FAULT %s: write outside the buffer (tail %d)\n", name, tail); bad = 1; }
    else
    {
        if (!expectClamp)
        {
            p.dstPixMap.baseAddr = (Ptr)refd; WRef(&g, pic, &p);
        }
        for (r = 0; r < rows && !bad; r++)
            for (x = 0; x < rowBytes; x++)
            {
                int in = (r >= oy && r < oy + dH && x >= 2 * ox && x < 2 * (ox + dW));
                if (!in && dst[r * rowBytes + x] != 0xA5) { printf("GUARD STRAY %s: byte outside the rect written at row %ld col %ld (tail %d)\n", name, r, x, tail); bad = 1; break; }
                if (in && !expectClamp && dst[r * rowBytes + x] != refd[r * rowBytes + x]) { printf("GUARD DIFF %s: row %ld col %ld (tail %d)\n", name, r, x, tail); bad = 1; break; }
            }
        if (isG3 && !expectClamp && g.g3Clamped != 0) { printf("GUARD SPURIOUS CLAMP %s\n", name); bad = 1; }
        if (isG3 && expectClamp && g.g3Clamped == 0) { printf("GUARD NO CLAMP %s\n", name); bad = 1; }
    }
    if (bad) gFails++;
    munmap(map, (size_t)(span + 2 * pg)); free(pic); free(refd);
}

static void GuardTests(void)
{
    static const long oxs[] = { 0, 1, 2, 3, 383, 384 };
    long wi, t, f, k;
    long before = gGuardCases;
    for (wi = 0; wi < 2; wi++)
    for (t = 0; t < 2; t++)
    for (f = 0; f < 5; f += 4)
    {
        WriterFn w = wi ? WG3 : WRef; int g3 = (int)wi;
        /* 1. destination exactly the movie: coded 640x368, displayed 640x360; crop bottom 8, top 8,
              left 2 + right (coded 656 wide), and no crop at all (coded 640x368 into 640x368) */
        Guard("640x360 exact crop-bottom", w, g3, 40, 23, 1, 0, 640, 0, 360, 1280, 360, 0, 0, 640, 360, 640, 360, (int)f, 0, (int)t);
        Guard("640x360 exact crop-top",    w, g3, 40, 23, 1, 0, 640, 8, 360, 1280, 360, 0, 0, 640, 360, 640, 360, (int)f, 0, (int)t);
        Guard("640x360 exact crop-top+bottom4", w, g3, 40, 23, 1, 0, 640, 4, 360, 1280, 360, 0, 0, 640, 360, 640, 360, (int)f, 0, (int)t);
        Guard("640x360 exact crop-left2",  w, g3, 41, 23, 1, 2, 640, 0, 360, 1280, 360, 0, 0, 640, 360, 640, 360, (int)f, 0, (int)t);
        Guard("640x360 exact crop-left8-right8", w, g3, 41, 23, 1, 8, 640, 8, 360, 1280, 360, 0, 0, 640, 360, 640, 360, (int)f, 0, (int)t);
        Guard("640x368 exact no crop",     w, g3, 40, 23, 0, 0, 0, 0, 0, 1280, 368, 0, 0, 640, 368, 640, 368, (int)f, 0, (int)t);
        Guard("640x360 rowBytes 1286 (2 mod 4)", w, g3, 40, 23, 1, 0, 640, 0, 360, 1286, 360, 0, 0, 640, 360, 643, 360, (int)f, 0, (int)t);
        Guard("640x360 rowBytes 1282, odd origin 1", w, g3, 40, 23, 1, 0, 640, 0, 360, 1282 + 2, 360, 1, 0, 640, 360, 641 + 1, 360, (int)f, 0, (int)t);
        /* 2. 1024x768 screen, rowBytes 2048, movie rect touching the bottom edge, odd and even x */
        for (k = 0; k < (long)(sizeof(oxs) / sizeof(oxs[0])); k++)
        {
            Guard("1024x768 screen bottom edge, crop-bottom", w, g3, 40, 23, 1, 0, 640, 0, 360, 2048, 768, oxs[k], 408, 640, 360, 1024, 768, (int)f, 0, (int)t);
            Guard("1024x768 screen bottom edge, crop-top",    w, g3, 40, 23, 1, 0, 640, 8, 360, 2048, 768, oxs[k], 408, 640, 360, 1024, 768, (int)f, 0, (int)t);
            Guard("1024x768 screen bottom edge, 368 nocrop",  w, g3, 40, 23, 0, 0, 0, 0, 0, 2048, 768, oxs[k], 400, 640, 368, 1024, 768, (int)f, 0, (int)t);
            Guard("1024x768 screen right+bottom corner",      w, g3, 40, 23, 1, 0, 640, 0, 360, 2048, 768, 1024 - 640 - (oxs[k] & 1), 768 - 360, 640, 360, 1024, 768, (int)f, 0, (int)t);
        }
    }
    /* 3. clamp (G3 writer only): QuickTime's rect larger than the pixmap bounds must never write past them */
    for (t = 0; t < 2; t++)
    {
        Guard("clamp: rect wider+taller than bounds", WG3, 1, 40, 23, 1, 0, 640, 0, 360, 1200, 340, 0, 0, 656, 376, 600, 340, 0, 1, (int)t);
        Guard("clamp: rect past right edge of 1024x768", WG3, 1, 40, 23, 1, 0, 640, 0, 360, 2048, 768, 700, 408, 640, 360, 1024, 768, 4, 1, (int)t);
        Guard("clamp: rect past bottom edge", WG3, 1, 40, 23, 1, 0, 640, 0, 360, 2048, 768, 3, 500, 640, 360, 1024, 768, 4, 1, (int)t);
        Guard("clamp: bounds wider than rowBytes", WG3, 1, 40, 23, 1, 0, 640, 0, 360, 1200, 360, 0, 0, 640, 360, 700, 360, 0, 1, (int)t);
    }
    printf("guard-page cases (both placements): cases %ld, fails so far %ld\n", gGuardCases - before, gFails);
}

int main(int argc, char **argv)
{
    static const long sizes[][2] = { {1,1},{2,2},{3,3},{1,2},{2,1},{3,1},{1,3},{5,7},{15,15},{16,16},{17,17},
        {31,33},{33,31},{63,65},{320,240},{359,239},{360,240},{361,241},{640,360},{640,480},{720,480},{1280,720} };
    long nRand = argc > 1 ? atol(argv[1]) : 400, i;
    int crStep = argc > 2 ? atoi(argv[2]) : 1, f;
    union { u32 w; u8 b[4]; } probe; probe.w = 0x01020304;
    printf("byte order: %s\n", probe.b[0] == 1 ? "big-endian" : "little-endian");
    for (i = 0; i < (long)(sizeof(sizes) / sizeof(sizes[0])); i++)
        for (f = 0; f <= 4; f++) Size(sizes[i][0], sizes[i][1], f);
    printf("named sizes x 5 fills x 3 placements: cases %ld fails %ld\n", gCases, gFails);
    for (i = 0; i < nRand; i++)
    {
        /* random geometry, including odd crop origins (not producible by H.264 4:2:0,
           but the two writers must still agree) */
        u32 mbW = 1 + rnd() % 12, mbH = 1 + rnd() % 10;
        u32 cl = rnd() % (mbW * 16), ct = rnd() % (mbH * 16);
        u32 cw = 1 + rnd() % (mbW * 16 - cl), ch = 1 + rnd() % (mbH * 16 - ct);
        int crop = (int)(rnd() % 4 != 0);
        long w = crop ? cw : mbW * 16, h = crop ? ch : mbH * 16;
        long rw = 1 + rnd() % (w + 8), rh = 1 + rnd() % (h + 8);
        RunCase(mbW, mbH, crop, cl, cw, ct, ch, rw, rh, rnd() % 9, rnd() % 5, (rnd() % 5) * 2, (int)(rnd() % 5));
    }
    printf("plus %ld random geometries: cases %ld fails %ld\n", nRand, gCases, gFails);
    Misaligned();
    GuardTests();
    if (crStep > 0) Exhaustive(crStep);
    printf("RESULT %s: cases %ld, %ld destination bytes compared, mismatches %ld\n",
           gFails ? "FAIL" : "PASS", gCases, gBytes, gFails);
    return gFails ? 1 : 0;
}
