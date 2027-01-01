#!/bin/sh
# Linux: makes the DLL of this mod out of all .c files in this folder, with the compiler of the launcher.
cd "$(dirname "$0")" || exit 1
name=$(basename "$(dirname "$PWD")")
zig=../../../engine/zig/zig
[ -x "$zig" ] || zig=zig
export ZIG_GLOBAL_CACHE_DIR=/tmp/usm-mod-build ZIG_LOCAL_CACHE_DIR=/tmp/usm-mod-build
"$zig" cc -target x86-windows-gnu -shared -s -O2 -Wall -I. -o "../$name.dll" *.c || { echo "It did not work. The first line with 'error' says where."; exit 1; }
rm -f "../$name.lib" "../$name.pdb"
echo "Done: $name.dll. Now switch the mod on in the launcher, page \"Mods\"."
