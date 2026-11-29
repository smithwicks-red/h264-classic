#!/bin/sh
# g3_suite.sh [WORK] -- v17f: the G3 mode proofs on the x86 host, AVCDecLib backend.
#   1. the "H264 G3 Mode" file and AltiVec decide G3 mode as documented (0/1/2/none x AltiVec)
#   2. the pixel-type list: 16-bit RGB first only in G3 mode and only for a 16-bit destination
#   3. the skip ladder against the simulated clock: G3 off and on, every case run twice
#      (deterministic), the schedule (call:level) printed; pictures of the P clip checked
#      against ffmpeg (pictures decoded without the loop filter are marked in the index);
#      G3 on at level 0 throughout must give exactly the G3-off pictures.
# v17g: jump classes (catch-up keeps the level, seek resets), section 4 = B decimation.
# Env: AVCLIB_X (AVCDecLib x86 relocatable). Needs ffmpeg with libx264, python3 + numpy.
set -u
W=${1:-./g3_work}; mkdir -p "$W"; W=$(cd "$W" && pwd)
HERE=$(cd "$(dirname "$0")" && pwd); OLD=$HERE/../decode_run
cd "$W"
sh "$HERE/build.sh" ./dr gcc -DH264_BACKEND_AVCDEC=1 "${AVCLIB_X:?}" 2> /dev/null || { echo "FAIL build"; exit 1; }
for c in "g3_640b high 2" "g3_640p main 0"; do
  set -- $c
  [ -f $1.samples ] && continue
  ffmpeg -hide_banner -loglevel error -y -f lavfi -i "testsrc2=size=640x480:rate=30:duration=20" \
    -c:v libx264 -profile:v $2 -pix_fmt yuv420p -g 60 -bf $3 -an $1.mp4
  python3 "$OLD/extract_samples.py" $1.mp4 $1.samples > /dev/null
  ffmpeg -v error -y -i $1.mp4 -f rawvideo -pix_fmt yuv420p $1.yuv
done
echo "---- 1. G3 mode decision (file content x AltiVec)"
for e in none 0 1 2; do for av in 0 1; do
  echo "file $e altivec $av: $(H264_HOST_G3MODE=$e H264_HOST_ALTIVEC=$av ./dr g3_640p.samples o.yuv --size 640 480 --mode poster --log --dst rgb16 --dst-out d.bin 2>&1 >/dev/null | grep -a 'G3 mode (17f): ON' | sed 's/.*ON/G3 ON/')"
done; done
echo "---- 1b. file content variants (v17f2 L4): BOM, blanks, CR, LF, empty, junk"
for hx in 31 310D 0D31 20093120 EFBBBF31 EFBBBF0D0A31 EFBBBF30 30 32 "" 78 EFBBBF EFBB; do
  echo "file bytes [$hx] altivec 1: $(H264_HOST_G3MODE_HEX=$hx H264_HOST_ALTIVEC=1 ./dr g3_640p.samples o.yuv --size 640 480 --mode poster --log --dst rgb16 --dst-out d.bin 2>&1 >/dev/null | grep -a 'file bytes read\|first significant\|G3 mode (17f): ON\|library AltiVec' | sed 's/.*(17f2*): //;s/.*G3 forced/G3 forced/' | tr '\n' ';')"
done
echo "---- 2. pixel types offered by PreDecompress"
for e in 0 1; do for f in rgb16 rgb32 2vuy y420; do
  echo "G3 $e, destination $f: $(H264_HOST_SHOWLIST=1 H264_HOST_G3MODE=$e ./dr g3_640p.samples o.yuv --size 640 480 --mode poster --dst $f --dst-out d.bin 2>&1 >/dev/null | grep offered | sed 's/.harness. //')"
done; done
echo "---- 3. skip ladder, simulated clock (decode ms, paint ms; 33.4 ms budget)"
CHK=$HERE/check.py
for c in g3_640b g3_640p; do
 for args in "22 3.4" "18 8" "22 12" "30 10 --sim-skipcost 0.67" "40 2 --sim-skipcost 0.5" "45 5 --sim-skipcost 0.67" "22 3.4 --seek-at 200 300" "22 12 --seek-at 150 300" "30 10 --sim-skipcost 0.67 --seek-at 200 300" "45 5 --sim-skipcost 0.67 --seek-at 250 100" "22 12 --seek-at 200 -100" "45 5 --sim-skipcost 0.67 --catchup 300 --seek-at 250 300"; do
  for g in 0 1; do
   H264_HOST_G3MODE=$g ./dr $c.samples o$g.yuv --size 640 480 --sim $args --index idx.txt --dst rgb16 --dst-out /dev/null > r.out 2>/dev/null
   H264_HOST_G3MODE=$g ./dr $c.samples o2.yuv --size 640 480 --sim $args --index idx2.txt --dst rgb16 --dst-out /dev/null > r2.out 2>/dev/null
   det=$(cmp -s r.out r2.out && cmp -s idx.txt idx2.txt && cmp -s o$g.yuv o2.yuv && echo same || echo DIFFERENT)
   if [ $c = g3_640p ]; then pics=$(python3 $CHK pics o$g.yuv $c.yuv 640 480 640 480 idx.txt); else pics="(B-frames: pictures checked by stage5/run_suite.sh)"; fi
   if [ $g = 1 ] && grep -q '^g3 level at end 0 max 0' r.out; then pics="$pics | level 0 throughout: pictures $(cmp -s o0.yuv o1.yuv && echo IDENTICAL || echo DIFFER) to G3 off"; fi
   echo "$c G3=$g sim $args | rerun $det | $(grep '^sim' r.out | sed 's/.*calls/calls/;s/ | late.*//') | $(grep -o 'late [0-9]*, blit skips [0-9]*' r.out) | $pics"
   grep '^g3' r.out | sed 's/^/      /'
  done
 done
done
echo "---- 4. v17g B decimation (L3) on the B clip: g3_bdrop.sh (needs the old dr for the 17f2 comparison: pass as 2nd arg there)"
sh "$HERE/g3_bdrop.sh" "$W"
