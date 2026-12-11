/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of H264 Classic: https://github.com/smithwicks-red/h264-classic
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    MP4ImportCore.c -- see MP4ImportCore.h. Portable C89, no Toolbox.

    The rewrite is P1's TrampolineMoov (MP4Probe.c, proven in the VM as
    "c1"), with three changes: every length is unsigned and checked against
    its parent, nesting is bounded, and udta/meta plus every avc1 extension
    other than avcC are dropped. The mp4a -> version-1 + 'wave' conversion
    is P1's EmitQTAudioEntry, which is MP4Fix's BuildQTAudioEntry.
*/
#include <stddef.h>
#include "MP4ImportCore.h"

#define kAACSamplesPerPacket 1024UL
#define kVariableCompressionU 0xFFFEUL   /* -2 as a 16-bit field */
#define MAXLEN 0x7FFFFFF0UL

static unsigned long RD32(const unsigned char *p)
{
    return ((unsigned long)p[0] << 24) | ((unsigned long)p[1] << 16) |
           ((unsigned long)p[2] << 8) | (unsigned long)p[3];
}
static unsigned int RD16(const unsigned char *p)
{
    return ((unsigned int)p[0] << 8) | (unsigned int)p[1];
}
static void WR32(unsigned char *p, unsigned long v)
{
    p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);  p[3] = (unsigned char)v;
}
static int ISTYPE(const unsigned char *p, const char *t)
{
    return p[0] == (unsigned char)t[0] && p[1] == (unsigned char)t[1] &&
           p[2] == (unsigned char)t[2] && p[3] == (unsigned char)t[3];
}
static void Copy(unsigned char *d, const unsigned char *s, unsigned long n)
{
    while (n-- > 0) *d++ = *s++;
}

/* One box at off inside [off, end). 0 = ok. 64-bit sizes must fit in 32. */
static int Box(const unsigned char *b, unsigned long off, unsigned long end,
               unsigned long *hdr, unsigned long *size)
{
    unsigned long n, h = 8;
    if (off > end || end - off < 8) return -1;
    n = RD32(b + off);
    if (n == 1)
    {
        if (end - off < 16 || RD32(b + off + 8) != 0) return -1;
        n = RD32(b + off + 12);
        h = 16;
    }
    else if (n == 0) n = end - off;
    if (n < h || n > end - off) return -1;
    *hdr = h; *size = n;
    return 0;
}

/* ---------------- writer: out == NULL is the sizing pass ---------------- */
typedef struct
{
    unsigned char       *out;
    unsigned long        at;
    const unsigned char *dref;
    unsigned long        drefLen;
    MP4I_Stats          *st;
} Wr;

static void Put(Wr *w, const unsigned char *src, unsigned long n)
{
    if (w->out != NULL && n > 0) Copy(w->out + w->at, src, n);
    w->at += n;
}
static void Put32(Wr *w, unsigned long v)
{
    if (w->out != NULL) WR32(w->out + w->at, v);
    w->at += 4;
}
static void Put16(Wr *w, unsigned long v)
{
    if (w->out != NULL) { w->out[w->at] = (unsigned char)(v >> 8); w->out[w->at + 1] = (unsigned char)v; }
    w->at += 2;
}
static void PutT(Wr *w, const char *t) { Put(w, (const unsigned char *)t, 4); }
static void Patch(Wr *w, unsigned long sizeAt)
{
    if (w->out != NULL) WR32(w->out + sizeAt, w->at - sizeAt);
}

