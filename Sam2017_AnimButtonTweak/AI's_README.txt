# 5 — `Sam2017_AnimButtonTweak.asi`  (editor only)

Reproduces your one-byte editor edit (the animation-playback button) at run time, in memory: in the animation
editor's button layout, `lea r9d,[rdi+0x66]` becomes `lea r9d,[rdi+0x62]`. The .exe files are not modified.

It was made from the editors of 7 June 2019, 19 November 2026 and 27 November 2026, and it is not tied to them (see
"Changes" below). In the game (`Sam2017_Unrestricted.exe`) it does nothing.

## Changes

**11 December 2026 — no longer tied to the three builds**
- The plugin no longer recognizes the editor by its date and checksum, and it no longer carries one package per
  build. It finds the byte it changes in the editor it is loaded into, by a pattern of the code around it (with the
  addresses that differ between builds left out, and the byte itself, so it is also found when it was already
  changed), and it checks that the whole function that holds it is the same code as in the builds it was made from
  (a hash of the function, with the addresses left out). An update of the editor that leaves that function as it was
  does not stop it. If the place is not found exactly once, or the function is different, it changes nothing and says
  so in a message box: "This version of the program is not compatible with it: ... The program may have been updated;
  the plugin needs an update for it."
- It works only in the programs named `Sam2017_SeriousEditor.exe` (where it applies) and `Sam2017_Unrestricted.exe`
  (where it does nothing); any other program: nothing.
- What it changes in the three known editors is exactly what it changed before (checked with the test loader):

      7 June 2019 editor:       0x14186C38B   0x66 -> 0x62
      19 November 2026 editor:  0x1418AC2EB   0x66 -> 0x62
      27 November 2026 editor:  0x1418AC2DB   0x66 -> 0x62

  It also applies to the internal editor of 2022 (an editor it was not made from), at its own place.
- It is independent of the other plugins and works with all of them loaded together, in any order.

**7 December 2026** — a third package, for the editor of 27 November 2026 (the same instruction at another address).

**19 November 2026** — one package per editor build; the plugin applied the one whose identity matched the running
editor.

## Install
Put `Sam2017_AnimButtonTweak.asi` in the `plugins` folder next to `Sam2017_SeriousEditor.exe`, with the `msimg32.dll`
(or `winmm.dll`) loader next to the exe.

## Build
```
./build.sh                 # -> out/Sam2017_AnimButtonTweak.asi
```
Needs only clang, lld-link and llvm-dlltool (LLVM 18): the package (`src/pkg_AnimButtonTweak.h`) is in the folder.

To make the package again (after changing the patch, or to add a build the pattern is made from):
```
SAM2017_EXES=/folder/with/the/exes python3 tools/gen_pkg.py
```
It reads the three editors (`Sam2017_SeriousEditorOLD.exe` of 7 June 2019, `Sam2017_SeriousEditor.exe` of
19 November 2026, `Sam2017_SeriousEditor_1.exe` of 27 November 2026; they are only read) and needs the sigkit of
`_PortTools` (its `build.sh` builds the small helper library it uses).

## Files
- `src/asi_plugin.c` — the shared runtime of the package plugins (the same file in AnimButtonTweak, CellShaded,
  EditorScriptFunctions and MultiPathMarker): finds the places, runs the checks, applies the package
- `src/pkg_AnimButtonTweak.h` — the package: the pattern of the place, the check, the patch (made by `tools/gen_pkg.py`)
- `src/pkg_types.h`, `src/sam2017_sig.h`, `src/sam2017_meta.h`, `src/sam2017_x64.h` — the package format and the
  finding / checking code (copies of `_PortTools/pkg2` and `_PortTools/sigkit`)
- `src/common.h`, `src/win_min.h`, `src/kernel32.def` — shared support
- `tools/gen_pkg.py` — writes the package

## Requires
`clang`, `lld-link`, `llvm-dlltool` (targeting `x86_64-pc-windows-msvc`); `python3` and the sigkit only to make the
package again.
