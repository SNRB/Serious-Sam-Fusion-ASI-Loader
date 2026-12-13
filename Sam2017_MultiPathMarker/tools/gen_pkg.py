"""Writes ../src/pkg_<Feature>.h: the package of a feature (CellShaded or MultiPathMarker) for asi_plugin.c, one for the
editor and one for the game, each for every build of that program whose code is the same where the feature uses it.

The feature (src/cs.c or src/mpm.c) is compiled once and linked at a nominal address above the program, in the same
layout as before (copied functions first, then code, read-only data, unwind data, function table, then data), but its
references into the program are not resolved: they become references to places the plugin finds in the running
program. The places, their patterns and checks come from the configurations of the six known builds (cfg/*.json: the
program addresses of the editor and the game of 7 June 2019, 19 November 2026 and 27 November 2026):
  - every program symbol the feature's code refers to (cfg "symbols"): a pattern of its own code (a function) or of
    code that refers to it (data), found exactly once in each of the three builds of that program; every function
    among them is checked to be the same code (the hash of the whole function, addresses left out);
  - the vtables copied into the image (cfg "vtable_fills" and the base vtables of MultiPathMarker): copied in the
    running program, where the image has 0;
  - the function copied into the image (cfg "clones", CellShaded's copy of the Standard shader's render function):
    copied in the running program and relocated there, its redirected references found as places, its unwind data
    from the build of 2019 (the function is checked to be the same code, its function entries the same);
  - the patches: vtable entries (a vtable found by the code that refers to it, + the entry's offset), calls (the call
    site found by the code around it), the static initializer of the stream that holds a class (found through the
    program's type descriptions): each with the value it must hold before, a place.
Needs clang (LLVM 18), the sigkit of _PortTools (built with its build.sh) and the six exes in SAM2017_EXES.
    python3 tools/gen_pkg.py <CellShaded | MultiPathMarker>
"""
import sys, os, struct, json, subprocess, re
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, '..')
PORT = os.path.join(ROOT, '..', '_PortTools')
sys.path.insert(0, HERE)
sys.path.insert(0, os.environ.get('SIGKIT', os.path.join(PORT, 'sigkit')))
sys.path.insert(0, os.path.join(PORT, 'pkg2'))
from coff_link import Obj, align, IMAGE_SCN_CNT_CODE, IMAGE_SCN_LNK_REMOVE, IMAGE_SCN_MEM_WRITE
from patch_exe3 import PEFile, u32, u64
from patch_exe5 import Clone, H
import sigmaker as sm
import metaread
from places import Places
from builds import exe as build_exe, EDITORS, GAMES
import pkg2emit

FLAG_PRE_CRT = 1
SRC = os.path.join(ROOT, 'src')
FEATURES = {
    'MultiPathMarker': dict(src=os.path.join(SRC, 'mpm.c'), prefixes=('MPM_', 'g_PropsVtbl', 'g_EntityVtbl'), slot=0),
    'CellShaded': dict(src=os.path.join(SRC, 'cs.c'), prefixes=('CS_', 'g_CS', 'g_cs'), slot=2,
                       embed=('CellShadedShader.psh',)),
}
# all prefixes of the features the configurations describe (an entry belongs to one of them)
ALL_PREFIXES = {'MultiPathMarker': ('MPM_', 'g_PropsVtbl', 'g_EntityVtbl'), 'EditorScriptFunctions': ('SRA_',),
                'CellShaded': ('CS_', 'g_CS', 'g_cs'), 'MultiSpawnerOrder': ('MS_', 'g_ms', 's_ms')}
PROGRAMS = {'editor': (EDITORS, ('editor5', 'editor26', 'editor26b')),
            'game': (GAMES, ('unrestricted5', 'unrestricted26', 'unrestricted26b'))}
CFLAGS = ['--target=x86_64-pc-windows-msvc', '-O2', '-fno-builtin', '-I' + SRC]
# the record whose stream a static initializer hook takes over (the hook's "what" names it first)
SINIT_RECORD = {'MPM_RegisterMeta': 'CPathMarkerProperties'}


def owner(name):
    for f, p in ALL_PREFIXES.items():
        if name.startswith(p):
            return f
    raise KeyError('no feature owns %s' % name)