/* mp4a version 0 + esds -> QuickTime SoundDescription v1 + wave. 0 = not converted. */
static int AudioEntry(Wr *w, const unsigned char *old, unsigned long len)
{
    const unsigned char *esds = NULL;
    unsigned long esdsLen = 0, off = 36, h, n, waveLen, sizeAt;
    if (len < 36 || RD16(old + 16) != 0) return 0;
    while (off < len && Box(old, off, len, &h, &n) == 0)
    {
        if (ISTYPE(old + off + 4, "esds")) { esds = old + off; esdsLen = n; }
        off += n;
    }
    if (esds == NULL) return 0;
    waveLen = 8 + 12 + 12 + esdsLen + 8;
    sizeAt = w->at;
    Put32(w, 0); PutT(w, "mp4a");
    Put32(w, 0); Put16(w, 0);                    /* reserved */
    Put(w, old + 14, 2);                         /* data reference index */
    Put16(w, 1); Put16(w, 0); Put32(w, 0);       /* version 1, revision, vendor */
    Put(w, old + 24, 2); Put(w, old + 26, 2);    /* channels, sample size */
    Put16(w, kVariableCompressionU); Put16(w, 0);
    Put(w, old + 32, 4);                         /* sample rate 16.16 */
    Put32(w, kAACSamplesPerPacket); Put32(w, 0); Put32(w, 0); Put32(w, 2);
    Put32(w, waveLen); PutT(w, "wave");
    Put32(w, 12); PutT(w, "frma"); PutT(w, "mp4a");
    Put32(w, 12); PutT(w, "mp4a"); Put32(w, 0);
    Put(w, esds, esdsLen);
    Put32(w, 8); Put32(w, 0);                    /* terminator */
    Patch(w, sizeAt);
    w->st->audioFixed++;
    return 1;
}

/* avc1: the 78-byte VisualSampleEntry body, then only avcC (and rdly) */
static void VideoEntry(Wr *w, const unsigned char *e, unsigned long len)
{
    unsigned long off = 86, h, n, sizeAt;
    if (len < 86) { Put(w, e, len); return; }
    sizeAt = w->at;
    Put(w, e, 86);
    while (off < len)
    {
        if (Box(e, off, len, &h, &n) != 0) { Put(w, e + off, len - off); break; }
        if (ISTYPE(e + off + 4, "avcC") || ISTYPE(e + off + 4, "rdly")) Put(w, e + off, n);
        else w->st->extDropped++;
        off += n;
    }
    Patch(w, sizeAt);
}

static int IsCont(const unsigned char *t)
{
    return ISTYPE(t, "moov") || ISTYPE(t, "trak") || ISTYPE(t, "mdia") ||
           ISTYPE(t, "minf") || ISTYPE(t, "dinf") || ISTYPE(t, "stbl") ||
           ISTYPE(t, "edts");
}
static int IsDropped(const unsigned char *t)
{
    return ISTYPE(t, "iods") || ISTYPE(t, "udta") || ISTYPE(t, "meta") ||
           ISTYPE(t, "sgpd") || ISTYPE(t, "sbgp");
}

static int Rebuild(Wr *w, const unsigned char *in, unsigned long start, unsigned long end, int depth)
{
    unsigned long off = start, h, n, sizeAt, body;
    const unsigned char *t;
    if (depth > MP4I_DEPTH_MAX) return MP4I_ERR_STRUCT;
    while (off < end)
    {
        if (end - off < 8) break;                 /* QuickTime-style 4-byte terminators */
        if (Box(in, off, end, &h, &n) != 0) return MP4I_ERR_STRUCT;
        t = in + off + 4;
        body = off + h;
        if (IsDropped(t)) { w->st->dropped++; off += n; continue; }
        sizeAt = w->at;
        Put32(w, 0); Put(w, t, 4);                /* always a 32-bit header */
        if (IsCont(t))
        {
            int rc = Rebuild(w, in, body, off + n, depth + 1);
            if (rc != MP4I_OK) return rc;
        }
        else if (ISTYPE(t, "dref"))
        {
            Put32(w, 0); Put32(w, 1);
            Put(w, w->dref, w->drefLen);
            w->st->drefs++;
        }
        else if (ISTYPE(t, "stsd") && n - h >= 8)
        {
            unsigned long e = body + 8, eh, en;
            Put(w, in + body, 8);
            while (e < off + n)
            {
                if (Box(in, e, off + n, &eh, &en) != 0) break;
                if (ISTYPE(in + e + 4, "mp4a") && eh == 8 && AudioEntry(w, in + e, en)) ;
                else if (ISTYPE(in + e + 4, "avc1") && eh == 8) VideoEntry(w, in + e, en);
                else Put(w, in + e, en);
                e += en;
            }
            Put(w, in + e, off + n - e);           /* anything left over, verbatim */
        }
        else Put(w, in + body, n - h);
        if (w->at > MAXLEN) return MP4I_ERR_TOOBIG;
        Patch(w, sizeAt);
        off += n;
    }
    return MP4I_OK;
}

