/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of H264 Classic: https://github.com/smithwicks-red/h264-classic
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    MP4Import.h -- the H.264 movie importer ('eat ') that lives in the same
    one-file component as the decoder (h264-classic 1.1). See
    docs/DESIGN_I1.md.

    All Toolbox constants the importer needs are spelled here under our own
    names, so nothing collides with Universal Interfaces 3.4.1, and so the
    values that were NOT read out of the real headers are in one place.
    UNVERIFIED (from memory of QuickTimeComponents.h / Components.h /
    Movies.h; check against the real headers in CodeWarrior before the
    first guest build):
*/
#ifndef MP4IMPORT_H
#define MP4IMPORT_H

#define kMP4IManufacturer        0x77593948UL   /* 'wY9H', same as the decoder (verified) */
#define kMP4IComponentType       0x65617420UL   /* 'eat ' MovieImportType (verified, P1 census) */
#define kMP4ISubMPG4             0x6D706734UL   /* 'mpg4' (verified, P1 census) */
#define kMP4ISubMP4              0x4D503420UL   /* 'MP4 ' (verified, P1 census) */
#define kMP4ISubM4V              0x4D345620UL   /* 'M4V ' */
#define kMP4IVersion             0x00010100L    /* 1.1 */

/* Component Manager request codes (Components.h) -- UNVERIFIED */
#define kMP4I_Open        (-1)
#define kMP4I_Close       (-2)
#define kMP4I_CanDo       (-3)
#define kMP4I_Version     (-4)
#define kMP4I_Register    (-5)
#define kMP4I_Target      (-6)
#define kMP4I_Unregister  (-7)

/* MovieImport selectors (QuickTimeComponents.h) -- UNVERIFIED */
#define kMP4I_SelImportHandle      0x0001
#define kMP4I_SelImportFile        0x0002
#define kMP4I_SelValidate          0x000E
#define kMP4I_SelGetFileType       0x000F
#define kMP4I_SelImportDataRef     0x0010
#define kMP4I_SelGetMIMETypeList   0x0012
#define kMP4I_SelValidateDataRef   0x0018

/* MovieImport inFlags / outFlags (Movies.h) -- UNVERIFIED */
#define kMP4I_CreateTrack          1L
#define kMP4I_InParallel           2L
#define kMP4I_MustUseTrack         4L
#define kMP4I_WithIdle             16L
#define kMP4I_ResultMultipleTracks 8L
#define kMP4I_ResultNeedIdles      32L
#define kMP4I_ResultComplete       64L

/* NewMovieFromHandle flags. 1<<11 is what P1 used for
   newMovieDontInteractWithUser (missing from these headers) -- proven in VM */
#define kMP4I_NewMovieFlags  (1L /*newMovieActive*/ | 4L /*newMovieDontAskUnresolvedDataRefs*/ | (1L << 11))

/* Validate answer: 128 = "can import" in QT 5+ (UNVERIFIED); any nonzero
   is true for the Boolean form. */
#define kMP4I_Valid 128

/* errors returned (Movies/MacErrors.h values; noMovieFound and
   badPublicMovieAtom were seen in P1 logs) */
#define kMP4I_ErrFragmented  (-2048)   /* noMovieFound: fragmented avc1, refused */
#define kMP4I_ErrMalformed   (-2002)   /* badPublicMovieAtom: truncated / absurd moov */
#define kMP4I_ErrIO          (-36)     /* ioErr */
#define kMP4I_ErrMem         (-108)    /* memFullErr */
#define kMP4I_ErrParam       (-50)     /* paramErr */
#define kMP4I_BadSelector    ((long)0x80008002UL)  /* badComponentSelector */

#endif