def split_cfg(cfg, feature):
    out = dict(symbols=cfg['symbols'], vtable_patches=[], call_patches=[], sinit_hooks=[], vtable_fills=[], clones=[])
    for k in ('vtable_patches', 'call_patches', 'sinit_hooks'):
        out[k] = [e for e in cfg.get(k, []) if owner(e['to']) == feature]
    for k in ('vtable_fills', 'clones'):
        out[k] = [e for e in cfg.get(k, []) if owner(e['sym']) == feature]
    assert not [e for e in cfg.get('data_patches', []) if owner(e['sym']) == feature]
    if 'base_props_vtbl' in cfg and owner('g_PropsVtbl') == feature:
        out['vtable_fills'] += [dict(sym='g_PropsVtbl', base=cfg['base_props_vtbl'], n=cfg['props_vtbl_entries']),
                                dict(sym='g_EntityVtbl', base=cfg['base_entity_vtbl'], n=cfg['entity_vtbl_entries'])]
    return out


def embed_text(src, dst):
    text = open(src, 'rb').read().decode('ascii')
    assert '\\' not in text and '\r' not in text and '\0' not in text and '??' not in text
    lines = text.split('\n')
    if text.endswith('\n'):
        lines.pop()
    out = ['"%s\\n"' % line.replace('"', '\\"') for line in lines]
    if not text.endswith('\n'):
        out[-1] = out[-1][:-3] + '"'
    open(dst, 'w').write('\n'.join(out) + '\n')


def compile_obj(feature, objdir):
    fd = FEATURES[feature]
    obj = os.path.join(objdir, feature + '.obj')
    for name in fd.get('embed', ()):
        embed_text(os.path.join(os.path.dirname(fd['src']), name), os.path.join(objdir, name + '.inc'))
    subprocess.check_call(['clang'] + CFLAGS + ['-I' + os.path.abspath(objdir), '-c', fd['src'], '-o', obj])
    return open(obj, 'rb').read()


def link(obj_bytes, va_code, va_data, rva_base, internal):
    """the feature linked: code at va_code, data at va_data; internal: {symbol: address} of the image's own symbols
    that are not in the object (the copied functions). References to anything else are left 0 and listed."""
    o = Obj(obj_bytes)
    code_secs, ro_secs, data_secs, pdata_secs = [], [], [], []
    for s in o.sections:
        n, ch = s['name'], s['ch']
        if ch & IMAGE_SCN_LNK_REMOVE or n.startswith('.debug') or n in ('.drectve', '.llvm_addrsig') or n.startswith('.llvm'):
            continue
        if n.startswith('.pdata'):
            pdata_secs.append(s)
        elif ch & IMAGE_SCN_CNT_CODE:
            code_secs.append(s)
        elif ch & IMAGE_SCN_MEM_WRITE:
            data_secs.append(s)
        else:
            ro_secs.append(s)
    addr = {}
    cur = va_code
    for s in code_secs + ro_secs:
        cur = align(cur, max(s['align'], 4))
        addr[s['idx']] = cur
        cur += s['size']
    code_end = cur
    cur = va_data
    for s in data_secs:
        cur = align(cur, max(s['align'], 8))
        addr[s['idx']] = cur
        cur += s['size']
    data_end = cur
    fixups, ext = [], []

    def resolve(si):
        sym = o.symbols[si]
        if sym['sec'] > 0:
            return addr[sym['sec']] + sym['value'], None
        if sym['sec'] == -1:
            return sym['value'], None
        if sym['name'] in internal:
            return internal[sym['name']], None
        if sym['name'] == '_fltused':
            return 0, None
        return None, sym['name']

    def apply(sec, base_va, record):
        buf = sec['data']
        for rva, si, typ in sec['relocs']:
            S, name = resolve(si)
            P = base_va + rva
            if typ == 1:                                   # ADDR64
                A = struct.unpack_from('<q', buf, rva)[0]
                if name is not None:
                    assert record
                    struct.pack_into('<Q', buf, rva, 0)
                    ext.append((P, 'abs64', name, A))
                else:
                    struct.pack_into('<Q', buf, rva, (S + A) & 0xffffffffffffffff)
                    if record and S:
                        fixups.append((P, 'self64'))
            elif typ == 3:                                 # ADDR32NB
                assert name is None, 'ADDR32NB to %s outside the image' % name
                A = struct.unpack_from('<i', buf, rva)[0]
                v = S + A - rva_base
                assert 0 <= v < 1 << 31
                struct.pack_into('<I', buf, rva, v)
            elif 4 <= typ <= 9:                            # REL32, REL32_1..5
                k = typ - 4
                A = struct.unpack_from('<i', buf, rva)[0]
                if name is not None:
                    assert record
                    struct.pack_into('<i', buf, rva, 0)
                    ext.append((P, 'rel32', name, A - 4 - k))
                else:
                    v = S + A - (P + 4 + k)
                    assert -(1 << 31) <= v < (1 << 31)
                    struct.pack_into('<i', buf, rva, v)
            else:
                raise ValueError('unsupported reloc type %d in %s' % (typ, sec['name']))

    for s in code_secs + ro_secs + data_secs:
        apply(s, addr[s['idx']], True)
    for s in pdata_secs:
        apply(s, 0, False)
    code = bytearray(code_end - va_code)
    for s in code_secs + ro_secs:
        off = addr[s['idx']] - va_code
        code[off:off + s['size']] = s['data']
    data = bytearray(data_end - va_data)
    for s in data_secs:
        off = addr[s['idx']] - va_data
        data[off:off + s['size']] = s['data']
    pdata = []
    for s in pdata_secs:
        b = s['data']
        for i in range(0, len(b), 12):
            pdata.append(struct.unpack_from('<III', b, i))
    syms = {}
    for si, sym in o.symbols.items():
        if sym['sec'] > 0 and sym['sec'] in addr and sym['cls'] in (2, 3) and sym['name']:
            syms.setdefault(sym['name'], addr[sym['sec']] + sym['value'])
    return dict(code=code, data=data, pdata=pdata, symbols=syms, fixups=fixups, ext=ext)