unsigned long MP4I_AliasEntryHeader(unsigned char hdr[12], unsigned long aliasLen)
{
    WR32(hdr, 12 + aliasLen);
    hdr[4] = 'a'; hdr[5] = 'l'; hdr[6] = 'i'; hdr[7] = 's';
    WR32(hdr + 8, 0);                             /* flags 0: NOT self-contained */
    return 12 + aliasLen;
}

int MP4I_RewriteMoov(const unsigned char *moov, unsigned long len,
                     const unsigned char *drefEntry, unsigned long drefLen,
                     const MP4I_Mem *mem, unsigned char **out, unsigned long *outLen,
                     MP4I_Stats *st)
{
    unsigned long h, n;
    unsigned char *buf;
    Wr w;
    AVCR_Input ri;
    AVCR_Output ro;
    int rc;
    MP4I_Stats dummy;

    if (st == NULL) st = &dummy;
    st->drefs = st->audioFixed = st->dropped = st->extDropped = 0;
    st->avcrRc = AVCR_NOCHANGE; st->N = 0;
    if (out != NULL) *out = NULL;
    if (outLen != NULL) *outLen = 0;
    if (moov == NULL || out == NULL || outLen == NULL || mem == NULL || mem->alloc == NULL ||
        mem->dispose == NULL || drefEntry == NULL || drefLen < 12 || drefLen > 65536UL ||
        RD32(drefEntry) != drefLen)
        return MP4I_ERR_PARAM;
    if (len > MP4I_MOOV_MAX) return MP4I_ERR_TOOBIG;
    if (Box(moov, 0, len, &h, &n) != 0 || n != len || !ISTYPE(moov + 4, "moov"))
        return MP4I_ERR_STRUCT;

    w.out = NULL; w.at = 8; w.dref = drefEntry; w.drefLen = drefLen; w.st = st;
    rc = Rebuild(&w, moov, h, n, 0);
    if (rc != MP4I_OK) return rc;
    if (st->drefs == 0) return MP4I_ERR_STRUCT;   /* no dref: nothing would point at the file */
    buf = (unsigned char *)mem->alloc(w.at, mem->refCon);
    if (buf == NULL) return MP4I_ERR_MEM;
    {
        unsigned long want = w.at;
        st->drefs = st->audioFixed = st->dropped = st->extDropped = 0;
        w.out = buf; w.at = 8;
        (void)Rebuild(&w, moov, h, n, 0);
        WR32(buf, w.at); buf[4] = 'm'; buf[5] = 'o'; buf[6] = 'o'; buf[7] = 'v';
        if (w.at != want) { mem->dispose(buf, mem->refCon); return MP4I_ERR_STRUCT; }
    }

    ri.moov = buf; ri.moovSize = w.at; ri.moovFileOffset = 0;
    ri.fileSize = 0xFFFFFFFFUL; ri.inPlace = 0;
    ri.alloc = mem->alloc; ri.dispose = mem->dispose; ri.refCon = mem->refCon;
    rc = AVCR_Rewrite(&ri, &ro);
    st->avcrRc = rc;
    if (rc == AVCR_OK)
    {
        mem->dispose(buf, mem->refCon);
        st->N = ro.N;
        *out = ro.moov; *outLen = ro.moovSize;
    }
    else
    {
        if (rc == AVCR_ERR_MEM) { mem->dispose(buf, mem->refCon); return MP4I_ERR_MEM; }
        *out = buf; *outLen = w.at;   /* no reorder needed, or not possible: import as is */
    }
    return MP4I_OK;
}

/* ---------------- classification ---------------- */
static int Walk(const unsigned char *b, unsigned long start, unsigned long end, int depth,
                int *avc, int *mvex)
{
    unsigned long off = start, h, n;
    if (depth > MP4I_DEPTH_MAX) return MP4I_ERR_STRUCT;
    while (off < end)
    {
        const unsigned char *t;
        if (end - off < 8) break;
        if (Box(b, off, end, &h, &n) != 0) return MP4I_ERR_STRUCT;
        t = b + off + 4;
        if (ISTYPE(t, "mvex")) *mvex = 1;
        if (ISTYPE(t, "trak") || ISTYPE(t, "mdia") || ISTYPE(t, "minf") || ISTYPE(t, "stbl"))
        {
            int rc = Walk(b, off + h, off + n, depth + 1, avc, mvex);
            if (rc != MP4I_OK) return rc;
        }
        else if (ISTYPE(t, "stsd") && n - h >= 8)
        {
            unsigned long e = off + h + 8, eh, en;
            while (e < off + n && Box(b, e, off + n, &eh, &en) == 0)
            {
                if (ISTYPE(b + e + 4, "avc1")) *avc = 1;
                e += en;
            }
        }
        off += n;
    }
    return MP4I_OK;
}

