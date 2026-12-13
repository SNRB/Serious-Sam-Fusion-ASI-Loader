# 4 — `Sam2017_CellShaded.asi`  (editor + game)

Adds the "CellShaded" shader to Serious Editor (`Sam2017_SeriousEditor.exe`) and the game (`Sam2017_Unrestricted.exe`).
It was made from the executables of 7 June 2019, 19 November 2026 and 27 November 2026, and it is not tied to them
(see "Changes" below).

## What it does
Adds a new shader, **"CellShaded"**, next to "Standard" in the material Shader list — a copy of Standard with a
cartoon/cel look: flat lighting with a sharp terminator line, sharpened shadow edges, and a tintable/brightenable
ambient ("shaded") part, controlled by a new **"Cel shading"** material group (shade colour, shade intensity, shadow
sharpness, shadow threshold, ambient flatness). It draws with its own clone of Standard's render function and its own
pixel programs, leaving Standard untouched.

## Changes

**11 December 2026 — no longer tied to the six executables**
- The plugin no longer recognizes the executable by its date and checksum, and it no longer carries one package per
  executable. It holds the feature's code once for the editor and once for the game, and finds everything it uses in
  the program it is loaded into (60 places in all):
  - every function, piece of code or data of the program that the feature's code refers to, by a pattern of the code
    around it with the addresses that differ between builds left out, each found exactly once, or through the
    program's own type descriptions (the functions of the CStandardShader class, for example);
  - the vtables it copies for its classes (they are copied from the running program) and Standard's render function,
    which it copies and relocates in the running program as before;
  - the place it changes: the end of the shader registration (a tail call), which must still go where it went.
  Then it checks the functions and data it relies on (47 of them): each must be the same code or data as in the
  builds it was made from (a hash of it, with the addresses left out). An update of the program that leaves those as
  they were does not stop it. If a place is not found exactly once, or one of them is different, it changes nothing
  and says so in a message box: "This version of the program is not compatible with it: ... The program may have been
  updated; the plugin needs an update for it."
- It works only in the programs named `Sam2017_SeriousEditor.exe` and `Sam2017_Unrestricted.exe`; any other program:
  nothing.
- On the six known executables it makes exactly the change it made before, and its code and data are the same apart
  from where they are, with one correction for the executables of 27 November 2026: the version of 7 December gave
  the CellShaded classes, as the function that deletes an object (entry 2 of the CStandardShader function table that
  they copy), a twin of the right function. In those two executables two functions have the same code apart from
  the function they call at their end, and the configuration made for that build (`cfg/editor26b.json`,
  `cfg/unrestricted26b.json`, `eng_meta_DeleteObject`) named the wrong one. The new plugin takes the function from the
  program's own declaration of CStandardShader, as the program itself uses it (`0x1416EE260` in the editor,
  `0x140AA98A0` in the game, instead of `0x1401CD490` / `0x1408FC8D0`); the two configuration files are corrected.
  (The builds of 2019 and of 19 November were right.)
- It also applies to the internal editor of 2022, which it was not made from.
- It is independent of the other plugins and works with all of them loaded together, in any order.

**7 December 2026** — packages for the executables of 27 November 2026 (`cfg/editor26b.json`,
`cfg/unrestricted26b.json`, made from the 19 November configurations with the two November builds matched function by
function).

**19 November 2026** — packages for the executables of 19 November 2026 (`cfg/editor26.json`,
`cfg/unrestricted26.json`); the plugin carried one package per executable and applied the one whose identity matched
the running exe.

**Buildable again** — the parts that were lost from the conversation (`cs.c`, `CellShadedShader.psh` and the
package-build helpers) were recovered from the shipped `.asi` (see "How faithful the recovery is" below).

## To build
```
./build.sh                 # -> out/Sam2017_CellShaded.asi
```
Needs only clang, lld-link and llvm-dlltool (LLVM 18): the package (`src/pkg_CellShaded.h`) is in the folder.

