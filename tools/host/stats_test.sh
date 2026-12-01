#!/bin/sh
# stats_test.sh [WORK] -- v17f2 L3 host test of the 64-bit-safe statistics helpers (x86-64, and ppc32 under qemu if present)
HERE=$(cd "$(dirname "$0")" && pwd); W=${1:-./stats_work}; mkdir -p "$W"; cd "$W"
sed -n '/BEGIN stats64/,/END stats64/p' "$HERE/../../codec-src/H264Codec.c" > stats64.inc
gcc -std=c89 -O1 -Wall -fsanitize=undefined -I. -o st_x86 "$HERE/stats_test.c" || exit 1
./st_x86 | tail -1
if command -v powerpc-linux-gnu-gcc >/dev/null && command -v qemu-ppc >/dev/null; then
  powerpc-linux-gnu-gcc -std=gnu99 -O1 -static -I. -o st_ppc "$HERE/stats_test.c" && qemu-ppc -cpu 750 ./st_ppc | tail -1
fi
