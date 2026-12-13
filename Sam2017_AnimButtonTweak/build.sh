#!/bin/sh
# Builds Sam2017_AnimButtonTweak.asi  (editor only): the shared plugin runtime src/asi_plugin.c with this feature's
# package src/pkg_AnimButtonTweak.h embedded. The package is made by tools/gen_pkg.py from the editor exes (it finds
# the place by its code, so the plugin works with any editor build where that code is the same); building the plugin
# needs only clang + lld-link + llvm-dlltool (LLVM 18).
set -e
cd "$(dirname "$0")"
B=out; mkdir -p "$B"
CF="--target=x86_64-pc-windows-msvc -O2 -fno-builtin -ffreestanding -fno-stack-protector -mno-stack-arg-probe -fasynchronous-unwind-tables -Wall -Wextra -Wno-unused-function -Werror"
LF="/nodefaultlib /machine:x64 /subsystem:windows /entry:DllMain /dll /opt:ref /opt:icf /guard:no /Brepro /dynamicbase /nxcompat /highentropyva"
llvm-dlltool -m i386:x86-64 -d src/kernel32.def -l "$B/kernel32.lib"
clang $CF -Isrc -DPKG_HEADER='"pkg_AnimButtonTweak.h"' -c src/asi_plugin.c -o "$B/plugin.obj"
lld-link $LF /out:"$B/Sam2017_AnimButtonTweak.asi" "$B/plugin.obj" "$B/kernel32.lib"
rm -f "$B"/*.lib "$B"/*.exp "$B"/*.obj
ls -la "$B/Sam2017_AnimButtonTweak.asi"
