"""Writes ../src/sigs.h: what Sam2017_MultiSpawnerOrder looks for in the running program.

The plugin finds in whatever build runs:
  - by patterns of their code (sam2017_sig.h; each found exactly once in each of the six known builds and leading to
    the right place there): RegisterMetaData, HandleToPtr, PtrToHandle, the warning function and its message, the
    Multi spawner's original GetTemplate and the template provider's GetTemplate it calls, the vtables of
    CMultiSpawnerProperties, CMultiSpawnerEntity and CSpawnerEntity (by the code that sets them), and the four
    places it changes (the three constructions of CMultiSpawnerProperties, the end of CSpawnerEntity's constructor) -
    the bytes it changes left out of the patterns, so that a place changed by something else is still found and
    reported as such;
  - the hashes of the whole functions it calls or changes (sig_hash: the addresses that differ between builds left
    out): the same code as in those builds;
  - through the program's type descriptions (sam2017_meta.h): CMultiSpawnerProperties, its stream (and the static
    initializer that registers it), its members, and the members it reads of the other classes.
Needs the sigkit of _PortTools (built with its build.sh) and the six exes in SAM2017_EXES.
    python3 gen_sigs.py
"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.environ.get('SIGKIT', os.path.join(HERE, '..', '..', '_PortTools', 'sigkit')))
import sigmaker as sm
import metaread
from places import Places, c_places
from builds import exe

TAGS = ['ed19', 'gm19', 'ed26', 'gm26', 'ed27', 'gm27']
# the places in the six builds (sites.py of the earlier versions)
GT = {
    'RegisterMetaData':    [0x140b2e3e0, 0x140dc4d30, 0x140b2e0f0, 0x140d2b640, 0x140b2e8d0, 0x140d2ba90],
    'HandleToPtr':         [0x140b2be80, 0x140dfb9b0, 0x140b2bb90, 0x140d60d90, 0x140b2c370, 0x140d611b0],
    'PtrToHandle':         [0x140b2c220, 0x140dfbd50, 0x140b2bf30, 0x140d61130, 0x140b2c710, 0x140d61550],
    'Warn':                [0x140b1ffd0, 0x140dafa60, 0x140b1fce0, 0x140d16300, 0x140b204c0, 0x140d16830],
    'WarnStr':             [0x1420c34e0, 0x1417ac1f0, 0x142126820, 0x141745d10, 0x142127830, 0x141747330],
    'OrigGetTemplate':     [0x140f6d3f0, 0x1404f8960, 0x140fa5d70, 0x1404f7f70, 0x140fa6b00, 0x1404f8150],
    'ProviderGetTemplate': [0x140ed5c90, 0x140812050, 0x140f0e260, 0x1408158d0, 0x140f0f0c0, 0x140815e50],
    'MspVtable':           [0x1421486d8, 0x141597598, 0x1421abe78, 0x14152eb98, 0x1421ace68, 0x141530078],
    'MseVtable':           [0x142148838, 0x1415976f8, 0x1421abfd8, 0x14152ecf8, 0x1421acfc8, 0x1415301d8],
    'SpawnerVtable':       [0x1420c0518, 0x1415bf198, 0x142123858, 0x1415568e8, 0x142124868, 0x141557db8],
    'CtorInplace':         [0x140f6cd80, 0x1404f8270, 0x140fa5510, 0x1404f76d0, 0x140fa62a0, 0x1404f78b0],
    'CtorNew':             [0x140f6d2ba, 0x1404f882a, 0x140fa5c3a, 0x1404f7e3a, 0x140fa69ca, 0x1404f801a],
    'CtorArray':           [0x140f6ce9b, 0x1404f83cb, 0x140fa589b, 0x1404f7a9b, 0x140fa662b, 0x1404f7c7b],
    'SpawnerCtorTail':     [0x140ecc766, 0x140522f86, 0x140f04d06, 0x1405223d6, 0x140f05b06, 0x140522916],
}
BLANK = {'CtorInplace': 11, 'CtorNew': 11, 'CtorArray': 8, 'SpawnerCtorTail': 6}
WHAT = {'RegisterMetaData': 'RegisterMetaData', 'HandleToPtr': 'HandleToPtr', 'PtrToHandle': 'PtrToHandle',
        'Warn': 'the warning function', 'OrigGetTemplate': "the Multi spawner's GetTemplate",
        'ProviderGetTemplate': "the template provider's GetTemplate", 'CtorInplace': 'a CMultiSpawnerProperties constructor',
        'CtorNew': 'the CMultiSpawnerProperties New', 'CtorArray': 'the CMultiSpawnerProperties array New',
        'SpawnerCtorTail': 'the CSpawnerEntity constructor'}


def main():
    B = [exe(t) for t in TAGS]
    gts = {name: {e: va - e.base for e, va in zip(B, vas)} for name, vas in GT.items()}
    P = Places(B, gts['RegisterMetaData'])
    for name, gt in gts.items():
        if name in BLANK:
            s = sm.code_sym(B, gt, name, blank=[(0, BLANK[name])])
            P.add(s, gt)
            P.check_function(gt, name, WHAT[name])
        elif name == 'WarnStr':
            P.add(sm.string_sym(B, gt, name), gt)
        elif name.endswith('Vtable'):
            P.data_ref(gt, name)
        else:
            got = P.get(name, gt, check_function=False)
            assert got == name, (name, got)
            P.check_function(gt, name, WHAT[name])
    for s in P.syms:
        print('%-30s %d pattern(s): %s' % (s['name'], len(s['alts']), s['alts'][0]['hex'][:70]))
    for m in P.meta:
        print('%-30s derived: %s %s from %s +%#x' % (m['name'], m['how'], m['record'], m['rmd'], m.get('bit', 0)))
    # the stream as the plugin reads it (the same reading in Python)
    for e in B:
        M = metaread.Meta(e, GT['RegisterMetaData'][TAGS.index(e.tag)] - e.base)
        at, s0, f = M.klass('CMultiSpawnerProperties')
        s0, site, end = M.stream_of(at)
        mem = {m[1]: m for m in f['members']}
        print('layout', e.tag, 'qwords %d format %d members %d insert %d bool %d' % (
            (end - s0) // 8 + 1, (at - s0) // 8 + 4, (at - s0) // 8 + 12, (mem['ep_fRndBase'][0] - s0) // 8,
            (mem['ep_bRandomizeTemplateOrder'][0] - s0) // 8))
    with open(os.path.join(HERE, '..', 'src', 'sigs.h'), 'w') as f:
        f.write(c_places(P, 'generated by tools/gen_sigs.py: what Sam2017_MultiSpawnerOrder looks for in the program'))
    ei = exe('edint')
    miss = [s['name'] for s in P.syms if sm.evaluate(ei, s)[1] != 1]
    print('internal editor: places not found exactly once:', miss)

main()
