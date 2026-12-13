# 2 — `Sam2017_MultiPathMarker.asi`  (editor + game)

Adds the MultiPath marker entity to Serious Editor (`Sam2017_SeriousEditor.exe`) and the game
(`Sam2017_Unrestricted.exe`). It was made from the executables of 7 June 2019, 19 November 2026 and 27 November 2026,
and it is not tied to them (see "Changes" below).

## What it does
Adds a **MultiPath marker** entity to the editor and the game — the branching-path/route marker, rebuilt for Fusion so
Serious Sam 2 worlds that use it load and behave correctly. It is a new engine class derived from the existing
path-marker class, registered into the engine's metadata at startup (a "pre-CRT" feature: it must be applied in the
loader's start-up window, before the engine registers its classes).

## Changes

**11 December 2026 — no longer tied to the six executables**
- The plugin no longer recognizes the executable by its date and checksum, and it no longer carries one package per
  executable. It holds the feature's code once for the editor and once for the game, and finds everything it uses in
  the program it is loaded into (52 places in all):
  - every function, piece of code or data of the program that the feature's code refers to, by a pattern of the code
    around it with the addresses that differ between builds left out, each found exactly once, or through the
    program's own type descriptions;
  - the vtables it copies for its two classes (copied from the running program, as before from the exe);
  - the places it changes: the path marker's vtable entries and the calls it redirects (each must still hold or go
    where it did), and the static initializer that registers the path marker declarations (CPathMarkerProperties /
    CPathMarkerEntity), found through the type descriptions, whose call must still go to `RegisterMetaData`.
  Then it checks the functions and data it relies on (37 of them): each must be the same code or data as in the
  builds it was made from (a hash of it, with the addresses left out). An update of the program that leaves those as
  they were does not stop it. If a place is not found exactly once, or one of them is different, it changes nothing
  and says so in a message box: "This version of the program is not compatible with it: ... The program may have been
  updated; the plugin needs an update for it."
- It works only in the programs named `Sam2017_SeriousEditor.exe` and `Sam2017_Unrestricted.exe`; any other program:
  nothing.
- On the six known executables it makes exactly the changes it made before (26 places, checked with the test loader),
  and its code and data are the same apart from where they are. It also applies to the internal editor of 2022, which
  it was not made from.
- It is independent of the other plugins and works with all of them loaded together, in any order. Its registration
  keeps the program's own declarations of the path markers readable to the other plugins (AutoPatrol reads them).

**7 December 2026** — packages for the executables of 27 November 2026 (`cfg/editor26b.json`,
`cfg/unrestricted26b.json`, made from the 19 November configurations with the two November builds matched function by
function).

**19 November 2026** — packages for the executables of 19 November 2026 (`cfg/editor26.json`,
`cfg/unrestricted26.json`); the plugin carried one package per executable and applied the one whose identity matched
the running exe.

**Buildable again** — the parts that were lost from the conversation (`mpm.c` and the package-build helpers) were
recovered from the shipped `.asi` (see "How faithful the recovery is" below).

## To build
```
./build.sh                 # -> out/Sam2017_MultiPathMarker.asi
```
Needs only clang, lld-link and llvm-dlltool (LLVM 18): the package (`src/pkg_MultiPathMarker.h`) is in the folder.

To make the package again (after changing `src/mpm.c`):
```
SAM2017_EXES=/folder/with/the/exes python3 tools/gen_pkg.py MultiPathMarker
```
It compiles `src/mpm.c`, links it at a nominal address above the program, and makes the places, patterns and checks
from `cfg/*.json` (the addresses of everything the feature uses in the six known executables) and the six executables
themselves (`Sam2017_SeriousEditorOLD.exe`, `Sam2017_UnrestrictedOLD.exe` of 7 June 2019, `Sam2017_SeriousEditor.exe`,
`Sam2017_Unrestricted.exe` of 19 November 2026, `Sam2017_SeriousEditor_1.exe`, `Sam2017_Unrestricted_1.exe` of
27 November 2026; they are only read). Needs clang (LLVM 18) and the sigkit and pkg2 of `_PortTools` (the sigkit's
`build.sh` builds the small helper library it uses).

## Files here
- `src/mpm.c` — **recovered** feature source: the two classes, their vtables, metadata stream and registration glue
- `src/asi_plugin.c` — the shared runtime of the package plugins (the same file in AnimButtonTweak, CellShaded,
  EditorScriptFunctions and MultiPathMarker): finds the places, runs the checks, maps the feature next to the program,
  copies the vtables, applies the patches
- `src/pkg_MultiPathMarker.h` — the package (made by `tools/gen_pkg.py`)
- `src/pkg_types.h`, `src/sam2017_sig.h`, `src/sam2017_meta.h`, `src/sam2017_x64.h` — the package format and the
  finding / checking code (copies of `_PortTools/pkg2` and `_PortTools/sigkit`)
- `src/common.h`, `src/win_min.h`, `src/kernel32.def` — shared support
- `tools/gen_pkg.py` — writes the package (it replaced `build_pkg.py`, which built one package per executable);
  the same tool makes the package of CellShaded
- `tools/coff_link.py`, `tools/patch_exe3.py`, `tools/patch_exe5.py` — **rewritten** helpers (COFF reader/linker,
  PE reader, function-clone support)
- `cfg/editor5.json`, `cfg/unrestricted5.json`, `cfg/editor26.json`, `cfg/unrestricted26.json`, `cfg/editor26b.json`,
  `cfg/unrestricted26b.json` — the addresses of everything the feature uses in each of the six known executables

## How faithful the recovery is
- `mpm.c` compiles to exactly the code and data of the original package. Strings and metadata are original. The C
  code is proven equivalent by the byte-identical output. Identifiers, comments and layout are reconstructed, so
  they may read differently from the lost text.
- The three helpers and the configs are working rewrites, not the lost files' text; they produced identical
  packages. The configs only hold the entries of MultiPathMarker and CellShaded.
- Until 11 December 2026 this folder rebuilt the shipped `.asi` byte for byte (with LLVM 18: SHA-256
  `9b9c404a9b1be29bd71c830610520047e613074b480750b2d660714318c912d8` for the 2019 version), which is what proves the
  recovered source to be the same code. The plugin is now made differently (one image found in the running program
  instead of one package per executable), but the feature in it is still compiled from the same `src/mpm.c` and the
  test loader shows the same image as in the previous plugins.
- `asi_plugin.c` has one fix, in `fail()`: `Text box;` is now `static Text box;`. That is what the shipped `.asi`
  files were built from. `Text` is about 4 KB, and the runtime is built with `-mno-stack-arg-probe`, so the stack
  version risked a crash whenever the error box was shown.
