"""Writes ../src/pkg_EditorScriptFunctions.h: the package of Sam2017_EditorScriptFunctions.asi for asi_plugin.c,
made from the feature's three prebuilt packages of the editors of 7 June 2019, 19 November 2026 and 27 November 2026
(pkg/*.pkg: the feature's source, sra.c, is not part of this folder).

The three packages hold the same image (the feature's code and data) linked for each editor: they differ only in its
references into the editor (rel32 calls and RIP-relative operands, listed as REL32_OUT fixups) and in the editor
places of the patch and check. Each reference's target in each editor is read from the packages (the instruction
that holds it decoded); every distinct target becomes a place the plugin finds by a pattern (sigmaker: of its own code
for a function, else of code that refers to it), and every function it uses is checked to be the same code as in
these editors (sam2017_sig.h sig_hash). The patch is the call to RegisterMetaData in the static initializer of the
stream that holds the script function edtConvertResourceToType: found through the editor's type descriptions. Needs
the sigkit of _PortTools (built with its build.sh) and the editor exes in SAM2017_EXES.
    python3 gen_pkg.py
"""
import os, sys, struct
HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(HERE, '..', '..', '_PortTools')
sys.path.insert(0, os.environ.get('SIGKIT', os.path.join(TOOLS, 'sigkit')))
sys.path.insert(0, os.path.join(TOOLS, 'pkg2'))
import sigmaker as sm
import metaread
from builds import exe, EDITORS
from pkgv1 import Pkg
import pkg2emit

PKGS = {'ed19': 'EditorScriptFunctions_editor_2019.pkg', 'ed26': 'EditorScriptFunctions_editor_2026.pkg',
        'ed27': 'EditorScriptFunctions_editor_2026b.pkg'}
RECORD = 'edtConvertResourceToType'


def decode_blob(p):
    """{field offset: (instruction offset, length, kind)} for the rel32 / RIP-relative fields of the image's code"""
    fields = {}
    for b, e, u in p.pdata:
        a = b
        while a < e:
            d = sm._lib.dec(bytes(p.blob[a:a + 15]), 15, sm._out)
            if not d:
                raise SystemExit('cannot decode the image at %#x' % a)
            o = list(sm._out)
            rel_off, rel_size, rip, disp_off = o[10], o[11], o[5], o[6]
            if rel_off >= 0 and rel_size == 4:
                fields[a + rel_off] = (a, d, 'branch')
            elif rip and disp_off >= 0:
                fields[a + disp_off] = (a, d, 'rip')
            a += d
    return fields


