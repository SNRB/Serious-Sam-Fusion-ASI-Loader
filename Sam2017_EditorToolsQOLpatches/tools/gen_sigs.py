"""Writes ../src/places.h: what Sam2017_EditorToolsQOLpatches looks for in the running editor - a set of places for each
of its two changes (the Reparent fix and the GUI border colours), each found and checked on its own - and the
constants that do not depend on the build.

The places of the three known editors (7 June 2019, 19 November 2026, 27 November 2026) come from gen_expect.py's
analysis (BUILDS: the addresses, checked there against the code of each build). Each place gets a way to be found in
whatever build runs (places.py: a pattern of its code - with the bytes the plugins change left out -, of code that
refers to it, or from places found before), found exactly once in each of the three editors and leading to the right
place there. Every function the change calls, changes or relies on gets a check: the hash of the whole function
(sig_hash: the addresses that differ between builds, and the bytes the plugins change, left out), the same as in one
of those builds; and the data it relies on (the two tools' vtables, the GUI colours' vtable and declaration) a check of
that data (its pointers into the program left out).
Needs the sigkit of _PortTools (built with its build.sh) and the exes in SAM2017_EXES.
    python3 tools/gen_sigs.py
"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.environ.get('SIGKIT', os.path.join(HERE, '..', '..', '_PortTools', 'sigkit')))
import sigmaker as sm
from places import Places, c_place_set
from builds import exe
import gen_expect as ge

TAGS = ('ed19', 'ed26', 'ed27')
RMD = {'ed19': 0xB2E3E0, 'ed26': 0xB2E0F0, 'ed27': 0xB2E8D0}     # RegisterMetaData (only if a function table is needed)
SLOT = ge.SLOT

# the Reparent fix: the functions it calls (the fields of ExeBuild, in the order of gen_expect.CALLED) and those it
# relies on without calling them
RP_FIELDS = ('REPARENT', 'BoneSelection', 'ListRelease', 'ListCount', 'ListItem', 'BoneName', 'BoneLOD', 'BoneParentName',
             'FindBone', 'BonePlacement', 'BoneParent', 'SetBoneParent', 'SetBoneRelPlacement', 'AskText', 'CStringFrom',
             'CStringFree', 'IdentFromString', 'IdentText', 'UndoBegin', 'UndoCommit', 'UndoEnd', 'SkeletonTree',
             'SkeletonTreeReset', 'ConsoleInfo', 'ConsoleWarning')
RP_RELIED = {'FACTORY_REPARENT': 'factory of Tool.SetBoneParent', 'FACTORY_IN_PLACE': 'factory of Tool.SetBoneParentInPlace',
             'REG': 'registration of the two tools, their commands and shortcuts',
             'CMD_IN_PLACE': 'command "Reparent in place": runs Tool.SetBoneParentInPlace',
             'CMD_REPARENT': 'command "Reparent": runs Tool.SetBoneParent', 'ListAddRef': 'handle list: add reference',
             'BoneFromHandle': 'bone from its handle', 'LODHandle': 'handle of a skeleton LOD'}
# the border colours
BD_FIELDS = ('RegisterPrefSection', 'FindPrefSection', 'PrefModules', 'GuiColors', 'ColorPrefsVtbl', 'ColorPrefsSetDefaults',
             'RegisterColorInHolder', 'GetBorderSides', 'BorderRegistry', 'IdentFromString', 'IdentText')
BD_DATA = ('PrefModules', 'GuiColors', 'ColorPrefsVtbl', 'BorderRegistry')
BD_RELIED = {'ColorsCreate': 'GUI colours: create function (the editor creates the section object with it)',
             'ColorsSet': 'GUI colours: set function (stores the object in GuiColors)',
             'ColorPrefsCtor': 'CGuiColorPreferences constructor (sets the vtable)',
             'ColorPrefsDtor': 'CGuiColorPreferences destructor', 'ColorPrefsGetType': 'CGuiColorPreferences type',
             'HolderGroupsGrow': 'colour holder: groups array grows', 'HolderColorsGrow': 'colour holder: colours array grows',
             'HolderRemoveGroup': 'colour holder: removes a group', 'BorderCtor': 'border constructor (its four colour lists)',
             'SkinFind': 'skin element by name', 'HandlePtr': 'object of a handle',
             'DrawBorder': 'border drawing (reads the colour lists)'}
FIELDS = RP_FIELDS + tuple(n for n in BD_FIELDS if n not in RP_FIELDS)


def main():
    B = [exe(t) for t in TAGS]
    As = {}
    for e, (date, A) in zip(B, ge.BUILDS):
        x = ge.Exe(e.path)
        A = dict(A)
        changes, regions = ge.analyse_reparent(x, A)
        hooks, bregions = ge.analyse_borders(x, A)
        As[e] = (A, changes, hooks)
    gt = lambda key, off=0: {e: As[e][0][key] + off for e in B}

    # ---- the Reparent fix
    R = Places(B, {e: RMD[e.tag] for e in B})
    rp = {}
    # the two tools' functions (thunks: "xor edx,edx / mov edx,1 ; jmp Reparent"), and the editor's Reparent through the
    # first one's jmp (its own code is not unique: the same code is in another place)
    for thunk, what, (fo, end) in (('THUNK_REPARENT', 'Tool.SetBoneParent: Reparent(tool, 0)', (3, 7)),
                                   ('THUNK_IN_PLACE', 'Tool.SetBoneParentInPlace: Reparent(tool, 1)', (6, 10))):
        rp[thunk] = R.get(thunk, gt(thunk), check_function=False)
        R.check_function(gt(thunk), rp[thunk], what)
    rp['REPARENT'] = R.derive_rel('Reparent', rp['THUNK_REPARENT'], gt('THUNK_REPARENT'), 2, gt('REPARENT'))
    R.check_function(gt('REPARENT'), 'Reparent', "the editor's Reparent (called for one selected bone, the model for several)")
    for n in RP_FIELDS[1:]:
        rp[n] = R.get(n, gt(n))
    # the registration of the two tools (their ids, factories and shortcuts); the factories through it (their code is
    # that of many other factories), the vtables through the factories
    reg = R.get('REG', gt('REG'), check_function=False)
    R.check_function(gt('REG'), reg, RP_RELIED['REG'])
    for fac, at, vt, what in (('FACTORY_REPARENT', 0x22, 'VT_REPARENT', 'Tool.SetBoneParent'),
                              ('FACTORY_IN_PLACE', 0x122, 'VT_IN_PLACE', 'Tool.SetBoneParentInPlace')):
        f = R.derive_rel(fac, reg, gt('REG'), at, gt(fac))
        R.check_function(gt(fac), f, 'factory of %s' % what)
        rp[vt] = R.derive_rel(vt, f, gt(fac), 0x20, gt(vt))
        R.checks.append(sm.region_check(B, gt(vt), -8, 8 + 8 * (SLOT + 4), rp[vt],
                                        'vtable of %s (its RTTI and slots 0..33)' % what))
    # the two commands, through the registration too
    for cmd, at in (('CMD_REPARENT', 0x73), ('CMD_IN_PLACE', 0x173)):
        c = R.derive_rel(cmd, reg, gt('REG'), at, gt(cmd))
        R.check_function(gt(cmd), c, RP_RELIED[cmd])
    for n, what in RP_RELIED.items():
        if n in ('REG', 'FACTORY_REPARENT', 'FACTORY_IN_PLACE', 'CMD_REPARENT', 'CMD_IN_PLACE'):
            continue
        name = R.get(n, gt(n), check_function=False)
        R.check_function(gt(n), name, what)
    # the slots hold the thunks
    for e in B:
        A = As[e][0]
        assert [c[1] - e.base for c in As[e][1]] == [A['THUNK_REPARENT'], A['THUNK_IN_PLACE']]

    # ---- the border colours
    D = Places(B, {e: RMD[e.tag] for e in B})
    bd = {}
    # the places it changes first (the others may be read from code near them): the call that registers the GUI
    # colours' section, the first instruction of four functions
    hook_places, hook_orig = [], []
    for i, (name, key, off, what) in enumerate(ge.HOOKS):
        origs = {bytes(As[e][2][i][2]) for e in B}
        if off:
            # the GUI colours service's start is the code of several services' starts: told apart by its string
            # "Skins/Custom/Colors" (lea rdx,[string] at +0x18)
            lea = {e: As[e][0][key] + 0x18 for e in B}
            gs = {e: lea[e] + 7 + e.s32(lea[e] + 3) for e in B}
            assert all(e.cstr(gs[e]) == b'Skins/Custom/Colors' for e in B)
            sname = D.add(sm.string_sym(B, gs, 'str_SkinsCustomColors'), gs)
            ssym = [x for x in D.syms if x['name'] == sname][0]
            try:
                p = D.add(sm.code_sym(B, gt(key, off), 'hook_' + name), gt(key, off))
            except sm.SigError:
                p = D.add(sm.ref_pick_sym(B, gt(key, off), 'hook_' + name, ssym, gs), gt(key, off))
            D.check_function(gt(key, off), p, 'the function that holds the place %s' % name)
            hook_orig.append(None)                       # call RegisterPrefSection: made from that place
        else:
            assert len(origs) == 1, name
            p = D.get(key, gt(key))                      # (its first 5 bytes are left out of its pattern and check)
            hook_orig.append(origs.pop())
        hook_places.append(p)
    for n in BD_FIELDS:
        bd[n] = D.data_ref(gt(n), n) if n in BD_DATA else D.get(n, gt(n))
    for n, what in BD_RELIED.items():
        name = D.get(n, gt(n), check_function=False)
        D.check_function(gt(n), name, what)
    D.checks.append(sm.region_check(B, gt('ColorPrefsVtbl'), -8, 0x20, bd['ColorPrefsVtbl'],
                                    'CGuiColorPreferences vtable (destructor, type, set defaults)'))
    for e in B:
        assert As[e][0]['PostChangeDecl'] - As[e][0]['ColorPrefsVtbl'] == -0x60
    D.checks.append(sm.region_check(B, gt('ColorPrefsVtbl'), -0x60, 0x18, bd['ColorPrefsVtbl'],
                                    'declaration of CGuiColorPreferences: its mdPostChange (0x800) and type'))

    sets = []
    L = ['/* generated by tools/gen_sigs.py - do not edit. What Sam2017_EditorToolsQOLpatches looks for in the editor: a',
         '   set of places for each of its two changes (sam2017_meta.h SigPlaceSet), and the constants that do not depend',
         '   on the build. */', '']
    L.append('#define NUM_SLOTS 2')
    L.append('#define TOOL_SLOT %d   /* the slot of a tool\'s vtable the editor runs (as for every CTool) */' % SLOT)
    L.append('#define NUM_HOOKS %d' % len(ge.HOOKS))
    for i, (name, key, off, what) in enumerate(ge.HOOKS):
        L.append('#define HOOK_%s %d   /* %s+%#x: %s */' % (name, i, key, off, what))
    L.append('/* their original bytes (the call: made from the place of RegisterPrefSection) */')
    L.append('static const unsigned char k_hookOrig[NUM_HOOKS][5] = { %s };' % ', '.join(
        '{ %s }' % ', '.join('0x%02X' % c for c in (o or b'\0' * 5)) for o in hook_orig))
    L.append('')
    L.append('/* the editor functions and data it uses (the fields of ExeBuild, FIELD_ order) */')
    L.append('#define NUM_FIELDS %d' % len(FIELDS))
    cname = lambda n: 'Reparent' if n == 'REPARENT' else n
    for i, n in enumerate(FIELDS):
        L.append('#define FIELD_%-22s %d' % (cname(n), i))
    L.append('#define FIELD_PTRS(b) { %s }' % ', '.join('&(b)->rva%s' % cname(n) for n in FIELDS))
    L.append('')
    for prefix, P, fields, extra in (('rp', R, rp, ('VT_REPARENT', 'VT_IN_PLACE', 'THUNK_REPARENT', 'THUNK_IN_PLACE')),
                                     ('bd', D, bd, ())):
        text, index = c_place_set(P, prefix, '%s: %d places (%d by patterns), %d checks' % (
            'the Reparent fix' if prefix == 'rp' else 'the border colours', len(P.names()), len(P.syms), len(P.checks)))
        L.append(text)
        L.append('static const short g_%sField[NUM_FIELDS] = { %s };   /* -1: not a place of this set */' % (
            prefix, ', '.join(str(index[fields[n]]) if n in fields else '-1' for n in FIELDS)))
        for n in extra:
            L.append('#define RP_%s %d' % (n, index[fields[n]]))
        if prefix == 'bd':
            L.append('static const short g_bdHook[NUM_HOOKS] = { %s };' % ', '.join(str(index[p]) for p in hook_places))
        L.append('')
        print('%s: %d places (%d patterns, %d derived), %d checks' % (prefix, len(P.names()), len(P.syms), len(P.meta),
                                                                     len(P.checks)))
        sets.append(P)
        ei = exe('edint')
        miss = [s['name'] for s in P.syms if sm.evaluate(ei, s)[1] != 1]
        print('  internal editor: places not found exactly once:', miss)
    npat = max(sum(len(x['alts']) for x in P.syms) for P in sets)
    nbytes = max(sum(len(a['hex'].split()) for x in P.syms for a in x['alts']) for P in sets)
    nval = max(len(P.names()) for P in sets)
    L.insert(4, '#define SIG_MAX_PATTERNS %d\n#define SIG_MAX_BYTES %d\n#define MAX_PLACES %d\n'
                '#include "sam2017_sig.h"\n#include "sam2017_meta.h"\n' % (npat, nbytes, nval))
    open(os.path.join(HERE, '..', 'src', 'places.h'), 'w').write('\n'.join(L) + '\n')


main()
