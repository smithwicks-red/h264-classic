"""
make_onefile.py PEF OUTDIR [NAME] [INFO]

Turn CodeWarrior's shared-library output (the data fork of "H264 Decoder")
into a ONE-FILE QuickTime component, layout B1 (Session 14, 11 Nov 2026,
tested at boot in the VM):

  'thng' 256  extended template, registration flags 9
              (componentHasMultiplePlatforms | componentDoAutoVersion),
              version 0x00010000 (env H264_THNG_VERSION overrides, e.g. 0x00010010 for 16t), one platform entry:
              flags 0, code 'cdec' 256, platform 2 (PowerPC)
  'STR ' 256  name, 'STR ' 257 info
  'cdec' 256  the PEF container with its loader header's main symbol set
              to H264CodecComponentDispatchRD (a RoutineDescriptor, found
              in the export table, so any build works)
  empty data fork, type 'thng'

h264-classic 1.1 (job I1): if the PEF exports H264OneFileDispatchRD (MP4Import.c),
main is set to IT and three importer components are added, all on the same 'cdec' 256:

  'thng' 257  'eat ' 'mpg4' wY9H   (file type)       } flags H264_EAT_FLAGS (default
  'thng' 258  'eat ' 'MP4 ' wY9H   (extension .mp4)  }  0x80244E0A; extension variants
  'thng' 259  'eat ' 'M4V ' wY9H   (extension .m4v)  }  | 0x1000 = 0x80245E0A)
              registration flags 11 (9 | componentWantsUnregister), version H264_EAT_VERSION (0x00010100)
  'STR ' 258  importer name, 'STR ' 259 importer info
A PEF without that export gets the 1.0 layout unchanged (decoder only).

Writes NAME, NAME.rdump, NAME.idump (the share's format, which
macpack.load_from_share reads) and NAME.hqx into OUTDIR.
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import macpack

def find_export(pef, want):
    nsec = struct.unpack('>H', pef[32:34])[0]
    L = None
    for i in range(nsec):
        o = 40 + 28 * i
        if pef[o + 24] == 4:
            L = struct.unpack('>I', pef[o + 20:o + 24])[0]
    (mainSec, mainOff, initSec, initOff, termSec, termOff, nLibs, nImp, nRelSec,
     relInstrOff, strOff, hashOff, hashPow, nExp) = struct.unpack('>iIiIiIIIIIIIII', pef[L:L + 56])
    keyTab = L + hashOff + 4 * (1 << hashPow)
    symTab = keyTab + 4 * nExp
    for i in range(nExp):
        ln = struct.unpack('>I', pef[keyTab + 4 * i:keyTab + 4 * i + 4])[0] >> 16
        cn, val, sec = struct.unpack('>IIh', pef[symTab + 10 * i:symTab + 10 * i + 10])
        s = L + strOff + (cn & 0xFFFFFF)
        if pef[s:s + ln] == want:
            return L, sec, val, cn >> 24
    raise SystemExit('export %r not found' % want)

def hexblock(b):
    out = []
    for i in range(0, len(b), 16):
        h = b[i:i + 16].hex().upper()
        out.append('\t$"%s"' % ' '.join(h[j:j + 4] for j in range(0, len(h), 4)))
    return '\n'.join(out)

def res(t, i, b):
    return "data '%s' (%d) {\n%s\n};\n\n" % (t, i, hexblock(b))

def pstr(s):
    b = s.encode('mac_roman')
    return bytes([len(b)]) + b

# ComponentDescription.componentFlags bits (QuickTimeComponents.h / Components.h,
# UNVERIFIED -- from memory; check against UI 3.4.1 and against Apple's own importer's
# flags, which GetComponentInfo shows in the VM):
canMovieImportFiles = 1 << 1
canMovieImportValidateFile = 1 << 9
canMovieImportInPlace = 1 << 11
movieImportSubTypeIsFileExtension = 1 << 12
canMovieImportDataReferences = 1 << 18
canMovieImportValidateDataReferences = 1 << 21
cmpWantsRegisterMessage = 1 << 31
bit3 = 1 << 3                     # canMovieExportHandles by name; Apple's importer sets it
dontRegisterWithEasyOpen = 1 << 10
hasMovieImportMIMEList = 1 << 14
# Fix round 1 (L3): Apple's own importer, from the VM census: 'mpg4' 0x00244C0A,
# 'MP4 ' 0x00245C0A. Ours = Apple's bits + canMovieImportValidateFile (we implement
# Validate; Apple's returns badComponentSelector) + cmpWantsRegisterMessage.
APPLE_MPG4_FLAGS = 0x00244C0A
EAT_FLAGS = APPLE_MPG4_FLAGS | canMovieImportValidateFile | cmpWantsRegisterMessage   # 0x80244E0A
assert APPLE_MPG4_FLAGS == (canMovieImportFiles | bit3 | dontRegisterWithEasyOpen | canMovieImportInPlace |
                            hasMovieImportMIMEList | canMovieImportDataReferences |
                            canMovieImportValidateDataReferences)
componentDoAutoVersion, componentWantsUnregister, componentHasMultiplePlatforms = 1, 2, 8

def thng(ctype, sub, flags, name_id, info_id, version, regflags):
    """extended 'thng', one platform entry (PowerPC, 'cdec' 256); the platform entry
    repeats componentFlags because with componentHasMultiplePlatforms the Component
    Manager takes the flags from the platform entry (UNVERIFIED; 1.0 had 0 in both)."""
    t = (ctype + sub + b'wY9H' + struct.pack('>II', flags, 0) +
         b'cdec' + struct.pack('>h', 256) +
         b'STR ' + struct.pack('>h', name_id) + b'STR ' + struct.pack('>h', info_id) +
         b'\0\0\0\0' + struct.pack('>h', 0) +
         struct.pack('>IihI', version, regflags, 0, 1) +
         struct.pack('>I', flags) + b'cdec' + struct.pack('>hh', 256, 2))
    assert len(t) == 70
    return t

EAT_VERSION = 0x00010100        # fix round 1 (M4): = MP4Import.h kMP4IVersion

def all_thngs(importer, version, eat_flags=None, eat_version=EAT_VERSION):
    out = [(256, thng(b'imdc', b'avc1', 0, 256, 257, version, componentHasMultiplePlatforms | componentDoAutoVersion))]
    if importer:
        f = EAT_FLAGS if eat_flags is None else eat_flags
        reg = componentHasMultiplePlatforms | componentDoAutoVersion | componentWantsUnregister
        out += [(257, thng(b'eat ', b'mpg4', f, 258, 259, eat_version, reg)),
                (258, thng(b'eat ', b'MP4 ', f | movieImportSubTypeIsFileExtension, 258, 259, eat_version, reg)),
                (259, thng(b'eat ', b'M4V ', f | movieImportSubTypeIsFileExtension, 258, 259, eat_version, reg))]
    return out

def main(pefpath, outdir, name='H264 Decoder',
         info='H.264/AVC Baseline decoder for QuickTime, powered by h264bsd. '
              'Homebrew port for Mac OS 9.2.2 / PowerPC.'):
    pef = bytearray(open(pefpath, 'rb').read())
    assert pef[:12] == b'Joy!peffpwpc', 'not a PowerPC PEF'
    try:
        L, sec, val, cls = find_export(pef, b'H264OneFileDispatchRD')
        importer = True
    except SystemExit:
        L, sec, val, cls = find_export(pef, b'H264CodecComponentDispatchRD')
        importer = False
    assert cls == 1, 'the RoutineDescriptor should be a data symbol'
    struct.pack_into('>iI', pef, L, sec, val)
    version = int(os.environ.get('H264_THNG_VERSION', '0x00010000'), 16)
    ef = os.environ.get('H264_EAT_FLAGS')
    ev = int(os.environ.get('H264_EAT_VERSION', '0x00010100'), 16)
    thngs = all_thngs(importer, version, int(ef, 16) if ef else None, ev)
    os.makedirs(outdir, exist_ok=True)
    base = os.path.join(outdir, name)
    open(base, 'wb').close()
    with open(base + '.rdump', 'w') as f:
        f.write(''.join(res('thng', i, t) for i, t in thngs) +
                res('STR ', 256, pstr('H.264 (Software)')) + res('STR ', 257, pstr(info)) +
                (res('STR ', 258, pstr('MPEG-4 (H.264) Importer')) +
                 res('STR ', 259, pstr('Opens H.264 .mp4/.m4v files; other MPEG-4 files go to '
                                       "Apple's importer.")) if importer else '') +
                res('cdec', 256, bytes(pef)))
    with open(base + '.idump', 'w') as f:
        f.write('thng????\n')
    mf = macpack.load_from_share(base)
    with open(base + '.hqx', 'wb') as f:
        f.write(macpack.binhex(mf))
    print('%s: main = %s, section %d offset 0x%X; %d thng; resource fork %d bytes' %
          (name, 'H264OneFileDispatchRD' if importer else 'H264CodecComponentDispatchRD', sec, val, len(thngs), len(mf.rsrc)))

if __name__ == '__main__':
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    main(*sys.argv[1:])
