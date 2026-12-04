/* mp4i_hosttest IN [OUT.mov]
   Runs the importer's pure core (codec-src/MP4ImportCore.c + AVCReorder.c)
   on IN exactly as MP4Import.c does, then checks the result:
     - the scan finds the moov; classification (AVC / OTHER / FRAG_AVC)
     - c1 rewrite (an 'alis' entry, flags 0, fake 64-byte alias record):
       one dref entry of 76 bytes, the new moov classifies again (parses)
     - self-reference rewrite (alis flags 1) for ffmpeg: avcC byte-identical,
       rdly N, no iods/udta/sgpd/sbgp, 'wave' iff mp4a, only avcC/rdly in avc1
     - every allocation freed
   OUT: original bytes, old moov renamed 'free', new (self-ref) moov appended. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "MP4ImportCore.h"

static long gLive;
static void *A(unsigned long n, void *r) { (void)r; gLive++; return malloc(n ? n : 1); }
static void F(void *p, void *r) { (void)r; if (p) { gLive--; free(p); } }
typedef struct { const unsigned char *b; unsigned long n; } Src;
static int Rd(void *ref, unsigned long off, unsigned char *buf, unsigned long n)
{ Src *s = (Src *)ref; if (off > s->n || n > s->n - off) return -1; memcpy(buf, s->b + off, n); return 0; }
static unsigned long R32(const unsigned char *p) { return ((unsigned long)p[0]<<24)|((unsigned long)p[1]<<16)|((unsigned long)p[2]<<8)|p[3]; }
/* naive fourcc search, returns offset of box start or -1 */
static long Find(const unsigned char *b, unsigned long n, const char *t, long from)
{ unsigned long i; for (i = (unsigned long)from + 4; i + 4 <= n; i++) if (!memcmp(b + i, t, 4)) return (long)i - 4; return -1; }
static int Has(const unsigned char *b, unsigned long n, const char *t) { return Find(b, n, t, 0) >= 0; }

