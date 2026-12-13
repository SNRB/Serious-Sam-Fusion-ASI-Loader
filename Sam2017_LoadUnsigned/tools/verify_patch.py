"""Verify Sam2017_LoadUnsigned.asi against one or more executables, the same way
the plugin does at run time: for each in-scope site, scan .text for its
signature, require exactly one match, apply the patch to an in-memory copy and
disassemble the result. Read-only on the real files (needs objdump).

Usage:  python3 verify_patch.py <exe> [<exe> ...]
        SAM2017_BIN=<folder> python3 verify_patch.py      # scans *.exe there
"""
import os, sys, struct, subprocess, tempfile, re, glob
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
from pe import PE
from signatures import PATCHES, scan, module_scope

def dis1(raw, va):
    with tempfile.NamedTemporaryFile(suffix='.bin', delete=False) as f:
        f.write(raw); t = f.name
    try:
        out = subprocess.run(['objdump', '-D', '-b', 'binary', '-m', 'i386:x86-64', '-M', 'intel',
                              '--adjust-vma=%d' % va, t], capture_output=True).stdout.decode()
    finally:
        os.unlink(t)
    for l in out.splitlines():
        m = re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(.*)', l)
        if m and int(m.group(1), 16) == va:
            return m.group(3).strip()
    return '?'

def make_patch(pe, P, site):
    if P['kind'] == 'main':
        rel = struct.unpack('<i', pe.read(site + 5, 4))[0]
        return b'\xE9' + struct.pack('<i', rel + 4) + b'\x90\x90\x90\x90', site + 9 + rel
    if P['kind'] == 'flip':
        rel8 = pe.read(site + 1, 1)[0]
        return b'\xEB' + bytes([rel8]), site + 2 + rel8
    return b'\x90' * P['length'], None

def check(path):
    pe = PE(path); name = os.path.basename(path); scope = module_scope(name)
    print("\n=== %s  ts=0x%08X  %s ===" % (name, pe.timestamp, scope or 'UNKNOWN (plugin would do nothing)'))
    if not scope:
        return True
    ok = True
    for pname, P in PATCHES.items():
        if scope not in P['scope']:
            continue
        hits = scan(pe, P['sig'])
        if len(hits) != 1:
            print("  %-26s FAIL: %d matches (need exactly 1)" % (pname, len(hits))); ok = False; continue
        site = hits[0] + P['off']
        patch, tgt = make_patch(pe, P, site)
        win = bytearray(pe.read(site, 24)); win[:len(patch)] = patch
        txt = dis1(bytes(win), site)
        if P['kind'] in ('main', 'flip'):
            good = txt.startswith('jmp') and ('0x%x' % tgt in txt)
            # for 'main', the untouched je just above must share that target
            if P['kind'] == 'main':
                je = hits[0] + 10; je_t = je + 6 + struct.unpack('<i', pe.read(je + 2, 4))[0]
                good = good and je_t == tgt
            print("  %-26s @0x%-9X %-18s %s" % (pname, site, txt, 'OK' if good else 'FAIL'))
        else:
            good = all(b == 0x90 for b in win[:P['length']])
            print("  %-26s @0x%-9X NOP x%-2d           %s" % (pname, site, P['length'], 'OK' if good else 'FAIL'))
        ok &= good
    print("  ->", "OK" if ok else "FAIL")
    return ok

if __name__ == '__main__':
    args = sys.argv[1:]
    if not args and os.environ.get('SAM2017_BIN'):
        args = sorted(glob.glob(os.path.join(os.environ['SAM2017_BIN'], '*.exe')))
    if not args:
        print(__doc__); sys.exit(2)
    allok = True
    for p in args:
        allok &= check(p)
    print("\n", "ALL OK" if allok else "FAILURES", sep='')
    sys.exit(0 if allok else 1)
