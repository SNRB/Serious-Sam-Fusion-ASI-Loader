# 1 — ASI Loader (`msimg32.dll` / `winmm.dll`)

Builds **standalone** — no executable or package needed.

## Changes

**11 December 2026 — only the editor and the game load plugins**
- The loader now loads plugins only into the programs named `Sam2017_SeriousEditor.exe` and
  `Sam2017_Unrestricted.exe` (the name of the program file, case ignored). Any other program that loads it - another
  exe of the game in the same folder, for example - gets only the forwarded functions: the loader puts no hook on
  its entry point, writes no log and loads no plugin. So the plugins cannot be loaded into a program not meant to be
  modded through it.
- Checked with `test/loadertest.c`, which loads the built DLL the way Windows does into a made-up program under
  several names (`Sam2017_SeriousEditor.exe`, `Sam2017_Unrestricted.exe`, `SAM2017_UNRESTRICTED.EXE`, ... load
  plugins; `Sam2017.exe`, `Sam2017_SeriousEditor_Internal.exe`, `Sam2017_DedicatedServer.exe`,
  `Sam2017_Unrestricted.exe.bak`, ... do not).
- Nothing else changed: the same exports, the same entry-point hook, the same plugin folders.

Note: this is a check of the file name. It keeps the plugins out of the other programs of the game; it does not
stop someone who renames another program to one of those two names on purpose. The plugins themselves also check
the name, and each then checks the code it relies on.

**19 and 27 November 2026** — unchanged for those builds: the loader does not depend on the exe build (it hooks
whatever entry point the exe has), and the exes of both builds import `msimg32.dll` (`AlphaBlend`) and the same five
`winmm` functions (editor) as the exes of 7 June 2019, so `msimg32.dll` works for both programs and `winmm.dll` for
the editor only.

## What it is
A proxy DLL the game/editor already imports at launch. It forwards the real exports to the system DLL and, in
`Sam2017_SeriousEditor.exe` and `Sam2017_Unrestricted.exe` only, hooks the exe's entry point so every `*.asi` next to
the exe (and in `scripts\` / `plugins\`) is loaded before the C runtime starts. Full description in the source header
of `src/loader.c`.

## Build
```
./build.sh
```
Produces `out/msimg32.dll` and `out/winmm.dll`. **Install one**, next to the exe:
- `msimg32.dll` — works for the editor **and** the game (both import it). Recommended.
- `winmm.dll` — editor-only alternative (the game needs winmm functions this proxy doesn't forward).

## Test
```
gcc -O1 -o test/loadertest test/loadertest.c && test/loadertest out/msimg32.dll && test/loadertest out/winmm.dll
```
(Linux x86-64: maps the DLL, runs its `DllMain` in a made-up program under each name, and checks whether it hooks the
entry point, searches the plugin folders and writes its log.)

## Files
- `src/loader.c` — the loader (entry-point hook + plugin loading, only in the editor and the game)
- `src/winmm_exports.c` — the five winmm pass-through exports (only used by the winmm build)
- `src/common.h`, `src/win_min.h` — shared helpers and Win32 declarations
- `src/kernel32.def`, `src/msimg32.def`, `src/winmm.def` — import/export definitions
- `test/loadertest.c` — the test of the program names

## Requires
An LLVM toolchain that can target `x86_64-pc-windows-msvc`: `clang`, `lld-link`, `llvm-dlltool`.
