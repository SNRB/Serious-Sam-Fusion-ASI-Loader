"""Writes ../src/pkg_AnimButtonTweak.h: the package of Sam2017_AnimButtonTweak.asi for asi_plugin.c.

One byte of the editor: in the animation editor's button layout, lea r9d,[rdi+0x66] becomes lea r9d,[rdi+0x62]. The
place is found by a pattern of the code around it (made so that it is found exactly once in each known editor build:
7 June 2019 at 0x14186C38B, 19 November 2026 at 0x1418AC2EB, 27 November 2026 at 0x1418AC2DB) and the function that
holds it is checked to be the same code as in those builds. Needs the sigkit of _PortTools (SIGKIT, built with its
build.sh) and the editor exes in SAM2017_EXES (Sam2017_SeriousEditorOLD.exe, Sam2017_SeriousEditor.exe,
Sam2017_SeriousEditor_1.exe).
    python3 gen_pkg.py
"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(HERE, '..', '..', '_PortTools')
sys.path.insert(0, os.environ.get('SIGKIT', os.path.join(TOOLS, 'sigkit')))
sys.path.insert(0, os.path.join(TOOLS, 'pkg2'))
import sigmaker as sm
from builds import exe, EDITORS
import pkg2emit

SITE = {'ed19': 0x14186C38B, 'ed26': 0x1418AC2EB, 'ed27': 0x1418AC2DB}

def main():
    B = [exe(t) for t in EDITORS]
    gt = {e: SITE[e.tag] - e.base for e in B}
    for e in B:
        assert e.img[gt[e] - 3:gt[e] + 1] == bytes.fromhex('448d4f66'), e.tag      # lea r9d,[rdi+0x66]
    sym = sm.code_sym(B, gt, 'AnimButtonLayout', blank=[(0, 1)])      # found also when changed: then 'already changed'
    check = sm.function_check(B, gt, 'AnimButtonLayout', 'the animation editor button layout function')
    pkg = dict(which='editor', syms=[sym], check=[check],
               patch=[dict(kind='bytes', site='AnimButtonLayout', old=b'\x66', new=b'\x62',
                           what='lea r9d,[rdi+0x66] -> lea r9d,[rdi+0x62]')])
    pkg2emit.emit(os.path.join(HERE, '..', 'src', 'pkg_AnimButtonTweak.h'), 'AnimButtonTweak', [pkg],
                  'One byte of the editor, found by its code.')
    print(sym['alts'][0]['hex'], 'check', check[1])
    ei = exe('edint')
    v, n = sm.evaluate(ei, sym)
    print('internal editor (not one of the three):', hex(v + ei.base) if v is not None else None, n,
          'check holds:', sm.check_holds(ei, check, v) if v is not None else None)

main()