def main():
    B = [exe(t) for t in EDITORS]
    P = {e: Pkg(open(os.path.join(HERE, '..', 'pkg', PKGS[e.tag]), 'rb').read()) for e in B}
    p0 = P[B[0]]
    for e in B:
        p = P[e]
        assert (p.total, p.code_size, p.pdata_off, p.n_pdata, p.fixups) == (p0.total, p0.code_size, p0.pdata_off,
                                                                           p0.n_pdata, p0.fixups), e.tag
        assert len(p.patches) == 1 and p.patches[0]['kind'] == 1 and len(p.checks) == 1
    fields = decode_blob(p0)
    # every reference out of the image: its target in each editor
    refs = []                                    # (offset of the field, bytes after it to the instruction end, {exe: target rva})
    for off, kind in p0.fixups:
        if kind != 'rel32_out':
            continue
        if off not in fields:
            raise SystemExit('reference at %#x is not a decoded rel32 / RIP-relative field' % off)
        ia, il, what = fields[off]
        tail = ia + il - (off + 4)
        gt = {}
        for e in B:
            p = P[e]
            rel = struct.unpack_from('<i', p.blob, off)[0]
            gt[e] = p.nominal + ia + il + rel - e.base
        refs.append((off, tail, gt, what))
    # the images are the same apart from these and the pointers into themselves
    norm = {}
    for e in B:
        p = P[e]
        b = bytearray(p.blob)
        for off, kind in p.fixups:
            if kind == 'rel32_out':
                b[off:off + 4] = b'\0\0\0\0'
            elif kind == 'self64':
                struct.pack_into('<Q', b, off, struct.unpack_from('<Q', b, off)[0] - p.nominal)
            else:
                raise SystemExit('fixup kind %s' % kind)
        norm[e] = bytes(b)
    for e in B[1:]:
        diff = [i for i in range(p0.total) if norm[e][i] != norm[B[0]][i]]
        assert not diff, '%s: the image differs at %s' % (e.tag, ', '.join('%#x' % i for i in diff[:10]))
    # the image at the 2019 nominal address, the references zeroed (filled in at run time)
    blob = bytearray(p0.blob)
    for off, tail, gt, what in refs:
        blob[off:off + 4] = b'\0\0\0\0'
    # the places: one per distinct target
    targets = {}
    for off, tail, gt, what in refs:
        key = tuple(gt[e] for e in B)
        targets.setdefault(key, []).append((off, tail, what))
    syms, checks, names = [], [], {}
    rmd = {e: P[e].patches[0]['expect'] - e.base for e in B}
    for key, uses in sorted(targets.items()):
        gt = dict(zip(B, key))
        e0 = B[0]
        name = 'E_%X' % (key[0] + e0.base)
        f = e0.func_of(key[0])
        if e0.in_code(key[0]) and f and f[0] == key[0]:
            s = sm.func_sym(B, gt, name)
            checks.append(sm.function_check(B, gt, name, 'function %#x (2019)' % (key[0] + e0.base)))
            kind = 'function'
        elif e0.in_code(key[0]):
            s = sm.code_sym(B, gt, name)
            kind = 'code'
        else:
            s = sm.string_sym(B, gt, name) if all(32 <= c < 127 for c in e0.cstr(key[0])[:8]) and e0.cstr(key[0]) else \
                sm.ref_sym(B, gt, name)
            kind = 'data'
        syms.append(s)
        names[key] = name
        print('%-14s %-8s %d uses, %d pattern(s): %s' % (name, kind, len(uses), len(s['alts']), s['alts'][0]['hex'][:70]))
    # RegisterMetaData: the expected target of the patched call (and how the stream is found)
    if tuple(rmd[e] for e in B) in names:
        rmd_name = names[tuple(rmd[e] for e in B)]
    else:
        rmd_name = 'RegisterMetaData'
        syms.append(sm.func_sym(B, rmd, rmd_name))
        checks.append(sm.function_check(B, rmd, rmd_name, 'RegisterMetaData'))
    # the static initializer's call, through the type descriptions; it must be the package's patch site
    for e in B:
        M = metaread.Meta(e, rmd[e])
        at, st, f = M.one(1, 9, RECORD)
        st_, site, end = M.stream_of(at)
        assert site + e.base == P[e].patches[0]['site'], (e.tag, hex(site + e.base))
        assert P[e].checks[0]['va'] == site + e.base - 7 and P[e].checks[0]['len'] == 12
    sinit = {e: P[e].patches[0]['site'] - e.base for e in B}
    checks.append(sm.function_check(B, sinit, 'Sinit', 'the static initializer of the stream of %s' % RECORD))
    ext = [(off, 'rel32', names[tuple(gt[e] for e in B)], -(4 + tail)) for off, tail, gt, what in refs]
    fix = [(off, kind) for off, kind in p0.fixups if kind == 'self64']
    pk = P[B[0]].patches[0]
    pkg = dict(which='editor', flags=p0.flags, syms=syms,
               meta=[dict(name='Sinit', how='sinit', tag=1, kind=9, record=RECORD, rmd=rmd_name)],
               blob=bytes(blob), total=p0.total, code_size=p0.code_size, pdata_off=p0.pdata_off, n_pdata=p0.n_pdata,
               nominal=p0.nominal, fix=fix, ext=ext, check=checks,
               patch=[dict(kind='rel32', site='Sinit', expect=rmd_name, opcode=pk['opcode'], target=pk['target_off'],
                           what='static initializer: the editor script functions')])
    pkg2emit.emit(os.path.join(HERE, '..', 'src', 'pkg_EditorScriptFunctions.h'), 'EditorScriptFunctions', [pkg],
                  'Made from pkg/*.pkg by tools/gen_pkg.py.')
    print('%d places, %d references, %d checks' % (len(syms) + 1, len(ext), len(checks)))
    # the internal editor: is everything found there?
    ei = exe('edint')
    miss = [s['name'] for s in syms if sm.evaluate(ei, s)[1] != 1]
    print('internal editor: places not found exactly once:', miss)

main()
