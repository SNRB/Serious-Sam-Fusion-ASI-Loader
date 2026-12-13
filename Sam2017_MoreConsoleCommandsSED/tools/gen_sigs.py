"""Writes ../src/places.h: what Sam2017_MoreConsoleCommandsSED looks for in the running program - a set of places for
the editor and one for the game - and the constants that do not depend on the build (the redirected calls, the
strings, the console variables it declares).

The places of the six known builds (editor and game of 7 June 2019, 19 November 2026, 27 November 2026) come from
gen_expect.py's analysis (BUILDS: the addresses, checked there against the code of each build). For each program, each
place gets a way to be found in whatever build runs (places.py: a pattern of its code - with the bytes the plugin
changes left out -, of code that refers to it, or through the program's type descriptions and places found before),
found exactly once in each of the three builds of that program and leading to the right place there. The functions it
calls and the functions that hold the code it changes or relies on get a check: the hash of the whole function
(sig_hash: the addresses that differ between builds left out), the same as in one of those builds.
Needs the sigkit of _PortTools (built with its build.sh) and the six exes in SAM2017_EXES.
    python3 tools/gen_sigs.py
"""
import os, sys, struct
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.environ.get('SIGKIT', os.path.join(HERE, '..', '..', '_PortTools', 'sigkit')))
import sigmaker as sm
import metaread
from places import Places, c_place_set
from builds import exe
import gen_expect as ge

TAG = {('7 June 2019', ge.EDITOR): 'ed19', ('19 November 2026', ge.EDITOR): 'ed26', ('27 November 2026', ge.EDITOR): 'ed27',
       ('7 June 2019', ge.GAME): 'gm19', ('19 November 2026', ge.GAME): 'gm26', ('27 November 2026', ge.GAME): 'gm27'}
# the testing functions it makes console functions (tstStartTesting and tstStopTesting no longer: they did not work
# as one would expect from the console)
TST_NAMES = ('tstReportSuccess', 'tstReportFailure')
FUNCTIONS = ('RegisterDeclarations', 'GetGlobalCmdHandler', 'RegisterCommand', 'RegisterShortcut', 'IdToString',
             'ChildEnum', 'DumpAtlas', 'MutexLock', 'MutexUnlock', 'ThreadId', 'SearchSection', 'SearchResults',
             'FilterMatch', 'LocalChildren', 'FindNode', 'FindSymbol', 'SdbDebugBreak', 'DevFlagGetter', 'SigWrite')
DATA = ('DevFlag', 'AtlasArray', 'AtlasMutex')
# functions it relies on without calling them (the old verify regions): their whole code
RELIED = {'DeclParser': 'variable declaration record parser (record layout the plugin produces)',
          'CvarSave': 'cvar saving: only cvars with the saved flag (0x4) are written to the INI',
          'GetGlobalCmdHandlerBody': 'GetGlobalCommandHandler: mov rax,[CommandHandler.Global] ; ret',
          'CodeNameGetter': 'member code name getter', 'Search': 'property search', 'ChildList': 'child list',
          'AtlasClearAll': 'atlas clear-all: the atlas lock and the list of atlases',
          'ConsoleInfo': 'the console message of ren_bFreezeVisibility'}


def analyse_all():
    """{(date, program): (sigmaker exe, A after the analysis, patches, regions)}"""
    out = {}
    for date, prog, A in ge.BUILDS:
        tag = TAG[(date, prog)]
        e = exe(tag)
        A = dict(A)
        patches, regions = ge.analyse(ge.Exe(e.path), A)
        out[(date, prog)] = (e, A, patches, regions)
    return out


