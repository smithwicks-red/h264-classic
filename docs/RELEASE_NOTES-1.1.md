# H264 Classic 1.1

**H.264 `.mp4` files now open directly in QuickTime Player 6.** No more rewrapping to
`.mov`: double-click the `.mp4` (or File > Open Movie) and it plays, AAC sound included.

1.1 is the 1.0 "Ocelot" decoder unchanged, plus a new **movie importer** in the same file.
Playback of `.mov` films is exactly as in 1.0.

## Upgrading from 1.0

1. In System Folder:Extensions, **remove `H264 Decoder 1.0`** (drag it to the Trash or to
   Extensions (Disabled)). 1.1 keeps 1.0's decoder version number, so if both are
   installed, whichever loads first wins, without any warning, and the `.mp4` support
   may be in the losing file.
2. Put **`H264 Decoder 1.1`** in Extensions. **Keep `AVCDecLib`**: it has not changed (r2).
3. Restart.

New install: put both `H264 Decoder 1.1` and `AVCDecLib` in Extensions and restart.

## Files

| File | What it is | Licence |
|---|---|---|
| **H264 Decoder 1.1** | The QuickTime 6 decompressor (decoder build 17g, as in 1.0) **plus** the MPEG-4 (H.264) Importer. One file, about 70 KB. | MIT |
| **AVCDecLib** | FFmpeg 0.8.15's H.264 decoder as a CFM shared library, r2, unchanged since 17d. | LGPL 2.1 or later |

Downloads (BinHex, decode with StuffIt Expander):
- **`H264 Classic 1.1.image.hqx`**: a Disk Copy image with both files, READ ME FIRST and these
  notes. Double-click the decoded `.image` to mount it.
- **`H264 Decoder 1.1.hqx`**: the decoder file alone, for 1.0 users who already have AVCDecLib.

## Why `.mp4` used to fail (error -8971)

QuickTime 6 hands every `.mp4` to Apple's MPEG-4 importer. That importer predates H.264: it
does not understand an H.264 track, so the import itself failed with -8971
(codecExtensionNotFoundErr) before our decoder was ever called. QuickTime's own `.mov`
reader, on the other hand, handles the same data perfectly well.

## How the importer works

- It registers for `.mp4` and `.m4v` (file types `mpg4`, `MP4 `, `M4V `) and takes over from
  Apple's MPEG-4 importer at startup.
- For an `.mp4` with an H.264 track it reads only the small index at the top (or end) of the
  file, adapts it the way Classic Media Center already does (AAC sound description, B-frame
  reordering), and lets **QuickTime's own movie reader** build the movie from it. The tracks
  point straight at the samples inside your `.mp4`: nothing is copied or converted, and the
  file is never changed.
- **Every other `.mp4` goes to Apple's importer exactly as before**: MPEG-4 Part 2 video,
  audio-only files, anything without H.264.
- Files it cannot handle are refused with QuickTime's normal error message: no freeze, no
  extra dialog.

## What plays

Baseline, Main and High profile H.264 (8-bit 4:2:0, progressive), as in 1.0, from `.mp4`
files with:
- B-frames, including b-pyramid;
- AAC sound;
- the index at the start (fast start) or at the end of the file;
- 64-bit offsets (`co64`);
- an edit list (trimmed start).

## Limits

- **Fragmented MP4** (DASH segments, some web downloads) is refused (QuickTime reports that
  it could not find a movie). Fix on any computer with ffmpeg:
  `ffmpeg -i in.mp4 -c copy -movflags +faststart out.mp4`, or `-f mov out.mov`.
- **Local files only.** `http://` addresses of `.mp4` files are unchanged; use Classic Media
  Center for streaming.
- `.m4a` audio-only files are not handled (QuickTime 6.0.3 does not open them either way).
- Saving an imported `.mp4` with Save As or adding it to another movie needs QuickTime Pro and
  has not been tested.

## Tested

- **Mac mini G4** (Mac OS 9.2.2, QuickTime 6.0.3), by hand: 9 H.264 `.mp4` test files covering
  everything above, plus a real archive.org `.mp4` that gave -8971 under 1.0, all played with
  picture and sound. Decoder log: 16 playback sessions, **0 decode errors, 0 late calls**; the
  archive.org film decoded all 1229 of its pictures. The MPEG-4 Part 2, audio-only, fragmented
  and damaged files behaved as described above.
- **QEMU Mac OS 9.2.2** (UTM): the importer wins at a cold boot; 11 files play in QuickTime
  Player, including a YouTube itag 36 file; non-H.264 files are handed to Apple's importer
  unchanged; an `.mp4` opened and closed 10 times while a `.mov` played, no trouble.
- **Host:** 12 test files rebuilt the importer's way decode bit-for-bit like the original
  (FFmpeg); 240,000 deliberately damaged file indexes under AddressSanitizer and
  UndefinedBehaviorSanitizer with failing memory allocations: no crashes, no leaks; the
  Mac side tested against a stand-in QuickTime; an independent review against the real
  Universal Interfaces 3.4.1 headers.
- **Not yet on a G3.** The importer only reads the file index, so it should behave the same;
  decoding is 1.0's G3 mode. G3 reports very welcome.

## Known issues

- A test program that drew H.264 into a hidden offscreen buffer froze the emulator twice.
  QuickTime Player is not affected (the same files play fine). If another application that
  plays H.264 freezes, please report it with the decoder log.
- 1.0's known issues still apply (G3 notes, QuickTime Player memory: about 32 MB for
  640x480 films).

Built with substantial AI assistance (Anthropic's Claude) under the direction of the
maintainer, who tested it on real hardware. Source, build notes and the development record
are in this repository.
