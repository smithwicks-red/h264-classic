"""rdly_check.py RESULTS_DIR FILE... -- host proof (c).
For each file: decode-order pts from ffprobe; the smallest fixed delay that works
(max over display position p of decodeIndex(p) - p, the same rule as AVCReorder);
ffprobe has_b_frames (= SPS max_num_reorder_frames for these x264 files); the N the
rewrite wrote (NVALUE from mp4i_hosttest); then a step-by-step model of the decoder's
v17b rdly loop (H264Codec.c ~5048: after each sample, while held > N take the lowest
POC): with Design A timing, the picture taken at call k is shown for sample k's time
slot, which is display slot k-N. PASS = every call k >= N shows display picture k-N,
none skipped, none shown twice."""
import json, subprocess, sys
def pts_list(f):
    j = json.loads(subprocess.check_output(['ffprobe', '-v', 'error', '-select_streams', 'v:0',
        '-show_entries', 'packet=pts,dts', '-show_entries', 'stream=has_b_frames', '-of', 'json', f]))
    return [int(p['pts']) for p in j['packets']], j['streams'][0].get('has_b_frames', 0)
def sim(pts, N):
    order = sorted(range(len(pts)), key=lambda i: pts[i])   # display slot -> decode index
    rank = {d: p for p, d in enumerate(order)}
    held, shown, bad = [], [], 0
    for k in range(len(pts) + N):            # N tail samples (1-byte stubs) flush the rest
        if k < len(pts): held.append(rank[k])
        while len(held) > N or (k >= len(pts) and held):
            held.sort(); p = held.pop(0); shown.append((k, p))
            if p != k - N: bad += 1
            break                            # one picture per call
    return bad, len(shown)
def need(pts):
    order = sorted(range(len(pts)), key=lambda i: pts[i])
    return max(0, max(d - p for p, d in enumerate(order)))
out_dir = sys.argv[1]
for f in sys.argv[2:]:
    import os; b = os.path.basename(f)
    nv = subprocess.check_output([os.path.join(out_dir, 'ht'), f]).decode()
    if 'ACTION import' not in nv: continue
    N = int([l for l in nv.splitlines() if l.startswith('NVALUE')][0].split()[1])
    pts, hb = pts_list(f)
    nn = need(pts)
    r = {n: sim(pts, n) for n in sorted({N, hb, nn})}
    s = '; '.join('N=%d: %d wrong of %d shown' % (n, v[0], v[1]) for n, v in r.items())
    print('%s: rdly N %d, needed %d, has_b_frames %d | %s | %s' % (b, N, nn, hb, s,
          'PASS' if N == nn and r[N][0] == 0 else 'FAIL'))