int main(int argc, char **argv)
{
    FILE *f; unsigned char *b, *nm = NULL, *nm2 = NULL; unsigned long n, nl = 0, nl2 = 0;
    Src src; MP4I_Scan sc; MP4I_Mem mem; MP4I_Stats st, st2; int rc, kind = 0, k2, ok = 1;
    unsigned char self[12] = {0,0,0,12,'a','l','i','s',0,0,0,1}, ali[76];
    const unsigned char *moov;
    if (argc < 2) { fprintf(stderr, "usage: %s IN [OUT.mov]\n", argv[0]); return 2; }
    f = fopen(argv[1], "rb"); if (!f) { perror(argv[1]); return 2; }
    fseek(f, 0, SEEK_END); n = (unsigned long)ftell(f); rewind(f);
    b = malloc(n ? n : 1); if (fread(b, 1, n, f) != n) return 2; fclose(f);
    src.b = b; src.n = n;
    mem.alloc = A; mem.dispose = F; mem.refCon = NULL;
    rc = MP4I_ScanFile(Rd, &src, n, &sc);
    printf("scan %d (%s) moov@%lu size %lu ftyp %d moof %d\n", rc, MP4I_ErrorString(rc), sc.moovOffset, sc.moovSize, sc.hasFtyp, sc.hasMoof);
    if (rc != MP4I_OK) { printf("ACTION refuse-or-delegate (scan)\nRESULT PASS\n"); free(b); return 0; }
    moov = b + sc.moovOffset;
    rc = MP4I_Classify(moov, sc.moovSize, &kind);
    printf("classify %d kind %s\n", rc, kind == MP4I_KIND_AVC ? "AVC" : kind == MP4I_KIND_FRAG_AVC ? "FRAG_AVC" : "OTHER");
    if (rc != MP4I_OK || kind != MP4I_KIND_AVC) { printf("ACTION %s\nRESULT PASS\n", kind == MP4I_KIND_OTHER && rc == 0 ? "delegate" : "refuse"); free(b); return 0; }

    memset(ali, 0xAB, sizeof ali);
    MP4I_AliasEntryHeader(ali, 64);
    rc = MP4I_RewriteMoov(moov, sc.moovSize, ali, sizeof ali, &mem, &nm, &nl, &st);
    if (rc != MP4I_OK) { printf("c1 rewrite FAIL %d\n", rc); ok = 0; }
    else
    {
        long d = Find(nm, nl, "dref", 0);
        printf("c1: moov %lu -> %lu; dref %lu bytes, entry %.4s flags %lu; drefs %ld audio %ld dropped %ld ext-dropped %ld avcr %d N %lu\n",
               sc.moovSize, nl, d >= 0 ? R32(nm + d) : 0, d >= 0 ? (char *)nm + d + 20 : "????", d >= 0 ? R32(nm + d + 24) : 9,
               st.drefs, st.audioFixed, st.dropped, st.extDropped, st.avcrRc, st.N);
        if (d < 0 || R32(nm + d) != 16 + 76 || R32(nm + d + 24) != 0) ok = 0;
        if (MP4I_Classify(nm, nl, &k2) != MP4I_OK || k2 != MP4I_KIND_AVC) { printf("c1 moov does not re-parse\n"); ok = 0; }
    }
    rc = MP4I_RewriteMoov(moov, sc.moovSize, self, 12, &mem, &nm2, &nl2, &st2);
    if (rc != MP4I_OK) { printf("self rewrite FAIL %d\n", rc); ok = 0; }
    else
    {
        long a1 = Find(moov, sc.moovSize, "avcC", 0), a2 = Find(nm2, nl2, "avcC", 0), v;
        int same = a1 >= 0 && a2 >= 0 && R32(moov + a1) == R32(nm2 + a2) && !memcmp(moov + a1, nm2 + a2, R32(moov + a1));
        int bad = Has(nm2, nl2, "iods") || Has(nm2, nl2, "udta") || Has(nm2, nl2, "sgpd") || Has(nm2, nl2, "sbgp") ||
                  Has(nm2, nl2, "pasp") || Has(nm2, nl2, "btrt");
        int wave = Has(nm2, nl2, "wave"), mp4a = Has(moov, sc.moovSize, "mp4a");
        long r = Find(nm2, nl2, "rdly", 0);
        printf("avcC %lu bytes identical %d; rdly %s N %lu; wave %d (mp4a %d); leftovers %d\n",
               a1 >= 0 ? R32(moov + a1) : 0, same, r >= 0 ? "yes" : "no", r >= 0 ? R32(nm2 + r + 8) : 0, wave, mp4a, bad);
        printf("NVALUE %lu\n", r >= 0 ? R32(nm2 + r + 8) : 0);
        if (!same || bad || wave != mp4a || (r >= 0) != (st2.N > 0) || (r >= 0 && R32(nm2 + r + 8) != st2.N)) ok = 0;
        if (MP4I_Classify(nm2, nl2, &k2) != MP4I_OK) ok = 0;
        /* the avc1 entry carries avcC (+rdly) only */
        v = Find(nm2, nl2, "avc1", 0);
        if (v >= 0) { unsigned long e = (unsigned long)v + 86, end = (unsigned long)v + R32(nm2 + v);
            while (e + 8 <= end) { if (memcmp(nm2 + e + 4, "avcC", 4) && memcmp(nm2 + e + 4, "rdly", 4)) ok = 0; e += R32(nm2 + e); if (R32(nm2+e-0) == 0) break; } }
        if (argc > 2)
        {
            memcpy(b + sc.moovOffset + 4, "free", 4);
            f = fopen(argv[2], "wb"); fwrite(b, 1, n, f); fwrite(nm2, 1, nl2, f); fclose(f);
        }
    }
    F(nm, 0); F(nm2, 0);
    if (gLive != 0) { printf("LEAK %ld blocks\n", gLive); ok = 0; }
    printf("ACTION import\nRESULT %s\n", ok ? "PASS" : "FAIL");
    free(b);
    return !ok;
}
