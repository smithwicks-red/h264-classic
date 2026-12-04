/* mp4i_fuzz ITER SEED FILE... -- host proof (b). Mutates the moovs (and whole
   files) of the test media and runs everything the importer runs on them:
   MP4I_ScanFile, MP4I_Classify, MP4I_RewriteMoov (with random allocation
   failures), and MP4I_Classify again on every rewritten moov. Build with
   -fsanitize=address,undefined; every block must be freed every iteration. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "MP4ImportCore.h"

static unsigned long gSeed;
static unsigned long Rnd(void) { gSeed = gSeed * 1103515245UL + 12345UL; return (gSeed >> 8) & 0xFFFFFFUL; }
static long gLive, gFailAt, gAllocs;
static void *A(unsigned long n, void *r) { (void)r; if (gFailAt && ++gAllocs == gFailAt) return NULL; gLive++; return malloc(n ? n : 1); }
static void F(void *p, void *r) { (void)r; if (p) { gLive--; free(p); } }
typedef struct { const unsigned char *b; unsigned long n; } Src;
static int Rd(void *ref, unsigned long off, unsigned char *buf, unsigned long n)
{ Src *s = (Src *)ref; if (off > s->n || n > s->n - off) return -1; memcpy(buf, s->b + off, n); return 0; }
static void W32(unsigned char *p, unsigned long v) { p[0]=(unsigned char)(v>>24); p[1]=(unsigned char)(v>>16); p[2]=(unsigned char)(v>>8); p[3]=(unsigned char)v; }
static unsigned long R32(const unsigned char *p) { return ((unsigned long)p[0]<<24)|((unsigned long)p[1]<<16)|((unsigned long)p[2]<<8)|p[3]; }

#define MAXF 32
static unsigned char *gFile[MAXF], *gMoov[MAXF]; static unsigned long gFileN[MAXF], gMoovN[MAXF]; static int gN;

static void Mutate(unsigned char *m, unsigned long n)
{
    int k, muts = 1 + (int)(Rnd() % 8);
    for (k = 0; k < muts && n > 8; k++)
    {
        unsigned long at = Rnd() % n, i;
        switch (Rnd() % 6)
        {
        case 0: m[at] ^= (unsigned char)(1 << (Rnd() % 8)); break;
        case 1: m[at] = (unsigned char)Rnd(); break;
        case 2: /* hit a box size field: find a printable fourcc after at */
            for (i = at; i + 4 < n; i++)
                if (i >= 4 && m[i] >= 'a' && m[i] <= 'z' && m[i+1] >= 'a' && m[i+1] <= 'z' && m[i+2] >= 'a' && m[i+3] >= '0')
                {
                    static const unsigned long v[] = { 0, 1, 7, 8, 9, 0xFFFFFFFFUL, 0x7FFFFFFFUL, 0x80000000UL };
                    unsigned long cur = R32(m + i - 4);
                    W32(m + i - 4, (Rnd() & 1) ? v[Rnd() % 8] : cur + (Rnd() % 64) - 32);
                    break;
                }
            break;
        case 3: /* a table count field */
            if (at + 4 <= n) W32(m + at, (Rnd() & 1) ? 0xFFFFFFFFUL - (Rnd() % 4) : Rnd() % 100000UL);
            break;
        case 4: if (at + 8 <= n) { memcpy(m + at + 4, "mvexavc1stscrdlytrakdrefstsdmp4aesdsavcCctts" + 4 * (Rnd() % 11), 4); } break;
        case 5: if (at + 16 <= n) { unsigned long j = Rnd() % (n - 16); memmove(m + at, m + j, 8); } break;
        }
    }
}

int main(int argc, char **argv)
{
    long iter, it, ok = 0, rejected = 0, scans = 0, leaks = 0;
    int i;
    MP4I_Mem mem; MP4I_Scan sc;
    unsigned char ali[76];
    if (argc < 4) { fprintf(stderr, "usage: %s ITER SEED FILE...\n", argv[0]); return 2; }
    iter = atol(argv[1]); gSeed = strtoul(argv[2], NULL, 10);
    memset(ali, 0x5A, sizeof ali); MP4I_AliasEntryHeader(ali, 64);
    mem.alloc = A; mem.dispose = F; mem.refCon = NULL;
    for (i = 3; i < argc && gN < MAXF; i++)
    {
        FILE *f = fopen(argv[i], "rb"); Src s; long n;
        if (!f) continue;
        fseek(f, 0, SEEK_END); n = ftell(f); rewind(f);
        gFile[gN] = malloc((size_t)n); if (fread(gFile[gN], 1, (size_t)n, f) != (size_t)n) return 2; fclose(f);
        gFileN[gN] = (unsigned long)n; s.b = gFile[gN]; s.n = (unsigned long)n;
        if (MP4I_ScanFile(Rd, &s, s.n, &sc) != MP4I_OK) { free(gFile[gN]); continue; }
        gMoovN[gN] = sc.moovSize; gMoov[gN] = malloc(sc.moovSize); memcpy(gMoov[gN], gFile[gN] + sc.moovOffset, sc.moovSize);
        gN++;
    }
    printf("seeds: %d moovs\n", gN);
    for (it = 0; it < iter; it++)
    {
        int s = (int)(Rnd() % (unsigned long)gN), kind, rc;
        unsigned long n = gMoovN[s], cut;
        unsigned char *m, *out = NULL; unsigned long outN = 0; MP4I_Stats st;
        if (it % 10 == 0)
        {   /* whole-file scan with a mutated/truncated header region */
            Src fs; unsigned long fn = gFileN[s]; unsigned char *fb = malloc(fn);
            memcpy(fb, gFile[s], fn); Mutate(fb, fn < 4096 ? fn : 4096);
            fs.b = fb; fs.n = (Rnd() & 1) ? fn : Rnd() % (fn + 1);
            (void)MP4I_ScanFile(Rd, &fs, fs.n, &sc);
            if (sc.nMoov && (sc.moovOffset > fs.n || sc.moovSize > fs.n - sc.moovOffset)) { printf("SCAN BOUND BUG it %ld\n", it); return 1; }
            free(fb); scans++;
        }
        m = malloc(n); memcpy(m, gMoov[s], n);
        Mutate(m, n);
        cut = n;
        if (Rnd() % 4 == 0) cut = 8 + Rnd() % (n - 7);          /* truncate */
        if (Rnd() % 8 != 0) W32(m, cut);                       /* usually keep the moov header consistent */
        gFailAt = (Rnd() % 5 == 0) ? 1 + (long)(Rnd() % 4) : 0; gAllocs = 0;
        rc = MP4I_Classify(m, cut, &kind);
        rc = MP4I_RewriteMoov(m, cut, ali, sizeof ali, &mem, &out, &outN, &st);
        if (rc == MP4I_OK)
        {
            if (out == NULL || outN < 8 || R32(out) != outN) { printf("OUTPUT BUG it %ld\n", it); return 1; }
            gFailAt = 0;
            (void)MP4I_Classify(out, outN, &kind);
            F(out, 0); ok++;
        }
        else { if (out != NULL) { printf("OUT ON ERROR it %ld\n", it); return 1; } rejected++; }
        if (gLive != 0) { leaks++; printf("LEAK it %ld live %ld\n", it, gLive); gLive = 0; }
        free(m);
    }
    printf("iterations %ld: rewritten %ld, rejected %ld, file scans %ld, leaks %ld\n", iter, ok, rejected, scans, leaks);
    for (i = 0; i < gN; i++) { free(gFile[i]); free(gMoov[i]); }
    return leaks != 0;
}