def build(feature, program, obj):
    tags, cfgnames = PROGRAMS[program]
    B = [build_exe(t) for t in tags]
    cfgs = [split_cfg(json.load(open(os.path.join(ROOT, 'cfg', c + '.json'))), feature) for c in cfgnames]
    pes = [PEFile(open(e.path, 'rb').read()) for e in B]
    c0, pe0, e0 = cfgs[0], pes[0], B[0]
    for c in cfgs[1:]:
        assert [(x['sym'], x['n']) for x in c['vtable_fills']] == [(x['sym'], x['n']) for x in c0['vtable_fills']]
        assert [(x['sym'], x['size']) for x in c['clones']] == [(x['sym'], x['size']) for x in c0['clones']]
        assert [(x['to'], x['what']) for x in c['vtable_patches']] == [(x['to'], x['what']) for x in c0['vtable_patches']]
        assert [(x['to'], x['opcode']) for x in c['call_patches']] == [(x['to'], x['opcode']) for x in c0['call_patches']]
        assert [x['to'] for x in c['sinit_hooks']] == [x['to'] for x in c0['sinit_hooks']]
    def gt_of(values):
        return {e: H(v) - e.base for e, v in zip(B, values)}
    places = Places(B, gt_of([c['symbols']['eng_meta_register'] for c in cfgs]))

    # ---- layout (as build_pkg.py: copied functions first), from the build of 2019
    nominal = align(pe0.image_base + pe0.size_of_image, 0x10000) + FEATURES[feature]['slot'] * 0x100000
    clones = [Clone(pe0, e0.path, c) for c in c0['clones']]
    internal, clone_va = {}, {}
    cur = nominal
    for c in clones:
        clone_va[c.sym] = internal[c.sym] = cur
        cur = align(cur + c.size, 16)
    code_va = cur
    probe = link(obj, code_va, code_va + 0x4000000, nominal, dict(internal))
    code_size = len(probe['code'])
    unwind_off = align(code_va - nominal + code_size, 16)
    unwind_total = sum(align(c.unwind_size, 4) for c in clones)
    pdata_off = align(unwind_off + unwind_total, 16)
    n_pdata = len(probe['pdata']) + sum(len(c.pdata) for c in clones)
    a_size = pdata_off + 12 * n_pdata
    data_off = align(a_size, 0x1000)
    data_size = len(probe['data'])
    total = data_off + max(align(data_size, 0x1000), 0x1000)
    res = link(obj, code_va, nominal + data_off, nominal, internal)
    code, data = res['code'], res['data']
    syms = dict(res['symbols'])
    syms.update(clone_va)
    blob = bytearray(total)
    blob[code_va - nominal:code_va - nominal + code_size] = code
    blob[data_off:data_off + data_size] = data
    fix = [(va - nominal, k) for va, k in res['fixups']]
    def blob_off(va):
        return va - nominal

    # ---- vtables copied into the image (where it holds 0): copied in the running program
    fill = []
    for i, vf in enumerate(c0['vtable_fills']):
        gt = gt_of([c['vtable_fills'][i]['base'] for c in cfgs])
        name = places.data_ref(gt, 'vtbl_' + vf['sym'])
        fill.append((blob_off(syms[vf['sym']]), name, vf['n']))
        places.checks.append(sm.region_check(B, gt, 0, 8 * vf['n'], name, 'the vtable copied into %s' % vf['sym']))

    # ---- the references into the program: the cfg symbols of each build
    ext = []
    for va, kind, name, add in res['ext']:
        gt = gt_of([c['symbols'][name] for c in cfgs])
        ext.append((blob_off(va), kind, places.get(name, gt), add))

    # ---- the copied functions: copied and relocated in the running program; unwind data from the build of 2019
    pdata_all = list(res['pdata'])
    clone_desc = []
    uw = nominal + unwind_off
    for ci, c in enumerate(clones):
        cfgc = [cc['clones'][ci] for cc in cfgs]
        gt = gt_of([x['start'] for x in cfgc])
        fname = places.get(c.sym + '_source', gt, check_function=False)
        places.check_function(gt, fname, 'the function copied to %s' % c.sym)
        cf = []
        cbytes, ubytes, pd, rep = c.build(clone_va[c.sym], {**dict((n, a) for n, a in syms.items())}, uw,
                                         rva_base=nominal, fixups=cf, is_internal=lambda a: nominal <= a < nominal + total)
        blob[uw - nominal:uw - nominal + len(ubytes)] = ubytes
        uw += align(len(ubytes), 4)
        pdata_all += pd
        # its function entries (offsets in the function), the same in every build
        start0 = H(cfgc[0]['start'])
        ents = [(b + e0.base - start0, en + e0.base - start0) for b, en, u in c.entries]
        for e, pe, x in zip(B, pes, cfgc):
            cl = Clone(pe, e.path, x)
            assert [(b + e.base - H(x['start']), en + e.base - H(x['start'])) for b, en, u in cl.entries] == ents, e.tag
            # the same unwind data (apart from the chained entries' addresses)
            assert [blk[:-12] if fl & 4 else blk for u, blk, fl in cl.unwind] == \
                   [blk[:-12] if fl & 4 else blk for u, blk, fl in c.unwind], (e.tag, 'unwind data of %s' % c.sym)
        redirect = []
        for addr0, to in sorted(cfgc[0]['redirect'].items()):
            gts = gt_of([[a for a, t in x['redirect'].items() if t == to][0] for x in cfgc])
            redirect.append((places.get('redirect_' + to, gts, check_function=False), blob_off(syms[to])))
        replace = []
        for k, (va_r, old, new) in enumerate(cfgc[0]['replace']):
            for x in cfgc:
                assert H(x['replace'][k][0]) - H(x['start']) == H(va_r) - start0
            replace.append((H(va_r) - start0, bytes.fromhex(old), bytes.fromhex(new)))
        clone_desc.append(dict(place=fname, off=clone_va[c.sym] - nominal, size=c.size, entries=ents, redirect=redirect,
                               replace=replace, what=c.cfg.get('what', c.sym)))
    pdata_all.sort()
    for i, (b, e, u) in enumerate(pdata_all):
        assert b < e <= unwind_off + unwind_total and u < a_size
        if i:
            assert pdata_all[i - 1][1] <= b
        struct.pack_into('<III', blob, pdata_off + 12 * i, b, e, u)

    # ---- the patches to the program
    patches = []
    rmd = None
    for i, x in enumerate(c0['vtable_patches']):
        xs = [c['vtable_patches'][i] for c in cfgs]
        m = re.search(r'vtbl\[(\d+)\]', x['what'])
        slot = int(m.group(1))
        vt = gt_of([H(y['at']) - 8 * slot for y in xs])
        vname = places.data_ref(vt, 'vtbl_%x' % (H(x['at']) - 8 * slot)) \
            if tuple(vt[e] for e in B) not in places.by_gt else places.by_gt[tuple(vt[e] for e in B)]
        expect = places.get('vfn_%x' % H(x['expect']), gt_of([y['expect'] for y in xs]))
        for e, y in zip(B, xs):
            assert e.u64(H(y['at']) - e.base) == H(y['expect']), (e.tag, y['at'])
        patches.append(dict(kind='abs64', site=vname, site_off=8 * slot, expect=expect, target=blob_off(syms[x['to']]),
                            what=x['what']))
    for i, x in enumerate(c0['call_patches']):
        xs = [c['call_patches'][i] for c in cfgs]
        gt = gt_of([y['at'] for y in xs])
        site = places.add(sm.code_sym(B, gt, 'call_%x' % H(x['at'])), gt)
        places.check_function(gt, site, 'the function that calls at %s' % site)
        expect = places.get('fn_%x' % H(x['expect']), gt_of([y['expect'] for y in xs]))
        patches.append(dict(kind='rel32', site=site, expect=expect, opcode=H(x['opcode']), target=blob_off(syms[x['to']]),
                            what=x['what']))
    meta = places.meta
    for i, x in enumerate(c0['sinit_hooks']):
        xs = [c['sinit_hooks'][i] for c in cfgs]
        rmd = places.rmd_place()
        record = SINIT_RECORD[x['to']]
        for e, y, c in zip(B, xs, cfgs):
            M = metaread.Meta(e, H(c['symbols']['eng_meta_register']) - e.base)
            at, st, f = M.klass(record)
            assert M.stream_of(at)[1] + e.base == H(y['at']), (e.tag, record)
        name = 'sinit_' + record
        meta.append(dict(name=name, how='sinit', tag=1, kind=5, record=record, rmd=rmd))
        places.check_function(gt_of([y['at'] for y in xs]), name, 'the static initializer of %s' % record)
        patches.append(dict(kind='rel32', site=name, expect=rmd, opcode=0xE8, target=blob_off(syms[x['to']]),
                            what='static initializer: ' + x['what']))
    print('%s %s: image %#x bytes at %#x, %d places, %d references, %d fixups, %d fills, %d copied functions, '
          '%d patches, %d checks' % (feature, program, total, nominal, len(places.syms) + len(meta), len(ext), len(fix),
                                     len(fill), len(clone_desc), len(patches), len(places.checks)))
    return dict(which=program, flags=FLAG_PRE_CRT if c0['sinit_hooks'] else 0, syms=places.syms, meta=meta,
                blob=bytes(blob), total=total, code_size=data_off, pdata_off=pdata_off, n_pdata=len(pdata_all),
                nominal=nominal, fix=fix, ext=ext, fill=fill, clone=clone_desc, check=places.checks, patch=patches)


def main():
    feature = sys.argv[1]
    objdir = os.path.join(ROOT, 'out', 'obj')
    os.makedirs(objdir, exist_ok=True)
    obj = compile_obj(feature, objdir)
    pkgs = [build(feature, p, obj) for p in ('editor', 'game')]
    pkg2emit.emit(os.path.join(SRC, 'pkg_%s.h' % feature), feature, pkgs,
                  'Made by tools/gen_pkg.py from src/ and cfg/ (the six known builds).')
    # the internal editor of 2022, as a build the patterns were not made from
    ei = build_exe('edint')
    miss = [s['name'] for s in pkgs[0]['syms'] if sm.evaluate(ei, s)[1] != 1]
    print('internal editor: places not found exactly once:', miss)


if __name__ == '__main__':
    main()
