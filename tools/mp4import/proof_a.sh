#!/bin/sh
# proof_a.sh MEDIA_DIR WORK -- host proof (a): for every file the importer would take,
# rebuild a .mov (old moov -> 'free', rewritten moov appended) and compare with ffmpeg:
# decoded video frames (count + md5 each, output = presentation order), audio packets (md5 each).
HERE=$(cd "$(dirname "$0")" && pwd); M=$1; W=${2:-/tmp/mp4i_work}; mkdir -p "$W"
gcc -std=c89 -Wall -I"$HERE/../../codec-src" -fsanitize=address,undefined -g -o "$W/ht" \
    "$HERE/mp4i_hosttest.c" "$HERE/../../codec-src/MP4ImportCore.c" "$HERE/../../codec-src/AVCReorder.c" || exit 1
P=0; T=0
md5s() { ffmpeg -v error -ignore_editlist 1 $3 -i "$1" -map 0:$2 $4 -fps_mode passthrough -f framemd5 - 2>/dev/null | grep -v '^#' | awk -F, '{gsub(/ /,"",$6); print $6}'; }
for f in "$M"/*; do
  b=$(basename "$f"); T=$((T+1))
  out=$("$W/ht" "$f" "$W/$b.mov" 2>&1); act=$(echo "$out" | sed -n 's/^ACTION //p')
  res=$(echo "$out" | sed -n 's/^RESULT //p')
  if [ "$act" != import ]; then echo "$b: $act ($res)"; [ "$res" = PASS ] && P=$((P+1)); continue; fi
  N=$(echo "$out" | sed -n 's/^NVALUE //p')
  md5s "$f" v "" "" > "$W/$b.vo"; md5s "$W/$b.mov" v "" "" > "$W/$b.vn"
  vo=$(wc -l < "$W/$b.vo"); vn=$(wc -l < "$W/$b.vn")
  # edit lists ignored on BOTH sides (the rewrite moves the edit; frame content is what is compared).
  # the N tail samples are 1-byte stubs ffmpeg cannot decode; compare the first vo frames
  head -n "$vo" "$W/$b.vn" > "$W/$b.vn2"
  if cmp -s "$W/$b.vo" "$W/$b.vn2"; then vok=1; else vok=0; fi
  ao=$(md5s "$f" a "" "-c copy" | md5sum); an=$(md5s "$W/$b.mov" a "" "-c copy" | md5sum)
  na=$(md5s "$f" a "" "-c copy" | wc -l)
  if [ "$ao" = "$an" ]; then aok=1; else aok=0; fi
  ok=FAIL; [ "$res" = PASS ] && [ $vok = 1 ] && [ $aok = 1 ] && ok=PASS && P=$((P+1))
  echo "$b: N=$N video frames orig $vo rebuilt $vn md5-equal $vok; audio packets $na equal $aok; core $res -> $ok"
done
echo "proof_a: $P/$T PASS"
