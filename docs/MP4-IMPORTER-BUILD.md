# Building H264 Decoder 1.1 (decoder + .mp4 importer)

## CodeWarrior
Open the existing **1.0 decoder project** (AVCDecLib backend, `H264_BACKEND_AVCDEC` defined
as in 17g). Add exactly three files, with **CR line endings** in the guest:
- `codec-src/MP4Import.c`
- `codec-src/MP4ImportCore.c`
- `codec-src/AVCReorder.c` (as in mp4fixer / Media Center)

Headers on the access path `codec-src`: `MP4Import.h`, `MP4ImportCore.h`, `AVCReorder.h`.
`QuickTimeLib` and `InterfaceLib` are already linked. `ResolveAliasWithMountFlags` needs
InterfaceLib 8.5, which 9.2.2 has. `ResolveComponentAlias` needs QuickTime 3.

CodeWarrior 8 note: in its `Movies.h`, `AddMovieSelection` returns `void`, so `MP4Import.c`
calls it and then reads `GetMoviesError()` (the file in this repo already does).

Nothing else changes:
- `H264Codec.c` is untouched.
- `H264Codec.h` is untouched (Rez reads it: only `#define`/`#ifdef`).
- `H264Codec.r` only gains `'STR '` 258/259. These are cosmetic, because `make_onefile.py`
  writes the final resources.

PPC PEF, Export Symbols "Use #pragma". The PEF must export:
- `H264OneFileDispatchRD`. This is data, a RoutineDescriptor, and becomes main.
- `H264OneFileDispatch`, the TVector.
- The 1.0 exports, unchanged.

Check with `tools/host/pefinfo.py`.

## Host
```
H264_THNG_VERSION=0x00010011 python3 tools/kit/make_onefile.py "H264 Decoder" OUTDIR "H264 Decoder 1.1"
```
- 0x00010011 keeps decoder 'thng' 256 byte-identical to 1.0.
- The importers get 0x00010100 (`H264_EAT_VERSION`).
- The script prints `main = H264OneFileDispatchRD ... 4 thng`. If it says
  `H264CodecComponentDispatchRD ... 1 thng`, the export is missing.

`make_onefile.py` imports `tools/kit/macpack.py`, which uses `macresources`; if that module is
not installed it falls back to the kit's `macresources_min.py`, so no PYTHONPATH setting is needed.

Decode the .hqx with StuffIt on Macintosh HD.

## Merged VM test list
1. Census after a cold boot:
   - 117 'eat ' components;
   - Apple's 'mpg4' and 'MP4 ' hidden;
   - our refcon is nonzero and `OpenComponent(refcon)` succeeds;
   - print `ResolveComponentAlias` and the flags for Apple's two importers (M6, L1).
2. `GetMovieImporterForDataRef` returns wY9H 'mpg4' for a typed file and 'MP4 ' for an untyped one.
3. File > Open plays all 10 H.264 files with sound, at the rate of a .mov rewrap. Log
   whether QuickTime Player called MovieImportDataRef or MovieImportFile (M2).
4. mp4v and .m4a files, both untyped and typed, behave exactly as with Apple's importer (M6).
5. frag and trunc files show only QuickTime Player's own alert (-2048 / -2002), with no hang.
6. Open a .mp4 through an alias on an unmounted share: no mount dialog (M1).
7. Save As a self-contained file; Import/Add into an open movie.
8. Play a .mov while opening and closing an .mp4 10 times, alternating the importer and the decoder: no crash (M5).
9. A .mov and the dv512 control: decoder logs as in 1.0.
10. A 1.0 copy installed beside 1.1:
    - which copy registers;
    - after `UnregisterComponent` on ours, Apple's importer reappears in FindNextComponent (M3, M4).
11. Clean Shut Down/Restart.
