/* stats_test.c -- v17f2 L3: the 64-bit-safe wall time and fps helpers of H264Codec.c
   (the block between BEGIN/END stats64, extracted by stats_test.sh). Simulates runs
   past the 71.6 min wrap of a 32-bit microsecond difference and past the 4.0 h limit of blits*10000. */
#include <stdio.h>
typedef unsigned int u32;
#include "stats64.inc"
static int fails;
static void chk(const char *n, unsigned long long got, unsigned long long want)
{ if (got != want) { printf("FAIL %s: got %llu want %llu\n", n, got, want); fails++; } else printf("ok   %s = %llu\n", n, got); }
static u32 Wall(unsigned long long a, unsigned long long b, u32 d)
{ return H264WideDiff((u32)(a >> 32), (u32)a, (u32)(b >> 32), (u32)b, d); }
int main(void)
{
    unsigned long long base = 0xFFFFF00000ULL;   /* clock reading with a non-zero hi word, near a lo wrap */
    unsigned long long dur[] = { 1000000ULL, 4294967295ULL, 4294967296ULL + 5000000ULL, 72ULL*60*1000000ULL,
                                 4ULL*3600*1000000ULL + 123456789ULL, 5ULL*3600*1000000ULL, 30ULL*3600*1000000ULL };
    int i;
    for (i = 0; i < 7; i++)
    {
        char n[64];
        sprintf(n, "wall ms, dur #%d", i);      chk(n, Wall(base, base + dur[i], 1000), dur[i] / 1000);
        sprintf(n, "wall centis, dur #%d", i);  chk(n, Wall(base, base + dur[i], 10000), dur[i] / 10000);
        sprintf(n, "wall ms, lo wrap, dur #%d", i); chk(n, Wall(0xFFFFFFFFULL - 500000, 0xFFFFFFFFULL - 500000 + dur[i], 1000), dur[i] / 1000);
    }
    /* 5 h at 30 fps: 540000 blits; 429497 blits is where blits*10000UL wraps */
    chk("fps x100, 5h, 30 fps", H264Fps100(540000UL, (u32)(5ULL*3600*100)), 3000);
    chk("fps x100, 4.1h, 29.97 fps", H264Fps100(442000UL, (u32)(4.1*3600*100)), (unsigned long long)(442000.0*10000.0/(4.1*3600*100) + 0));
    chk("fps x100, 72 min, 24 fps", H264Fps100(103680UL, (u32)(72*60*100)), 2400);
    chk("fps x100, 10 s, 25 fps", H264Fps100(250UL, 1000UL), 2500);
    chk("fps x100, centis 0", H264Fps100(10UL, 0), 0);
    printf("%s\n", fails ? "STATS FAILED" : "STATS PASSED");
    return fails != 0;
}