def build_set(kind, items):
    """the places of one program (its three builds, items: [(exe, A, patches, regions)])"""
    B = [e for e, A, p, r in items]
    As = {e: A for e, A, p, r in items}
    def gt(key):
        v = {e: As[e].get(key) for e in B}
        if all(x is None for x in v.values()):
            return None
        assert all(x is not None for x in v.values()), key
        return v
    P = Places(B, gt('RegisterDeclarations'), rmd_name='RegisterDeclarations')
    fields = {}
    for name in FUNCTIONS:
        g = gt(name)
        if g is not None:
            fields[name] = P.get(name, g)
    for name in DATA:
        g = gt(name)
        if g is not None:
            fields[name] = P.data_ref(g, name)
    for name, what in RELIED.items():
        g = gt(name)
        if g is not None:
            got = P.get(name, g, check_function=False)
            P.check_function(g, got, what)
    # the code it changes: the world saving (9 bytes) and the display-name getter (9 bytes), editor
    for name, n in (('TEXT_SAVE', ge.TEXT_SAVE_LEN if hasattr(ge, 'TEXT_SAVE_LEN') else 9), ('MemberNameGetter', 9)):
        g = gt(name)
        if g is None:
            continue
        try:
            fields[name] = P.add(sm.code_sym(B, g, name, blank=[(0, n)]), g)
        except sm.SigError:
            fields[name] = P.get(name, g, check_function=False)
        P.check_function(g, name, 'the function that holds %s' % name)
    # the type descriptions: the testing functions' table, the stream of DecapitatorGripMode, the Core declarations
    rmd = P.rmd_place()
    for name, how, tag, knd, rec, want in (('TstTable', 'stream', 2, 0, 'tstReportSuccess', 'TstTable'),
                                           ('SinitTest', 'sinit', 2, 0, 'tstReportSuccess', 'TEST_DECLARATIONS'),
                                           ('SinitDgm', 'sinit', 1, 1, 'DecapitatorGripMode', 'DGM_DECLARATIONS'),
                                           ('SinitCore', 'sinit', 2, 0, 'md_bLoadIncompatibleTypes', 'CORE_DECLARATIONS')):
        for e in B:
            M = P.metaof(e)
            at, st, f = M.one(tag, knd, rec)
            st, site, end = M.stream_of(at)
            assert (st if how == 'stream' else site) == As[e][want], (kind, e.tag, name)
        P.meta.append(dict(name=name, how=how, tag=tag, kind=knd, record=rec, rmd=rmd))
        P.by_gt[tuple(As[e][want] for e in B)] = name
    fields['TstTable'] = 'TstTable'
    # the redirected calls: the call (its rel32 is not in the pattern), its target, the function that holds it
    sites, targets = [], []
    for i, sname in enumerate(ge.SITES):
        g = gt(sname)
        if g is None:
            sites.append(None)
            targets.append(None)
            continue
        if sname in ('TEST_DECLARATIONS', 'DGM_DECLARATIONS', 'CORE_DECLARATIONS'):
            pname = {'TEST_DECLARATIONS': 'SinitTest', 'DGM_DECLARATIONS': 'SinitDgm', 'CORE_DECLARATIONS': 'SinitCore'}[sname]
        else:
            pname = P.add(sm.code_sym(B, g, 'site_' + sname), g)
        P.check_function(g, pname, 'the function that holds the call %s' % sname)
        sites.append(pname)
        tg = gt(ge.SITE_TARGET[sname])
        targets.append(P.get(ge.SITE_TARGET[sname], tg))
    # the signature places (editor): 5, 2 and 5 bytes, found with those bytes left out
    sig = []
    if As[B[0]].get('Sig'):
        for k in range(3):
            g = {e: As[e]['Sig'][k][0] for e in B}
            n = len(As[B[0]]['Sig'][k][1])
            pname = P.add(sm.code_sym(B, g, 'sig%d' % (k + 1), blank=[(0, n)]), g)
            P.check_function(g, pname, 'the function that holds the signature place %d' % (k + 1))
            sig.append(pname)
    # the strings: the program's own (the empty string by the code that compares with it)
    strs = []
    for key, s in ge.STRINGS:
        g = gt('STR_' + key)
        if g is None:
            strs.append(None)
            continue
        if key == 'EMPTY':
            if 'IdToString' in fields:
                for e in B:
                    assert As[e]['IdToString'] + 7 + e.s32(As[e]['IdToString'] + 3) == g[e]
                P.meta.append(dict(name='STR_EMPTY', how='rel_at', tag=0, kind=0, record='STR_EMPTY', rmd='IdToString',
                                   bit=3 | (7 << 32)))
            else:                                       # the first testing type record's empty string
                for e in B:
                    assert e.u64(As[e]['TstTable'] + 72) == g[e] + e.base
                P.meta.append(dict(name='STR_EMPTY', how='qword_at', tag=0, kind=0, record='STR_EMPTY', rmd='TstTable', bit=72))
            P.by_gt[tuple(g[e] for e in B)] = 'STR_EMPTY'
            strs.append('STR_EMPTY')
            continue
        try:
            strs.append(P.add(sm.string_sym(B, g, 'STR_' + key), g))
        except sm.SigError as ex:
            print('  string %r: the plugin\'s own copy (%s)' % (s, ex))
            strs.append(None)
    # the console variables it declares
    cvars = []
    for name, ty, fl, mn, mx in ge.CVARS:
        v = {e: As[e]['cvars'].get(name) for e in B}
        if all(x is None for x in v.values()):
            cvars.append(None)
            continue
        if not all(x is not None for x in v.values()):
            # in some builds only: found there, and not found in the others (optional: then not declared)
            have = [e for e in B if v[e] is not None]
            g = {e: v[e][0] for e in have}
            sym = sm.ref_sym(have, g, 'cv_' + name)
            for e in B:
                if v[e] is None:          # not found there - or the program declares it itself (then the plugin does not)
                    assert sm.evaluate(e, sym)[1] == 0 or P.metaof(e).records.get((2, 0, name)), (name, e.tag)
            sym['optional'] = True
            P.syms.append(sym)
            cvars.append(sym['name'])
            print('  %s: in %s only (optional)' % (name, ', '.join(e.tag for e in have)))
            continue
        g = {e: v[e][0] for e in B}
        cvars.append(P.data_ref(g, 'cv_' + name))
        for x in P.syms:                  # a variable not found is only not declared
            if x['name'] == cvars[-1]:
                x['optional'] = True
    return P, fields, sites, targets, sig, strs, cvars


