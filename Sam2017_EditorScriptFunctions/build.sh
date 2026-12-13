#!/bin/sh
# Builds Sam2017_EditorScriptFunctions.asi  (editor only): the shared plugin runtime src/asi_plugin.c with this
# feature's package src/pkg_EditorScriptFunctions.h embedded.
#
# The feature's own source (sra.c) is not part of this folder: its package is made by tools/gen_pkg.py from the three
# prebuilt packages of the feature in pkg/ (for the editors of 7 June 2019, 19 November 2026 and 27 November 2026) and
# those editor exes: one image for every editor build, whose references into the editor are found in the running
# editor by patterns (see tools/gen_pkg.py). Building the plugin needs only clang + lld-link + llvm-dlltool (LLVM 18).
set -e
cd "$(dirname "$0")"
B=out; mkdir -p "$B"
CF="--target=x86_64-pc-windows-msvc -O2 -fno-builtin -ffreestanding -fno-stack-protector -mno-stack-arg-probe -fasynchronous-unwind-tables -Wall -Wextra -Wno-unused-function -Werror"
LF="/nodefaultlib /machine:x64 /subsystem:windows /entry:DllMain /dll /opt:ref /opt:icf /guard:no /Brepro /dynamicbase /nxcompat /highentropyva"
llvm-dlltool -m i386:x86-64 -d src/kernel32.def -l "$B/kernel32.lib"
clang $CF -Isrc -DPKG_HEADER='"pkg_EditorScriptFunctions.h"' -c src/asi_plugin.c -o "$B/plugin.obj"
lld-link $LF /out:"$B/Sam2017_EditorScriptFunctions.asi" "$B/plugin.obj" "$B/kernel32.lib"
rm -f "$B"/*.lib "$B"/*.exp "$B"/*.obj
ls -la "$B/Sam2017_EditorScriptFunctions.asi"
