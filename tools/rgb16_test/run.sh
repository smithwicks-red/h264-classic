#!/bin/sh
# run.sh [WORK] -- v17f2: prove CopyPlanarYUVToRGB16G3 bit-exact with CopyPlanarYUVToRGB16,
# x86 (both store paths) and, if powerpc-linux-gnu-gcc + qemu-ppc exist, 32-bit
# big-endian PowerPC (-mcpu=750) under qemu-ppc -cpu 750.
# v17f2: the alignment sanitizer is ON for the new writer (every 32/64-bit store must be
# aligned, also at odd origin x and rowBytes = 2 mod 4). The v14 reference is compiled in its
# own translation unit (rgb16_ref.c) with -fno-sanitize=alignment: it may store misaligned words.
set -u
HERE=$(cd "$(dirname "$0")" && pwd); W=${1:-./rgb16_work}; mkdir -p "$W"; cd "$W"
C=$HERE/../../codec-src/H264Codec.c
python3 -I "$HERE/extract.py" "$C" rgb16_new.inc new || exit 1
python3 -I "$HERE/extract.py" "$C" rgb16_ref.inc ref || exit 1
cp "$HERE/rgb16_types.h" "$HERE/rgb16_ref.c" "$HERE/rgb16_test.c" .
FAIL=0
t() { L=$1; shift; if "$@" > t.out 2>&1; then echo "PASS  $L: $(head -1 t.out) | $(tail -1 t.out)"; else echo "FAIL  $L: $(grep -m3 MISMATCH t.out) $(tail -1 t.out)"; FAIL=1; fi; }
for S in 0 1; do
  gcc -std=c89 -O2 -Wall -Wno-unused-function -fno-strict-aliasing -I. -DkH264RGB16Store64=$S -o t_x86_$S rgb16_test.c rgb16_ref.c || exit 1
  t "x86 store64=$S" ./t_x86_$S 600 1
  SAN="-fsanitize=address,undefined -fno-sanitize-recover=alignment"
  gcc -std=c89 -O1 -g $SAN -fno-strict-aliasing -I. -DkH264RGB16Store64=$S -c rgb16_test.c -o tn_$S.o 2>/dev/null && \
  gcc -std=c89 -O1 -g -fsanitize=address,undefined -fno-sanitize=alignment -fno-strict-aliasing -I. -c rgb16_ref.c -o tr_$S.o 2>/dev/null && \
  gcc -fsanitize=address,undefined tn_$S.o tr_$S.o -o t_asan_$S && \
    t "x86 ASan+UBSan (alignment ON for new writer) store64=$S" sh -c "./t_asan_$S 300 0 && ! grep -q 'runtime error' t.out"
  [ -x t_asan_$S ] || { echo "FAIL  sanitizer build store64=$S"; FAIL=1; }
done
if command -v powerpc-linux-gnu-gcc > /dev/null && command -v qemu-ppc > /dev/null; then
  for S in 0 1; do
    powerpc-linux-gnu-gcc -std=c89 -O2 -mcpu=750 -static -fno-strict-aliasing -I. -DkH264RGB16Store64=$S -o t_ppc_$S rgb16_test.c rgb16_ref.c || exit 1
    t "ppc750 BE qemu store64=$S" qemu-ppc -cpu 750 ./t_ppc_$S 600 ${CRSTEP:-1}
  done
else
  echo "NOTE  no powerpc-linux-gnu-gcc / qemu-ppc: big-endian leg skipped"
fi
[ $FAIL -eq 0 ] && echo "ALL PASSED" || echo "SOMETHING FAILED"
exit $FAIL