def main():
    an = analyse_all()
    L = ['/* generated by tools/gen_sigs.py - do not edit. What Sam2017_MoreConsoleCommandsSED looks for in the program:',
         '   a set of places for the editor and one for the game (sam2017_meta.h SigPlaceSet), and the constants that do',
         '   not depend on the build. -1: a place that program does not have (or a string of the plugin\'s own). */', '']
    L.append('#define NUM_SITES %d' % len(ge.SITES))
    for i, name in enumerate(ge.SITES):
        L.append('#define SITE_%-18s %d   /* %s */' % (name, i, ge.SITE_WHAT[name]))
    L.append('#define NUM_DEVFLAG_SITES %d' % ge.NUM_DEVFLAG)
    L.append('#define NUM_SIG_SITES 3')
    L.append('static const unsigned char k_sigLen[NUM_SIG_SITES] = { 5, 2, 5 };   /* call SigWrite ; jne +37h ; call SigWrite */')
    L.append('#define NAME_GETTER_LEN %d   /* mov rcx,[rcx+18h] ; jmp IdToString */' % ge.NAME_GETTER_LEN)
    L.append('#define NUM_TST_FUNCTIONS %d' % len(TST_NAMES))
    L.append('static const char *const k_tstNames[NUM_TST_FUNCTIONS] = { %s };' % ', '.join('"%s"' % n for n in TST_NAMES))
    L.append('#define TEXT_SAVE_LEN %d' % len(ge.TEXT_SAVE_ORIG))
    L.append('static const unsigned char k_textSaveOrig[TEXT_SAVE_LEN] = { %s };   /* test edi,edi ; je +28h ; lea rdx,[rsp+30h] */'
             % ', '.join('0x%02X' % c for c in ge.TEXT_SAVE_ORIG))
    L.append('')
    L.append('/* the strings the declarations point at: the program\'s own (k_str: the plugin\'s copy where it has none) */')
    L.append('#define NUM_STRINGS %d' % len(ge.STRINGS))
    for i, (key, s) in enumerate(ge.STRINGS):
        L.append('#define STR_%-10s %2d   /* "%s" */' % (key, i, s))
    L.append('#define STR_NONE       -1')
    L.append('static const char *const k_str[NUM_STRINGS] = { %s };' % ', '.join('"%s"' % s for k, s in ge.STRINGS))
    L.append('')
    L.append('/* the console variables: name, type (one of the strings), declaration flags, "min"/"max" values or STR_NONE */')
    L.append('typedef struct CVarDef { const char *name; int type; unsigned int flags; int minValue, maxValue; } CVarDef;')
    L.append('#define NUM_CVARS_EXE %d' % len(ge.CVARS))
    L.append('#define CVAR_DEFS \\')
    for name, ty, fl, mn, mx in ge.CVARS:
        L.append('    { %-36s STR_%-6s 0x%05X, %s, %s }, \\' % ('"%s",' % name, ge.STRING_KEY[ty] + ',', fl,
                 'STR_' + ge.STRING_KEY[mn] if mn else 'STR_NONE', 'STR_' + ge.STRING_KEY[mx] if mx else 'STR_NONE'))
    L.append('')
    FIELD_NAMES = ('RegisterDeclarations', 'GetGlobalCmdHandler', 'RegisterCommand', 'RegisterShortcut', 'DevFlag',
                   'IdToString', 'ChildEnum', 'DumpAtlas', 'AtlasArray', 'AtlasMutex', 'MutexLock', 'MutexUnlock',
                   'ThreadId', 'TEXT_SAVE', 'MemberNameGetter', 'SearchSection', 'SearchResults', 'FilterMatch',
                   'LocalChildren', 'FindNode', 'FindSymbol', 'TstTable', 'SdbDebugBreak', 'SigWrite')
    L.append('/* the places of the program a field of ExeBuild is (FIELD_ order) */')
    L.append('#define NUM_FIELDS %d' % len(FIELD_NAMES))
    for i, n in enumerate(FIELD_NAMES):
        L.append('#define FIELD_%-22s %d' % (n, i))
    L.append('#define FIELD_PTRS(b) { %s }' % ', '.join('&(b)->rva%s' % n for n in FIELD_NAMES))
    L.append('typedef struct ProgramPlaces {')
    L.append('    const SigPlaceSet *set;')
    L.append('    short field[NUM_FIELDS], site[NUM_SITES], siteTarget[NUM_SITES], sig[NUM_SIG_SITES], str[NUM_STRINGS], cvar[NUM_CVARS_EXE];')
    L.append('} ProgramPlaces;')
    L.append('')
    sets = []
    for kind, prog, prefix in (('editor', ge.EDITOR, 'ed'), ('game', ge.GAME, 'gm')):
        items = [an[(d, prog)] for d in ('7 June 2019', '19 November 2026', '27 November 2026')]
        P, fields, sites, targets, sig, strs, cvars = build_set(kind, items)
        text, index = c_place_set(P, prefix, '%s: %d places (%d by patterns), %d checks' % (
            prog, len(index_names := P.names()), len(P.syms), len(P.checks)))
        L.append(text)
        ix = lambda n: index[n] if n is not None else -1
        L.append('static const ProgramPlaces g_%sPlaces = { &g_%sSet,' % (prefix, prefix))
        L.append('    { %s },' % ', '.join(str(ix(fields.get(n))) for n in FIELD_NAMES))
        L.append('    { %s },' % ', '.join(str(ix(s)) for s in sites))
        L.append('    { %s },' % ', '.join(str(ix(s)) for s in targets))
        L.append('    { %s },' % ', '.join(str(ix(s)) for s in (sig + [None] * 3)[:3]))
        L.append('    { %s },' % ', '.join(str(ix(s)) for s in strs))
        L.append('    { %s } };' % ', '.join(str(ix(s)) for s in cvars))
        L.append('')
        print('%s: %d places (%d patterns, %d derived), %d checks' % (kind, len(P.names()), len(P.syms), len(P.meta), len(P.checks)))
        sets.append((kind, P))
        ei = exe('edint')
        if kind == 'editor':
            miss = [s['name'] for s in P.syms if sm.evaluate(ei, s)[1] != 1]
            print('internal editor: places not found exactly once:', miss)
    npat = max(sum(len(x['alts']) for x in P.syms) for k, P in sets)
    nbytes = max(sum(len(a['hex'].split()) for x in P.syms for a in x['alts']) for k, P in sets)
    nval = max(len(P.names()) for k, P in sets)
    L.insert(4, '#define SIG_MAX_PATTERNS %d\n#define SIG_MAX_BYTES %d\n#define MAX_PLACES %d\n'
                '#include "sam2017_sig.h"\n#include "sam2017_meta.h"\n' % (npat, nbytes, nval))
    open(os.path.join(HERE, '..', 'src', 'places.h'), 'w').write('\n'.join(L) + '\n')

main()
