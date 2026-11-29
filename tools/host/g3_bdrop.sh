#!/bin/sh
# g3_bdrop.sh WORK_DIR_WITH_dr_AND_g3_640b [OLD_DR] -- v17g step 4: B decimation (L3), host proof.
#  deterministic reruns; pictures shown = subsequence of the no-drop display sequence; the
#  missing ones are exactly the dropped disposable samples (and B frames); painted count vs 17f2.
set -u
W=${1:?}; OLD=${2:-}; HERE=$(cd "$(dirname "$0")" && pwd); cd "$W"
[ -f base.yuv ] || H264_HOST_G3MODE=0 ./dr g3_640b.samples base.yuv --size 640 480 --index base.txt --dst rgb16 --dst-out /dev/null > /dev/null 2>&1
echo "no-drop base: $(python3 -I $HERE/check_bdrop.py base.yuv g3_640b.yuv 640 480 g3_640b.mp4 0)"
for args in "55 8 --sim-skipcost 0.67" "70 8 --sim-skipcost 0.67" "45 12 --sim-skipcost 0.67" "30 8 --sim-skipcost 0.67" "22 3.4"; do
  H264_HOST_G3MODE=1 ./dr g3_640b.samples a.yuv --size 640 480 --sim $args --index ia.txt --dst rgb16 --dst-out /dev/null > a.out 2>/dev/null
  H264_HOST_G3MODE=1 ./dr g3_640b.samples b.yuv --size 640 480 --sim $args --index ib.txt --dst rgb16 --dst-out /dev/null > b.out 2>/dev/null
  det=$(cmp -s a.out b.out && cmp -s ia.txt ib.txt && cmp -s a.yuv b.yuv && echo same || echo DIFFERENT)
  drops=$(grep -o 'b-drops [0-9]*' a.out | awk '{print $2}')
  echo "17g G3 on, sim $args | rerun $det | $(grep '^sim' a.out | sed 's/.*calls/calls/;s/ | final.*//') | $(grep '^g3' a.out | sed 's/ | schedule.*//')"
  echo "      pictures: $(python3 -I $HERE/check_bdrop.py a.yuv g3_640b.yuv 640 480 g3_640b.mp4 -1)  (b-drops $drops)"
  if [ -n "$OLD" ]; then
    H264_HOST_G3MODE=1 $OLD g3_640b.samples c.yuv --size 640 480 --sim $args --index ic.txt --dst rgb16 --dst-out /dev/null > c.out 2>/dev/null
    echo "      17f2 G3 on same sim: $(grep '^sim' c.out | sed 's/.*calls/calls/;s/ | final.*//') | $(grep '^g3' c.out | sed 's/ | schedule.*//;s/ skip-pics.*//')"
  fi
done
