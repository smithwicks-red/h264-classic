#!/bin/sh
# run_all.sh [WORK] -- every host proof for the 1.1 importer.
#   The media/ folder is not in the repo: run `sh make_media.sh` first (needs ffmpeg) to generate it.
#   needs gcc, ffmpeg/ffprobe, python3. Media: tools/mp4import/media (make_media.sh rebuilds it)
set -u
HERE=$(cd "$(dirname "$0")" && pwd); R=$HERE/../..; W=${1:-/tmp/mp4i_work}; mkdir -p "$W"
SAN="-fsanitize=address,undefined -fno-sanitize-recover=all -g"
CORE="$R/codec-src/MP4ImportCore.c $R/codec-src/AVCReorder.c"
echo "== compile checks (gcc -std=c89 -Wall)"
gcc -std=c89 -pedantic -Wall -Wextra -c "$R/codec-src/MP4ImportCore.c" -o "$W/c.o" && echo "MP4ImportCore.c OK"
gcc -std=c89 -Wall -c "$R/codec-src/AVCReorder.c" -o "$W/a.o" && echo "AVCReorder.c OK"
gcc -std=c89 -Wall -Wextra -Wno-unknown-pragmas -Wno-unused-parameter -Dpascal= -I"$R/tools/startup_stub" \
    -fsyntax-only "$R/codec-src/MP4Import.c" && echo "MP4Import.c OK (startup_stub)"
echo "== (a) rewrite + ffmpeg comparison"; sh "$HERE/proof_a.sh" "$HERE/media" "$W" | tail -13
echo "== (c) rdly"; python3 -I "$HERE/rdly_check.py" "$W" "$HERE"/media/*.mp4
echo "== (b) fuzz"
gcc -std=c89 -Wall -O1 -I"$R/codec-src" $SAN -o "$W/fuzz" "$HERE/mp4i_fuzz.c" $CORE &&
for s in 1 2; do "$W/fuzz" 120000 $s "$HERE"/media/*.mp4 "$HERE"/media/*.m4a | tail -1; done
echo "== Toolbox half against a mock Component Manager"
gcc -std=gnu89 -Wall -Wno-unknown-pragmas -Wno-unused-parameter -Wno-unused-variable -Wno-multichar \
    -I"$R/codec-src" -I"$R/tools/startup_stub" $SAN -o "$W/mactest" "$HERE/mp4i_mactest.c" $CORE &&
"$W/mactest" "$HERE/media" | tail -1
