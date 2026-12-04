# Design: the .mp4 movie importer (h264-classic 1.1)

Goal: in QuickTime Player 6 on Mac OS 9.2.2, File > Open on an H.264 .mp4 or .m4v plays the
file directly. Other MPEG-4 files (MPEG-4 Part 2 video, .m4a audio) still go to Apple's
importer, and the decoder is unchanged. Values marked *UNVERIFIED* come from memory, because there are no Universal
Interfaces headers in the cloud; they are collected in `codec-src/MP4Import.h` and
`tools/kit/make_onefile.py`.

## 1. Packaging: one file, four components, one entry point

`make_onefile.py` writes these resources:

| res | component | flags (componentFlags, and the same in the platform entry) | registration flags |
|---|---|---|---|
| 'thng' 256 | 'imdc' 'avc1' wY9H, the decoder | 0, **byte-identical to 1.0** | 9 |
| 'thng' 257 | 'eat ' 'mpg4' wY9H (Mac file type), version 0x00010100 | 0x80244E0A | 11 |
| 'thng' 258 | 'eat ' 'MP4 ' wY9H (.mp4 extension), version 0x00010100 | 0x80245E0A | 11 |
| 'thng' 259 | 'eat ' 'M4V ' wY9H (.m4v extension), version 0x00010100 | 0x80245E0A | 11 |

- The flags are **Apple's own** (VM census: 'mpg4' 0x00244C0A, 'MP4 ' 0x00245C0A) plus two
  bits; see "Flags compared with Apple's" below. The extension variants add
  movieImportSubTypeIsFileExtension (0x1000). Registration flags 11 =
  HasMultiplePlatforms | DoAutoVersion | **componentWantsUnregister**. All four point at
  'cdec' 256, the same PEF. The environment variable `H264_EAT_FLAGS` overrides the flags,
  and `H264_EAT_VERSION` the importers' version (default 0x00010100 = the Version selector,
  so a stray 1.0 copy never ties under auto-versioning; the decoder thng stays 0x00010000).
- **One shared entry point.** The PEF's main symbol becomes `H264OneFileDispatchRD`
  (MP4Import.c, exported with `#pragma export`). `make_onefile.py` looks for it first; an
  older PEF without it gets the 1.0 layout.
- The dispatcher routes the **Open** call by component type: it calls GetComponentInfo on
  the instance, sends 'eat ' to the importer, and sends everything else to the generated
  `H264CodecComponentDispatch`, as in 1.0.
- **Every later call** is routed by the instance storage. The importer stores its globals
  pointer with **bit 0 set**. The decoder's storage is a NewPtr block, which is always
  even. So the decoder pays one AND per call, and nothing in `H264Codec.c` changes.

## 2. Winning the lookup over Apple's importer

The chosen design is (a), capture:

