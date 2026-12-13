# Sam2017_EditorScriptFunctions.asi  (editor only)

Adds script functions to Serious Editor (`Sam2017_SeriousEditor.exe`). It was made from the editors of 7 June 2019,
19 November 2026 and 27 November 2026, and it is not tied to them (see "Changes" below).

## What it does
Adds script functions to the editor's scripting:

- `edtSaveResource` (a resource) and `edtSaveResourceAs` (a resource and a file name) save a resource (not a world),
  with the editor's own checks (read-only files, resources loaded without edit data, resources stored inside another
  file, a file already used by a resource of another type);
- `edtCopyResource` (a resource and a file name) saves a copy of a resource to a file of its own;
- `edtCountMemberArrayElements` and `edtMoveMemberArrayElementUp` (a data path, and for the second an element index)
  work on an array member of the one selected object.

(The parameter names in the plugin are `prsResource`, `prsSource`, `strFileName`, `strDataPath` and `iElement`.)

They are registered with the editor's metadata while the editor starts (the call in one of its static initializers
is redirected to the plugin), so this plugin, like MultiPathMarker, must be loaded by the `msimg32.dll` loader before
the program starts. In the game (`Sam2017_Unrestricted.exe`) it does nothing.

## Changes

**11 December 2026 — no longer tied to the three builds**
- The plugin no longer recognizes the editor by its date and checksum, and it no longer carries one package per
  build. It holds the feature's code once, and finds everything it uses in the editor it is loaded into:
  - each editor function, piece of code or data the feature's code refers to (51 places) by a pattern of the code
    around it, with the addresses that differ between builds left out (a function by its own code, data by the code
    that uses it), each found exactly once;
  - the call it redirects through the editor's own type descriptions: the static initializer that registers the
    declarations holding the script function `edtConvertResourceToType` (as before), whose call must still go to the
    editor's `RegisterMetaData`.
  Then it checks the editor functions it calls or changes (39 of them): each must be the whole same code as in the
  builds it was made from (a hash of it, with the addresses left out). An update of the editor that leaves those
  functions as they were does not stop it. If a place is not found exactly once, or one of those functions is
  different, it changes nothing and says so in a message box: "This version of the program is not compatible with
  it: ... The program may have been updated; the plugin needs an update for it."
- It works only in the programs named `Sam2017_SeriousEditor.exe` (where it applies) and `Sam2017_Unrestricted.exe`
  (where it does nothing); any other program: nothing.
- On the three known editors it makes exactly the change it made before and its code is the same code (the test
  loader compared the old and the new plugin: the same call redirected, the image of the feature the same apart from
  where it is). It also applies to the internal editor of 2022, which it was not made from.
- It is independent of the other plugins and works with all of them loaded together, in any order. When another
  plugin of the set registers changed declarations in the same way, the editor's own declarations stay readable to
  the others.

**7 December 2026** — a third package, for the editor of 27 November 2026 (`pkg/EditorScriptFunctions_editor_2026b.pkg`,
the 19 November package moved to that build function by function).

**19 November 2026** — the source of this feature (`sra.c`) was not among the files, only the compiled `.asi`, so the
update was made on its package: `pkg/EditorScriptFunctions_editor_2019.pkg` is the package of the shipped `.asi`,
`pkg/EditorScriptFunctions_editor_2026.pkg` the same code moved to the editor of 19 November 2026. The plugin carried
the packages and applied the one whose identity matched the running editor.

## Install
Put `Sam2017_EditorScriptFunctions.asi` in the `plugins` folder next to `Sam2017_SeriousEditor.exe`, with the
`msimg32.dll` loader next to the exe.

## Build
```
./build.sh                 # -> out/Sam2017_EditorScriptFunctions.asi
```
Needs only clang, lld-link and llvm-dlltool (LLVM 18): the package (`src/pkg_EditorScriptFunctions.h`) is in the folder.

To make the package again:
```
SAM2017_EXES=/folder/with/the/exes python3 tools/gen_pkg.py
```
It reads the three packages in `pkg/` (the feature's code, linked for each of the three editors) and the three editors
(`Sam2017_SeriousEditorOLD.exe` of 7 June 2019, `Sam2017_SeriousEditor.exe` of 19 November 2026,
`Sam2017_SeriousEditor_1.exe` of 27 November 2026; they are only read): the feature's code must be the same in the three
packages apart from its references into the editor, and every reference becomes a place found by a pattern. Needs the
sigkit and pkg2 of `_PortTools` (the sigkit's `build.sh` builds the small helper library it uses).

## Files
- `src/asi_plugin.c` — the shared runtime of the package plugins (the same file in AnimButtonTweak, CellShaded,
  EditorScriptFunctions and MultiPathMarker): finds the places, runs the checks, maps the feature's code next to the
  editor and applies the patch
- `src/pkg_EditorScriptFunctions.h` — the package (made by `tools/gen_pkg.py`)
- `src/pkg_types.h`, `src/sam2017_sig.h`, `src/sam2017_meta.h`, `src/sam2017_x64.h` — the package format and the
  finding / checking code (copies of `_PortTools/pkg2` and `_PortTools/sigkit`)
- `src/common.h`, `src/win_min.h`, `src/kernel32.def` — shared support
- `pkg/*.pkg` — the feature's packages of the three editors (the input of `tools/gen_pkg.py`)
- `tools/gen_pkg.py` — writes the package
