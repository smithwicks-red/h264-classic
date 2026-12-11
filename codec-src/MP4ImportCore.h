/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of H264 Classic: https://github.com/smithwicks-red/h264-classic
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    MP4ImportCore.h -- the pure half of the H.264 movie importer (h264-classic 1.1).

    Portable C89, no Toolbox calls, no stdio, no malloc: memory comes from the
    caller's callbacks, file bytes from the caller's read callback. The Mac
    importer (MP4Import.c) and the host harness (tools/mp4import) both use it.

    1. MP4I_ScanFile    walk the top-level boxes of a file, find the moov.
    2. MP4I_Classify    is this moov ours (avc1 video, not fragmented)?
    3. MP4I_RewriteMoov the P1 "c1" reference-movie rewrite:
         - dref -> one caller-supplied entry (an 'alis' entry, flags 0, that
           holds an alias to the .mp4 itself),
         - 'mp4a' version-0 entries -> QuickTime version-1 sound description
           with 'wave' (frma + mp4a + esds + terminator), as MP4Fix/mp4fixer,
         - avc1 sample entries keep only 'avcC' (pasp/btrt/colr/... dropped:
           P1 suspects them of the CountImageDescriptionExtensionType crash),
         - iods, udta, meta, sgpd, sbgp dropped (sgpd/sbgp: -2002 otherwise),
         - then AVCReorder (Design A) on the result: B-frame tracks get
           display-order timing, N tail samples and an 'rdly' extension.
    Every box length is checked against its parent; nesting is bounded.
*/
#ifndef MP4IMPORTCORE_H
#define MP4IMPORTCORE_H

#include "AVCReorder.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MP4I_MOOV_MAX   (16UL * 1024UL * 1024UL)  /* refuse bigger moovs */
#define MP4I_TOP_MAX    4096                      /* top-level boxes scanned */
#define MP4I_DEPTH_MAX  12                        /* box nesting in the moov */

/* read n bytes at offset into buf; return 0 on success (all n bytes) */
typedef int (*MP4I_ReadProc)(void *ref, unsigned long offset,
                             unsigned char *buf, unsigned long n);

typedef struct
{
    unsigned long moovOffset;   /* file offset of the moov box header */
    unsigned long moovSize;     /* bytes, header included */
    int           hasFtyp, hasMoof, nMoov, nMdat, nBoxes;
} MP4I_Scan;

typedef struct
{
    AVCR_AllocProc alloc;
    AVCR_FreeProc  dispose;
    void          *refCon;
} MP4I_Mem;

typedef struct
{
    long          drefs;        /* dref boxes replaced */
    long          audioFixed;   /* mp4a entries turned into v1 + wave */
    long          dropped;      /* iods/udta/meta/sgpd/sbgp boxes dropped */
    long          extDropped;   /* avc1 extensions other than avcC dropped */
    int           avcrRc;       /* AVCR_Rewrite's result */
    unsigned long N;            /* rdly written (0 if none) */
} MP4I_Stats;

/* codes */
#define MP4I_OK            0
#define MP4I_ERR_NOTMP4  (-1)   /* first box is not a plausible ISO box */
#define MP4I_ERR_NOMOOV  (-2)   /* walked the file, no moov */
#define MP4I_ERR_TRUNC   (-3)   /* the moov runs past the end of the file */
#define MP4I_ERR_TOOBIG  (-4)   /* moov > MP4I_MOOV_MAX or beyond 4 GB */
#define MP4I_ERR_IO      (-5)   /* the read callback failed */
#define MP4I_ERR_STRUCT  (-6)   /* malformed box tree */
#define MP4I_ERR_MEM     (-7)
#define MP4I_ERR_PARAM   (-8)

/* kinds (MP4I_Classify) */
#define MP4I_KIND_AVC       1   /* avc1 video, not fragmented: ours */
#define MP4I_KIND_OTHER     2   /* no avc1 (MPEG-4 Part 2, audio only, ...): Apple's */
#define MP4I_KIND_FRAG_AVC  3   /* avc1 + mvex (fragmented): refuse */

int MP4I_ScanFile(MP4I_ReadProc rd, void *ref, unsigned long fileSize, MP4I_Scan *s);
int MP4I_Classify(const unsigned char *moov, unsigned long len, int *kind);
/* drefEntry: one complete dref entry (size, type, version/flags, data).
   On MP4I_OK *out (allocated with mem->alloc) holds the new moov. */
int MP4I_RewriteMoov(const unsigned char *moov, unsigned long len,
                     const unsigned char *drefEntry, unsigned long drefLen,
                     const MP4I_Mem *mem, unsigned char **out, unsigned long *outLen,
                     MP4I_Stats *st);
/* writes the 12-byte header of an 'alis' dref entry (flags 0) whose data is
   aliasLen bytes of alias record; returns the whole entry's size */
unsigned long MP4I_AliasEntryHeader(unsigned char hdr[12], unsigned long aliasLen);
const char *MP4I_ErrorString(int code);

#ifdef __cplusplus
}
#endif
#endif
