#!/bin/sh
# Builds Sam2017_MultiPathMarker.asi: the shared plugin runtime src/asi_plugin.c with this feature's package
# src/pkg_MultiPathMarker.h embedded.
#
# The package is made by tools/gen_pkg.py (python3 tools/gen_pkg.py MultiPathMarker) from the feature (src/mpm.c),
# cfg/ (the program addresses of the six known builds) and the six exes: one image for the editor and one for the game,
# whose references into the program are found in the running program (see tools/gen_pkg.py). Building the plugin needs
# only clang + lld-link + llvm-dlltool (LLVM 18).
set -e
cd "$(dirname "$0")"
B=out; mkdir -p "$B"
CF="--target=x86_64-pc-windows-msvc -O2 -fno-builtin -ffreestanding -fno-stack-protector -mno-stack-arg-probe -fasynchronous-unwind-tables -Wall -Wextra -Wno-unused-function -Werror"
LF="/nodefaultlib /machine:x64 /subsystem:windows /entry:DllMain /dll /opt:ref /opt:icf /guard:no /Brepro /dynamicbase /nxcompat /highentropyva"
llvm-dlltool -m i386:x86-64 -d src/kernel32.def -l "$B/kernel32.lib"
clang $CF -Isrc -DPKG_HEADER='"pkg_MultiPathMarker.h"' -c src/asi_plugin.c -o "$B/plugin.obj"
lld-link $LF /out:"$B/Sam2017_MultiPathMarker.asi" "$B/plugin.obj" "$B/kernel32.lib"
rm -f "$B"/*.lib "$B"/*.exp "$B"/*.obj
ls -la "$B/Sam2017_MultiPathMarker.asi"