- **At Register.** Each of our importers asks for a register message. In its Register
  handler it runs `EnsureCapture`:
  1. FindNextComponent('eat ', its own subtype, any manufacturer); take the first whose
     **name is exactly "MPEG-4 Importer"** and whose manufacturer is not 'wY9H' (Apple's
     manufacturer printed as '....' in the census, so it is not checked).
  2. CaptureComponent(Apple's, us).
  3. Store the **new** ID that CaptureComponent returns (IM) in **our own component's refcon**
     (SetComponentRefcon). Refcons are per component, so they work across processes.
     Statics would not, because the fragment's data is shared.
- **At every Open, again.** `EnsureCapture` is idempotent, so a late capture still happens
  if Register came too early.
- **Register / Unregister with no instance storage** are never passed to the decoder (its
  thng asks for neither). The parameter block carries no instance, so the type cannot be
  asked of GetComponentInfo; the request itself identifies the importer. Register then
  captures for each of our importers; Unregister releases every capture we hold (a small
  table kept beside the refcons). Version/CanDo/Target with no storage still go to the
  decoder, exactly as in 1.0 (the decoder's storage always exists once opened).
- **At Unregister:** UncaptureComponent, then refcon 0. That is why registration flags
  include componentWantsUnregister. If the Register handler ever decided not to register,
  it would have to uncapture first; today it always returns 0.
- **Delegation.** The importer opens Apple's importer through the captured ID on first
  need (if that fails, through `ResolveComponentAlias` of it, in case Apple's 'MP4 ' is a
  component alias: M6, VM check), and keeps the instance until Close. It forwards with `DelegateComponentCall`.
- **Which calls go to Apple's importer:**
  - every selector we do not implement (GetFileType, GetMIMETypeList, SetChunkSize, ...);
  - URL and handle data refs;
  - files with no avc1 (MPEG-4 Part 2, .m4a);
  - non-ISO files and files with no moov (for example an MPEG-4 elementary stream);
  - CanDo for selectors we do not handle.
- **'M4V '** has no Apple twin to capture. For files that are not ours it delegates to
  Apple's 'mpg4' importer if it is visible, and otherwise to our own 'mpg4' importer, which
  holds Apple's.

### Registration order

The Component Manager inserts a new registration **ahead of** existing ones, unless
registerComponentAfterExisting is set (*UNVERIFIED*). So:

- **Apple's importer registers first** (the expected case if the CM defers register
  messages until after the startup scan): our Register captures it. We win.
- **Ours registers first.** "H264 Decoder" sorts before "QuickTime MPEG4", so if the scan
  is alphabetical and the register message is synchronous, Apple's importer is not there
  to capture. It then registers ahead of ours and wins. The failure is **safe**: Apple's
  importer runs as it does today (-8971), and nothing is captured that could be leaked.
  The late capture at Open does not help: our importer is never opened while Apple's wins.
- **Fallbacks if VM test 1 shows "ours first":**
  1. Rename the extension so it sorts after QuickTime's, for example "~H264 Decoder".
  2. A startup ('INIT') shim that calls `RegisterComponentResourceFile` on our file after
     QuickTime has loaded. H264Startup.c already has the pattern.

## 3. The importer's selectors

The CM selectors -1 to -7 and the MovieImport selectors 0x02, 0x0E, 0x0F, 0x10, 0x12 and
0x18 are *UNVERIFIED*. Parameters are read from `params->params[]` in Pascal order, with
the last parameter at [0]. `paramSize` is checked: 32, 36 or 12.

- **Open / Close / Version (0x00010100) / CanDo / Register / Unregister.** CanDo answers 1
  for the selectors listed in this section and asks Apple's importer about the rest.
- **MovieImportFile** and **MovieImportDataRef.**
  - A data ref is ours only if it is an 'alis' that ResolveAlias turns into an FSSpec.
    Anything else is delegated.
  - It then decides what to do:
    1. Scan the top-level boxes: bounded by 4096 boxes, a moov of at most 16 MB, every
       length checked, and a 64-bit moov over 4 GB refused.
    2. Read the moov, using NewPtr, then temporary memory.
    3. Classify it:
       - **AVC → ours**
       - **no avc1 → delegate**
       - **avc1 + mvex → refuse with -2048**
       - truncated moov, absurd sizes, or a malformed tree containing "avc1" → **-2002**
       - I/O error → -36; no memory → -108
  - No dialog, ever. movieImportMustUseTrack → -50 (we always add new tracks).
  - **The c1 path:**
    1. dref entry: 'alis', flags 0, plus NewAliasMinimal(spec) or the caller's alias.
    2. `MP4I_RewriteMoov`, then a Handle.
    3. `NewMovieFromHandle(newMovieActive | DontAskUnresolvedDataRefs | 1<<11)`.
    4. Add the result to the caller's movie:
       - Normal case: `InsertMovieSegment(src, theMovie, 0, srcDur, **atTime**)`. the prototype used
         atTime 0.
       - With movieImportInParallel: SetMovieSelection(atTime, 0), then
         `AddMovieSelection`, then restore the selection.
    5. Fill in the results:
       - `*addedDuration` = srcDur in the destination time scale.
       - `*usedTrack` = the first new track.
       - `*outFlags` = movieImportResultComplete, plus UsedMultipleTracks when there are
         two or more source tracks.
    6. DisposeMovie(src); every block freed on every path.
  - movieImportWithIdle is honoured by finishing synchronously and reporting Complete.
- **MovieImportValidate / ValidateDataRef:** avc1 → `*valid = 128` (*UNVERIFIED*); refused → 0;
  anything else (handles too) delegated.
- **Everything else** is delegated; without a delegate, badComponentSelector.

## 4. The rewrite (MP4ImportCore.c, pure C89, compiled on the host)

This is the earlier prototype's `TrampolineMoov`, hardened and extended:

- lengths unsigned and checked against the parent, depth ≤ 12, 32-bit headers;
- **dref** → one caller-supplied entry;
- **mp4a v0 + esds** → a QuickTime v1 SoundDescription with
  'wave' (frma, mp4a, esds, terminator), as in mp4fixer and Media Center;
- **avc1**: only avcC (and rdly) is kept; pasp, btrt, colr and the rest are dropped,
  because the prototype's author suspected them of the CountImageDescriptionExtensionType crash;
- **dropped boxes**: iods, udta, meta, sgpd, sbgp;
- then `AVCR_Rewrite` (inPlace 0): display-order timing, N one-byte tail samples, 'rdly',
  co64 → stco. If AVCReorder declines (AVCR_NOCHANGE, or a structural reason), the
  rebuilt moov is imported as it is.

Memory: NewPtr in the caller's heap, else temporary memory; peak about 3x the moov.

## 5. VM test list (for the manager)

Install 1.1 in place of 1.0, cold boot.

1. **Registration order and capture.** Run MP4Probe's census (step a):
   - Expected: 'eat ' count = 116 − 2 + 3 = **117**. Apple's 00010164/00010167 are gone
     (captured); wY9H 'mpg4', 'MP4 ' and 'M4V ' are present.
   - `GetComponentRefcon(our mpg4 / MP4 )` nonzero and `OpenComponent(refcon)` succeeds (L1).
   - Print Apple's componentFlags too: one line in the census, done after Uncapture or
     before install.
   - If Apple's two importers are still listed: this is the "ours first" case; use the
     §2 fallbacks.
2. `GetMovieImporterForDataRef` (flags 0 and 1) on a .mp4 file and on an untyped .mp4
   should return **wY9H 'mpg4'** and **wY9H 'MP4 '** respectively.
3. QuickTime Player, File > Open, in order; each plays with sound at its .mov rewrap's rate:
   1. base_noaudio
   2. main_aac
   3. main_bf_faststart (N=1)
   4. p1_high_bf (N=1)
   5. high_pyr (N=2)
   6. edit_trim (the trim must start at about 1.0 s, not 0)
   7. co64_high_pyr
   8. moovend_main_aac
   9. dv_quicktime_h264_512kb
   10. itag36
4. **Non-H.264 MPEG-4:**
   - mp4v_aac.mp4 → Apple's result (today -50, "couldn't open"). It must be the same as
     before, not a crash.
   - audio_only.m4a → Apple's behaviour unchanged.
   - A QuickTime-made MPEG-4 Part 2 .mp4 (if any) must still play.
5. **Refusals.** frag.mp4 and trunc_moov.mp4: QuickTime Player shows its own
   "couldn't open" alert and nothing more from us. No hang. Check the error codes with
   NewMovieFromFile in the probe: -2048 and -2002.
6. **Save As** a self-contained .mov from an opened .mp4 and reopen it. This checks the
   alias data refs. Then **Import… into an open movie**, which uses atTime and
   InParallel/Add.
7. A .mov and the dv512 control: decoder logs as in 1.0.
8. Shut Down / Restart: no hang (Unregister → Uncapture).

## 6. Fix round 1 (review)

**Flags compared with Apple's.** Apple 'mpg4' 0x00244C0A = canMovieImportFiles (0x2) |
bit 3 (0x8; named canMovieExportHandles, meaning for an importer unknown) |
dontRegisterWithEasyOpen (0x400) | InPlace (0x800) | hasMovieImportMIMEList (0x4000) |
DataReferences (0x40000) | ValidateDataReferences (0x200000). Ours = Apple's, plus
**canMovieImportValidateFile (0x200)**, because we implement MovieImportValidate (Apple's
answers badComponentSelector), plus **cmpWantsRegisterMessage**. We copy 0x8, 0x400 and
0x4000 so QuickTime treats us exactly like the importer we stand in for: no EasyOpen
translator, and GetMIMETypeList is delegated to Apple's, so the MIME list is Apple's own.

**Data refs (M1, M2).** Aliases resolve with `ResolveAliasWithMountFlags(...,
kResolveAliasFileNoUI)`, so no mount dialog. MovieImportDataRef then imports the
resolved FSSpec with a NewAliasMinimal dref, the VM-proven path.

**addedDuration (L5).** Insert: the change in the destination movie's duration. Parallel:
the source duration converted (no growth to measure).

**Known limits (left as they are):** L2, any 'dref' box is expanded (bounded memory
spike on a hostile moov); L4, a late capture in Open can cut short a FindNextComponent
walk in progress; L6, Validate and Import each read the moov.

**VM test list:** superseded by the merged list in `docs/GUEST_BUILD_I1.md`. Test 1's
expectation is now "our refcon nonzero and OpenComponent(refcon) succeeds" (IM: the
capture returns a new ID).

