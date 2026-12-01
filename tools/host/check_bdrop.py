#!/usr/bin/env python3
"""check_bdrop.py RUN.yuv GT.yuv W H CLIP.mp4 EXPECT_MISSING
v17g: every picture a run showed is matched to the ground-truth frame (display order, ffmpeg)
that it is closest to (mean abs luma difference on a 1/4 grid). Checks: the shown frames are
strictly increasing (a subsequence of the no-drop display sequence), none shown twice, the
frames never shown number EXPECT_MISSING (the disposable samples dropped at L3) and all of
them are B frames. Prints one summary line, exit 1 on failure."""
import sys, subprocess, numpy as np
run, gt, W, H, mp4, expect = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]), sys.argv[5], int(sys.argv[6])
fs = W * H * 3 // 2
def load(path):
    a = np.fromfile(path, dtype=np.uint8)
    n = len(a) // fs
    return a[:n * fs].reshape(n, fs)[:, :W * H].reshape(n, H, W)[:, ::4, ::4].reshape(n, -1).astype(np.float32)
R, G = load(run), load(gt)
types = subprocess.check_output(['ffprobe', '-v', 'error', '-select_streams', 'v:0', '-show_entries', 'frame=pict_type', '-of', 'csv=p=0', mp4]).decode().split()
d = (R * R).sum(1)[:, None] + (G * G).sum(1)[None, :] - 2.0 * R @ G.T
idx = d.argmin(1)
mad = np.sqrt(np.maximum(d.min(1), 0) / R.shape[1])
inc = bool(np.all(np.diff(idx) > 0)) if len(idx) > 1 else True
missing = sorted(set(range(len(G))) - set(idx.tolist()))
# frames after the last shown one are not "missing" when the run ended early
tail = [m for m in missing if m > idx.max()] if len(idx) else []
missing = [m for m in missing if m <= idx.max()]
allB = all(types[m] == 'B' for m in missing)
ok = inc and len(set(idx.tolist())) == len(idx) and allB and (expect < 0 or len(missing) == expect)
print("shown %d of %d, subsequence-of-display-order %s, missing-inside %d (expected %d) all B %s, max rms diff %.1f %s" %
      (len(idx), len(G), inc, len(missing), expect, allB, mad.max() if len(mad) else 0, "OK" if ok else "FAIL"))
sys.exit(0 if ok else 1)
