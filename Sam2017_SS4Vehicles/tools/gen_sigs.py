"""Writes ../src/places.h: what Sam2017_SS4Vehicles looks for in the running program - a set of places for the editor
and one for the game - the members and classes it reads from the program's type descriptions, and the constants it
checks there.

The places of the six known builds (editor and game of 7 June 2019, 19 November 2026, 27 November 2026) come from
gen_expect.py's analysis of each build (the metadata and the code, checked there). For each program, each place gets a
way to be found in whatever build runs (places.py: a pattern of its code, of code that refers to it, through the
program's type descriptions, or read from a place found before), found exactly once in each of the three builds of
that program and leading to the right place there:
  - the program functions the plugin calls, and the data it uses (the CResource vtable, the empty IDENT);
  - the call it redirects: the only call of the initializer that registers the declarations of the vehicle engine
    (found through the type descriptions: the record CVehicleEngineProperties);
  - the type slots of the program's classes it uses (the globals the type descriptions name);
  - the vehicle entity's virtual functions that call its components (the interface the plugin's classes answer),
    read from its vtable, and the other virtual functions of the program it relies on.
Every one of those functions gets a check: the hash of the whole function (sig_hash: the addresses that differ
between builds, and the bytes the plugins change, left out), the same as in one of those builds. The offsets of the
members it reads and writes, and the sizes of the classes, the plugin reads from the program's type descriptions when
it starts (by the names of the class and the member); what its own classes assume of the program's (the sizes and
members of the base classes, the types of the members it reads) it checks there.
Needs the sigkit of _PortTools (built with its build.sh), llvm-objdump (for gen_expect.py) and the exes in SAM2017_EXES.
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

TAG = {('7 June 2019', ge.EDITOR): 'ed19', ('19 November 2026', ge.EDITOR): 'ed26', ('27 November 2026', ge.EDITOR): 'ed27',
       ('7 June 2019', ge.GAME): 'gm19', ('19 November 2026', ge.GAME): 'gm26', ('27 November 2026', ge.GAME): 'gm27'}
DATES = ('7 June 2019', '19 November 2026', '27 November 2026')

# the address fields of ExeBuild that are places (SECURITY_COOKIE: from the load configuration)
FIELDS = ge.CALLED + ['ResourceVtbl', 'IdentEmpty', 'VT_VehicleEntity'] + ['TS_' + k for c, k in ge.TYPE_SLOTS]
DATA = ('ResourceVtbl', 'IdentEmpty', 'VT_VehicleEntity')
# the values that are constants of the program's code (checked by the functions that use them)
CONSTANTS = ('OFF_RenderableModelInstance', 'SLOT_TurnOff', 'SLOT_GraphValue', 'SLOT_BodyGetAngVel', 'SLOT_BodySetAngVel',
             'SLOT_BodyActivate')
SIZES = (('SIZE_MechanismPart', 'CMechanismPart'), ('SIZE_WheelInfo', 'CWheelInfo'), ('SIZE_SkeletonBone', 'SkeletonBone'))
# the types of the program's members the plugin reads, as gen_expect.py asserts them
MTYPES = [('CWheelInfo', 'wi_vWheelAxleRel', 'Vector3f'), ('CMechanismPart', 'mp_qvAspectOffset', 'QuatVect'),
          ('CMechanismPart', 'mp_pboBody', 'CBody*'), ('CMechanismPart', 'mp_idPartName', 'IDENT'),
          ('CMechanism', 'mch_pmi', 'CModelInstance*'), ('CModelInstance', 'mi_vStretch', 'Vector3f'),
          ('CModelInstance', 'mi_pmcConfiguration', 'Ptr<CModelConfiguration>'),
          ('CModelConfiguration', 'mc_psklSkeleton', 'Ptr<CSkeleton>'),
          ('CSkeleton', 'skl_aslodSkeletonLODs', 'CStaticArray<CSkeletonLOD>'),
          ('CSkeletonLOD', 'slod_asbBones', 'CStaticStackArray<SkeletonBone>'), ('SkeletonBone', 'sb_idName', 'IDENT'),
          ('SkeletonBone', 'sb_mAbsPlacement', 'Matrix34f'), ('CPuppetParams', 'pp_opOperatingParams', 'COperatingParams'),
          ('COperatingParams', 'op_idOperatorSeat', 'IDENT'),
          ('CRaycastVehicleJoint', 'jo_awiWheelInfo', 'CStaticStackArray<CWheelInfo>'),
          ('CMechanism', 'mch_aptMechanismParts', 'CStaticStackArray<CMechanismPart>'),
          ('CRaycastVehicleJoint', 'jo_avForwardAbs', 'CStaticStackArray<Vector3f>'), ('CWheelJoint', 'jo_avAxes', 'Vector3f[2]'),
          ('CWheelInfo', 'wi_fMaxSuspensionForce', 'FLOAT'), ('CRaycastVehicleJoint', 'jo_fLeaningVelocity', 'FLOAT'),
          ('CRaycastVehicleJoint', 'jo_fDesiredLeaningAngle', 'FLOAT'), ('CPuppetEntity', 'en_tmLastDamage', 'Time'),
          ('CVehicleParams', 'vp_fSteeringOutDampingFactor', 'FLOAT'), ('CVehicleParams', 'vp_fSteeringInDampingFactor', 'FLOAT'),
          ('CJoint', 'jo_ulFlags', 'JointFlags')]
# the layouts of small value types the plugin reads (class, member, offset; size)
LAYOUTS = [('QuatVect', 'q', 0), ('QuatVect', 'v', 0x10), ('CJoint', 'jo_ulFlags', 0x10)] + \
          [('Matrix34f', 'm%d%d' % (r, c), 4 * (4 * r + c)) for r in range(3) for c in range(4)]
LAYOUT_SIZES = [('Matrix34f', 0x30)]
ENTITY_SLOTS = sorted(set(ge.ENTITY_PROTOCOL) | set(ge.ENTITY_HELPERS) | {25, 220, 221, 222})


def analyse_all():
    out = {}
    for date, prog in ge.BUILDS:
        e = exe(TAG[(date, prog)])
        x = ge.Exe(e.path)
        M = ge.Meta(x)
        A = ge.analyse(x, M, prog == ge.EDITOR)
        out[(date, prog)] = (e, x, M, A)
        print('  analysed', e.tag)
    return out


def build_set(kind, items):
    B = [e for e, x, M, A in items]
    rv = lambda key: {e: A[key] - x.base for e, x, M, A in items}
    va = {e: (x, M, A) for e, x, M, A in items}
    P = Places(B, rv('RegisterDeclarations'), rmd_name='RegisterDeclarations')
    rmd = P.rmd_place()
    fields = {'RegisterDeclarations': rmd}
    # the metadata functions of the program's classes it calls: the entries of those classes' function tables
    for n, cls, bit in (('WheelAdjusterNew', 'CWheelAdjuster', 1), ('WheelAdjusterDelete', 'CWheelAdjuster', 2),
                        ('SkelAdjusterNew', 'CWheeledVehicleSkeletonAdjuster', 1),
                        ('SkelAdjusterDelete', 'CWheeledVehicleSkeletonAdjuster', 2),
                        ('PartPropsGetName', 'CVehiclePartProperties', 0x100000),
                        ('BehaviorParamsGetName', 'CVehicleBehaviorParams', 0x100000)):
        for e in B:
            assert dict(P.metaof(e).klass(cls)[2]['ftable']).get(bit) == va[e][2][n], (n, e.tag)
        P.meta.append(dict(name=n, how='func', tag=1, kind=5, record=cls, bit=bit, rmd=rmd))
        P.by_gt.setdefault(tuple(rv(n)[e] for e in B), n)
        P.check_function(rv(n), n, 'the function %s (%s)' % (n, cls))
        fields[n] = n
    for n in ge.CALLED:
        if n not in fields:
            fields[n] = P.get(n, rv(n))
    # the vehicle entity's vtable: what its constructor stores (its construct function, an entry of its function table,
    # is "mov rcx,[rcx+8] ; test rcx,rcx ; jne constructor")
    vc = {}
    for e in B:
        f = dict(P.metaof(e).klass('CVehicleEntity')[2]['ftable']).get(0x200000)
        assert f is not None and e.img[f - e.base:f - e.base + 9] == bytes.fromhex('488b49084885c90f85'), e.tag
        vc[e] = f - e.base
    P.meta.append(dict(name='VeConstruct', how='func', tag=1, kind=5, record='CVehicleEntity', bit=0x200000, rmd=rmd))
    P.by_gt[tuple(vc[e] for e in B)] = 'VeConstruct'
    ctor = {e: vc[e] + 13 + e.s32(vc[e] + 9) for e in B}
    P.derive_rel('VeCtor', 'VeConstruct', vc, 7, ctor)
    fields['VT_VehicleEntity'] = P.derive_rel('VT_VehicleEntity', 'VeCtor', ctor, 0x10, rv('VT_VehicleEntity'))
    for n in DATA:
        if n not in fields:
            fields[n] = P.data_ref(rv(n), n)
    # the type slots of the classes, as the type descriptions name them
    for cls, k in ge.TYPE_SLOTS:
        for e in B:
            assert P.metaof(e).klass(cls)[2]['global'] == va[e][2]['TS_' + k], (cls, e.tag)
        P.meta.append(dict(name='TS_' + k, how='global', tag=1, kind=5, record=cls, rmd=rmd))
        P.by_gt[tuple(rv('TS_' + k)[e] for e in B)] = 'TS_' + k
        fields['TS_' + k] = 'TS_' + k
    # the call it redirects: the only call of the initializer that registers the vehicle engine declarations (the
    # static initializer of the stream that holds the record CVehicleEngineProperties)
    sinit = {}
    for e in B:
        at, st, f = P.metaof(e).klass('CVehicleEngineProperties')
        st, site, end = P.metaof(e).stream_of(at)
        fn = e.func_of(site)
        assert fn and fn[0] == rv('SITE_DECLARATIONS_TARGET')[e], (kind, e.tag)
        sinit[e] = site
    P.meta.append(dict(name='SinitEng', how='sinit', tag=1, kind=5, record='CVehicleEngineProperties', rmd=rmd))
    P.by_gt[tuple(sinit[e] for e in B)] = 'SinitEng'
    P.check_function(sinit, 'SinitEng', 'the initializer of the vehicle engine declarations (the function the redirected call calls)')
    site = P.derive_caller('Site', 'SinitEng', sinit, rv('SITE_DECLARATIONS'), of_function=True)
    P.check_function(rv('SITE_DECLARATIONS'), site, 'the registration of the declarations that holds the call it redirects')
    # the vehicle entity's virtual functions that call its components (the interface the plugin's classes answer), the
    # IsTurnedOn / TurnOn / TurnOff it uses and the renderable getter; the helpers two of them call
    vt = fields['VT_VehicleEntity']
    slotfn = {}
    for slot in ENTITY_SLOTS:
        gt = {e: ge.vslot(va[e][0], va[e][2]['VT_VehicleEntity'], slot) - va[e][0].base for e in B}
        name = 've_slot_%d' % slot
        P.meta.append(dict(name=name, how='qword_at', tag=0, kind=0, record=name, rmd=vt, bit=8 * slot))
        P.by_gt.setdefault(tuple(gt[e] for e in B), name)
        P.check_function(gt, name, "the vehicle entity's virtual function %d" % slot)
        slotfn[slot] = (name, gt)
    for slot in sorted(ge.ENTITY_HELPERS):
        gt = {e: va[e][2]['EntityHelpers'][slot] - va[e][0].base for e in B}
        name, fgt = slotfn[slot]
        at = set()
        for e in B:
            f = e.function_extent(fgt[e]) or (fgt[e], fgt[e] + 0x400)
            at.add(tuple(d.rva - fgt[e] for d in e.insns(f[0], f[1]) if d.is_call and d.rel_size == 4 and
                         d.rva + d.len + e.s32(d.rva + d.rel_off) == gt[e]))
        assert len(at) == 1 and len(next(iter(at))) >= 1, (slot, at)
        h = P.derive_rel('ve_helper_%d' % slot, name, fgt, next(iter(at))[0], gt)
        P.check_function(gt, h, "the helper the vehicle entity's virtual function %d calls" % slot)
    # the offset of the entity's turned-on flag: from TurnOn's "mov dword ptr [rdi + flag], 1"
    name, gt = slotfn[221]
    offs = {va[e][2]['TurnedOnStore'] - va[e][0].base - gt[e] + 2 for e in B}
    assert len(offs) == 1, offs
    off = offs.pop()
    for e in B:
        assert e.img[gt[e] + off - 2:gt[e] + off] == b'\xc7\x87' and e.u32(gt[e] + off) == va[e][2]['OFF_TurnedOn']
    P.meta.append(dict(name='TurnedOn', how='u32_at', tag=0, kind=0, record='TurnedOn', rmd=name, bit=off))
    # other virtual functions of the program it relies on: CResource's (its resource classes keep slots 2..18), the
    # dynamic body's angular velocity and Activate, a value graph's value, the wheel and skeleton adjusters' apply
    vts = {}
    for key, slots, what in (('ResourceVtbl', range(2, 19), 'CResource'),
                             ('VT_DynamicBody', (13, 14, 26), 'CDynamicBody'),
                             ('VT_ValueGraph', (10,), 'CValueGraph'),
                             ('VT_WheelAdjuster', (4,), 'CWheelAdjuster'),
                             ('VT_SkelAdjuster', (4,), 'CWheeledVehicleSkeletonAdjuster')):
        vname = fields[key] if key in fields else P.data_ref(rv(key), key)
        for slot in slots:
            gt = {e: ge.vslot(va[e][0], va[e][2][key], slot) - va[e][0].base for e in B}
            name = '%s_slot_%d' % (key, slot)
            P.meta.append(dict(name=name, how='qword_at', tag=0, kind=0, record=name, rmd=vname, bit=8 * slot))
            P.by_gt.setdefault(tuple(gt[e] for e in B), name)
            P.check_function(gt, name, "%s's virtual function %d" % (what, slot))
    # the raycast vehicle joint's leaning (with two wheels) and its caller; the member parser of the declarations (the
    # layout of a declared member, whose flags the plugin changes in the editor)
    for key, what in (('LeanFunction', "the raycast vehicle joint's leaning function"),
                      ('LeanCaller', "the raycast vehicle joint's step that calls it with two wheels"),
                      ('MemberParser', 'the member parser of the declarations')):
        g = {e: va[e][2][key] - va[e][0].base for e in B}
        name = P.get(key, g, check_function=False)
        P.check_function(g, name, what)
    # the constants of the program's code it uses
    for k in CONSTANTS:
        assert len({va[e][2][k] for e in B}) == 1, k
    for cls, mem, ty in MTYPES:
        for e in B:
            assert va[e][1].mtype(cls, mem) == ty, (cls, mem, e.tag)
    return P, fields, site


def main():
    an = analyse_all()
    L = ['/* generated by tools/gen_sigs.py - do not edit. What Sam2017_SS4Vehicles looks for in the program: a set of',
         '   places for the editor and one for the game (sam2017_meta.h SigPlaceSet), the members and classes it reads',
         '   from the program\'s type descriptions, and what it checks there. */', '']
    L.append('/* the address fields of ExeBuild that are places (FIELD_ order) */')
    L.append('#define NUM_FIELDS %d' % len(FIELDS))
    L.append('#define FIELD_PTRS(b) { %s }' % ', '.join('&(b)->rva%s' % n for n in FIELDS))
    L.append('typedef struct ProgramPlaces { const SigPlaceSet *set; short field[NUM_FIELDS]; short site, sinit, turnedOn; } ProgramPlaces;')
    L.append('')
    sets = []
    for kind, prog, prefix in (('editor', ge.EDITOR, 'ed'), ('game', ge.GAME, 'gm')):
        items = [an[(d, prog)] for d in DATES]
        P, fields, site = build_set(kind, items)
        text, index = c_place_set(P, prefix, '%s: %d places (%d by patterns), %d checks' % (
            prog, len(P.names()), len(P.syms), len(P.checks)))
        L.append(text)
        L.append('static const ProgramPlaces g_%sPlaces = { &g_%sSet, { %s }, %d, %d, %d };' % (
            prefix, prefix, ', '.join(str(index[fields[n]]) for n in FIELDS), index[site], index['SinitEng'],
            index['TurnedOn']))
        L.append('')
        print('%s: %d places (%d patterns, %d derived), %d checks' % (kind, len(P.names()), len(P.syms), len(P.meta),
                                                                     len(P.checks)))
        sets.append(P)
        if kind == 'editor':
            ei = exe('edint')
            print('  internal editor: places not found exactly once:', [s['name'] for s in P.syms if sm.evaluate(ei, s)[1] != 1])
    A0 = an[(DATES[0], ge.EDITOR)][3]
    L.append('/* the members it reads or writes: their offsets from the type descriptions (by the names of the class and')
    L.append('   the member, looking through its base classes; the second pair, if any, is added: a member of a member) */')
    L.append('typedef struct MetaOffset { const char *cls, *member, *cls2, *member2; } MetaOffset;')
    offs = [('OFF_' + k, c, m, None, None) for k, (c, m) in ge.OFFSETS.items()] + \
           [('OFF_OperatorSeat', 'CPuppetParams', 'pp_opOperatingParams', 'COperatingParams', 'op_idOperatorSeat')]
    L.append('#define NUM_META_OFFSETS %d' % len(offs))
    L.append('static const MetaOffset k_metaOffsets[NUM_META_OFFSETS] = {')
    for f, c, m, c2, m2 in offs:
        L.append('    { "%s", "%s", %s, %s },' % (c, m, '"%s"' % c2 if c2 else '0', '"%s"' % m2 if m2 else '0'))
    L.append('};')
    L.append('#define META_OFFSET_PTRS(b) { %s }' % ', '.join('&(b)->%s' % f for f, c, m, c2, m2 in offs))
    L.append('/* the sizes of classes it reads */')
    L.append('#define NUM_META_SIZES %d' % len(SIZES))
    L.append('static const char *const k_metaSizes[NUM_META_SIZES] = { %s };' % ', '.join('"%s"' % c for f, c in SIZES))
    L.append('#define META_SIZE_PTRS(b) { %s }' % ', '.join('&(b)->%s' % f for f, c in SIZES))
    L.append('/* constants of the program\'s code it uses (checked with the functions that use them) */')
    L.append('#define SET_CONSTANTS(b) do { %s } while (0)' % ' '.join('(b)->%s = 0x%X;' % (k, A0[k]) for k in CONSTANTS))
    L.append('')
    L.append('/* what its own classes assume of the program\'s: the sizes of the base classes and the offsets of their members')
    L.append('   it uses, the types of the members it reads, the layouts of small value types - checked in the type descriptions */')
    L.append('typedef struct MetaSize { const char *cls; unsigned int size; } MetaSize;')
    L.append('typedef struct MetaMember { const char *cls, *member; unsigned int off; } MetaMember;')
    L.append('typedef struct MetaType { const char *cls, *member, *type; } MetaType;')
    bs = list(ge.BASE_SIZES.items()) + LAYOUT_SIZES
    L.append('#define NUM_BASE_SIZES %d' % len(bs))
    L.append('static const MetaSize k_baseSizes[NUM_BASE_SIZES] = { %s };' % ', '.join('{ "%s", 0x%X }' % x for x in bs))
    bm = [(c, m, o) for (c, m), o in ge.BASE_MEMBERS.items()] + LAYOUTS
    L.append('#define NUM_BASE_MEMBERS %d' % len(bm))
    L.append('static const MetaMember k_baseMembers[NUM_BASE_MEMBERS] = {')
    for c, m, o in bm:
        L.append('    { "%s", "%s", 0x%X },' % (c, m, o))
    L.append('};')
    L.append('#define NUM_MEMBER_TYPES %d' % len(MTYPES))
    L.append('static const MetaType k_memberTypes[NUM_MEMBER_TYPES] = {')
    for c, m, t in MTYPES:
        L.append('    { "%s", "%s", "%s" },' % (c, m, t))
    L.append('};')
    npat = max(sum(len(x['alts']) for x in P.syms) for P in sets)
    nbytes = max(sum(len(a['hex'].split()) for x in P.syms for a in x['alts']) for P in sets)
    nval = max(len(P.names()) for P in sets)
    L.insert(4, '#define SIG_MAX_PATTERNS %d\n#define SIG_MAX_BYTES %d\n#define MAX_PLACES %d\n'
                '#include "sam2017_sig.h"\n#include "sam2017_meta.h"\n' % (npat, nbytes, nval))
    open(os.path.join(HERE, '..', 'src', 'places.h'), 'w').write('\n'.join(L) + '\n')


main()