int MP4I_Classify(const unsigned char *moov, unsigned long len, int *kind)
{
    unsigned long h, n;
    int avc = 0, mvex = 0, rc;
    if (moov == NULL || kind == NULL) return MP4I_ERR_PARAM;
    *kind = MP4I_KIND_OTHER;
    if (Box(moov, 0, len, &h, &n) != 0 || n != len || !ISTYPE(moov + 4, "moov"))
        return MP4I_ERR_STRUCT;
    rc = Walk(moov, h, n, 0, &avc, &mvex);
    if (rc != MP4I_OK) return rc;
    *kind = avc ? (mvex ? MP4I_KIND_FRAG_AVC : MP4I_KIND_AVC) : MP4I_KIND_OTHER;
    return MP4I_OK;
}

/* ---------------- the top-level walk ---------------- */
static int Plausible(const unsigned char *t)
{
    static const char *const k[] = { "ftyp", "moov", "mdat", "free", "skip", "wide",
                                     "uuid", "pdin", "styp", "junk", "pnot", 0 };
    int i;
    for (i = 0; k[i] != 0; i++) if (ISTYPE(t, k[i])) return 1;
    return 0;
}

int MP4I_ScanFile(MP4I_ReadProc rd, void *ref, unsigned long fileSize, MP4I_Scan *s)
{
    unsigned long off = 0;
    unsigned char hb[16];
    if (rd == NULL || s == NULL) return MP4I_ERR_PARAM;
    s->moovOffset = s->moovSize = 0;
    s->hasFtyp = s->hasMoof = s->nMoov = s->nMdat = s->nBoxes = 0;
    while (off < fileSize && s->nBoxes < MP4I_TOP_MAX)
    {
        unsigned long left = fileSize - off, got = left < 16 ? left : 16, sz, hl = 8;
        if (left < 8) break;                       /* trailing bytes */
        if (rd(ref, off, hb, got) != 0) return MP4I_ERR_IO;
        if (off == 0 && !Plausible(hb + 4)) return MP4I_ERR_NOTMP4;
        s->nBoxes++;
        sz = RD32(hb);
        if (sz == 1)
        {
            if (got < 16) break;
            if (RD32(hb + 8) != 0)                 /* >= 4 GB box */
            {
                if (ISTYPE(hb + 4, "moov")) return MP4I_ERR_TOOBIG;
                break;                             /* nothing after it is reachable */
            }
            sz = RD32(hb + 12); hl = 16;
        }
        else if (sz == 0) sz = left;
        if (sz < hl) break;                        /* garbage: stop here */
        if (ISTYPE(hb + 4, "ftyp")) s->hasFtyp = 1;
        if (ISTYPE(hb + 4, "moof")) s->hasMoof = 1;
        if (ISTYPE(hb + 4, "mdat")) s->nMdat++;
        if (ISTYPE(hb + 4, "moov"))
        {
            if (sz > left) return s->nMoov ? MP4I_OK : MP4I_ERR_TRUNC;
            if (sz > MP4I_MOOV_MAX) return MP4I_ERR_TOOBIG;
            if (s->nMoov++ == 0) { s->moovOffset = off; s->moovSize = sz; }
        }
        if (sz > left) break;                      /* truncated mdat etc. */
        off += sz;
    }
    return s->nMoov ? MP4I_OK : MP4I_ERR_NOMOOV;
}

const char *MP4I_ErrorString(int code)
{
    switch (code)
    {
    case MP4I_OK:         return "ok";
    case MP4I_ERR_NOTMP4: return "not an ISO/QuickTime file";
    case MP4I_ERR_NOMOOV: return "no moov";
    case MP4I_ERR_TRUNC:  return "moov truncated";
    case MP4I_ERR_TOOBIG: return "moov too big";
    case MP4I_ERR_IO:     return "read error";
    case MP4I_ERR_STRUCT: return "malformed boxes";
    case MP4I_ERR_MEM:    return "out of memory";
    case MP4I_ERR_PARAM:  return "bad parameters";
    }
    return "?";
}
