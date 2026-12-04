"""mp4craft.py: make the odd test files ffmpeg will not write.
  moov_end IN OUT   moov moved after mdat (no faststart); chunk offsets fixed
  co64 IN OUT       moov moved to the end AND every stco turned into co64
  trunc IN OUT N    first N bytes only
"""
import struct, sys
CONT = {b'moov', b'trak', b'mdia', b'minf', b'stbl', b'edts', b'dinf', b'mvex'}
def boxes(b, o, e):
    while o + 8 <= e:
        s, t = struct.unpack('>I4s', b[o:o+8]); h = 8
        if s == 1: s = struct.unpack('>Q', b[o+8:o+16])[0]; h = 16
        if s == 0: s = e - o
        yield o, s, h, t; o += s
def rewrite(b, o, e, delta, co64):
    out = b''
    for bo, s, h, t in boxes(b, o, e):
        if t in CONT:
            body = rewrite(b, bo + h, bo + s, delta, co64); out += struct.pack('>I4s', len(body) + 8, t) + body
        elif t == b'stco':
            n = struct.unpack('>I', b[bo+12:bo+16])[0]
            offs = [x + delta for x in struct.unpack('>%dI' % n, b[bo+16:bo+16+4*n])]
            if co64: out += struct.pack('>I4sII', 16 + 8*n, b'co64', 0, n) + struct.pack('>%dQ' % n, *offs)
            else: out += struct.pack('>I4sII', 16 + 4*n, b'stco', 0, n) + struct.pack('>%dI' % n, *offs)
        else: out += b[bo:bo+s]
    return out
def moov_end(b, co64=False):
    top = list(boxes(b, 0, len(b)))
    mo = [x for x in top if x[3] == b'moov'][0]
    mdat = [x for x in top if x[3] == b'mdat'][0]
    delta = -mo[1] if mo[0] < mdat[0] else 0
    rest = b[:mo[0]] + b[mo[0]+mo[1]:]
    body = rewrite(b, mo[0] + mo[2], mo[0] + mo[1], delta, co64)
    return rest + struct.pack('>I4s', len(body) + 8, b'moov') + body
if __name__ == '__main__':
    cmd, i, o = sys.argv[1:4]; b = open(i, 'rb').read()
    if cmd == 'trunc': open(o, 'wb').write(b[:int(sys.argv[4])])
    else: open(o, 'wb').write(moov_end(b, cmd == 'co64'))
