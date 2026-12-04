#!/bin/sh
# make_media.sh -- rebuild tools/mp4import/media (p1_high_bf.mp4 is copied from the share, b29 MP4/)
set -e; mkdir -p "$(dirname "$0")/media"; cd "$(dirname "$0")/media"; F="ffmpeg -v error -y"
SRC="-f lavfi -i testsrc2=size=320x240:rate=25:duration=6 -f lavfi -i sine=frequency=440:duration=6"
$F -f lavfi -i testsrc2=size=320x240:rate=25:duration=5 -c:v libx264 -profile:v baseline -pix_fmt yuv420p base_noaudio.mp4
$F $SRC -c:v libx264 -profile:v main -pix_fmt yuv420p -c:a aac -b:a 96k -shortest main_aac.mp4
$F $SRC -c:v libx264 -profile:v high -pix_fmt yuv420p -x264-params bframes=3:b-pyramid=normal:b-adapt=0 -c:a aac -shortest high_pyr.mp4
$F $SRC -c:v libx264 -profile:v main -pix_fmt yuv420p -bf 2 -x264-params b-pyramid=none:b-adapt=0 -c:a aac -shortest -movflags +faststart main_bf_faststart.mp4
$F $SRC -c:v libx264 -profile:v high -pix_fmt yuv420p -g 20 -x264-params bframes=3:b-pyramid=normal:b-adapt=0 -c:a aac -shortest /tmp/k20.mp4
$F -ss 1.3 -i /tmp/k20.mp4 -c copy edit_trim.mp4
$F $SRC -c:v mpeg4 -q:v 5 -c:a aac -shortest mp4v_aac.mp4
$F -f lavfi -i sine=frequency=440:duration=4 -c:a aac audio_only.m4a
$F $SRC -c:v libx264 -pix_fmt yuv420p -c:a aac -shortest -movflags frag_keyframe+empty_moov frag.mp4
python3 -I ../mp4craft.py moov_end main_aac.mp4 moovend_main_aac.mp4
python3 -I ../mp4craft.py co64 high_pyr.mp4 co64_high_pyr.mp4
python3 -I ../mp4craft.py trunc main_aac.mp4 trunc_moov.mp4 3000