To make the package again (after changing `src/cs.c` or the shader):
```
SAM2017_EXES=/folder/with/the/exes python3 tools/gen_pkg.py CellShaded
```
It compiles `src/cs.c` (with `src/CellShadedShader.psh` turned into a C string include in `out/obj/`), links it at a
nominal address above the program, and makes the places, patterns and checks from `cfg/*.json` (the addresses of
everything the feature uses in the six known executables) and the six executables themselves
(`Sam2017_SeriousEditorOLD.exe`, `Sam2017_UnrestrictedOLD.exe` of 7 June 2019, `Sam2017_SeriousEditor.exe`,
`Sam2017_Unrestricted.exe` of 19 November 2026, `Sam2017_SeriousEditor_1.exe`, `Sam2017_Unrestricted_1.exe` of
27 November 2026; they are only read). Needs clang (LLVM 18) and the sigkit and pkg2 of `_PortTools` (the sigkit's
`build.sh` builds the small helper library it uses).

## Files here
- `src/cs.c` — **recovered** feature source: the shader and argument classes, metadata, constants, program
  compilation and the set-up of the render-function copy
- `src/CellShadedShader.psh` — **recovered** pixel-shader source. It is the exact text embedded in the `.asi`,
  comments included.
- `src/asi_plugin.c` — the shared runtime of the package plugins (the same file in AnimButtonTweak, CellShaded,
  EditorScriptFunctions and MultiPathMarker): finds the places, runs the checks, maps the feature next to the program,
  copies the vtables and the render function, applies the patch
- `src/pkg_CellShaded.h` — the package (made by `tools/gen_pkg.py`)
- `src/pkg_types.h`, `src/sam2017_sig.h`, `src/sam2017_meta.h`, `src/sam2017_x64.h` — the package format and the
  finding / checking code (copies of `_PortTools/pkg2` and `_PortTools/sigkit`)
- `src/common.h`, `src/win_min.h`, `src/kernel32.def` — shared support
- `tools/gen_pkg.py` — writes the package (it replaced `build_pkg.py`, which built one package per executable);
  the same tool makes the package of MultiPathMarker
- `tools/coff_link.py`, `tools/patch_exe3.py`, `tools/patch_exe5.py` — **rewritten** helpers: COFF reader/linker, PE
  reader, and the function-clone logic that copies and relocates Standard's render function
- `cfg/editor5.json`, `cfg/unrestricted5.json`, `cfg/editor26.json`, `cfg/unrestricted26.json`, `cfg/editor26b.json`,
  `cfg/unrestricted26b.json` — the addresses of everything the feature uses in each of the six known executables

## How faithful the recovery is
- `cs.c` compiles to exactly the code and data of the original package, for the editor and for the game. Strings,
  metadata and the shader text are original. The C code is proven equivalent by the byte-identical output.
  Identifiers, comments and layout are reconstructed, so they may read differently from the lost text.
- The three helpers and the configs are working rewrites, not the lost files' text; they produced identical
  packages. The configs only hold the entries of MultiPathMarker and CellShaded.
- Until 11 December 2026 this folder rebuilt the shipped `.asi` byte for byte (with LLVM 18: SHA-256
  `2c8fbc505c0cb48f06a82f0621e520bd4dcd9ee4b657cdfc65208df54fccfdf8` for the 2019 version), which is what proves the
  recovered sources to be the same code. The plugin is now made differently (one image found in the running program
  instead of one package per executable), but the feature in it is still compiled from the same `src/cs.c` and the
  test loader shows the same image as in the previous plugins.
- The shader text is embedded as `<file>.inc` (one quoted C string line per line) because clang 18 has no `#embed`.
- `asi_plugin.c` has one fix, in `fail()`: `Text box;` is now `static Text box;`. That is what the shipped `.asi`
  files were built from. `Text` is about 4 KB, and the runtime is built with `-mno-stack-arg-probe`, so the stack
  version risked a crash whenever the error box was shown.
