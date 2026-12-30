#!/bin/sh
# Checks a finished kit without the game: recompiles a made-up two-instruction program, compiles the game profile
# and links everything with the kit's libraries.   test-link.sh <kit folder> <c++ compiler> [wine]
set -e
K=$(cd "$1" && pwd); CXX=$2; RUN=$3
W=$(mktemp -d); mkdir -p "$W/runner" "$W/lib"
$(command -v python || command -v python3) - "$W" <<'PY'
import struct, sys
text = struct.pack("<II", 0x03E00008, 0)          # jr ra; nop
names = b"\0.text\0.shstrtab\0"
shoff = 0x1000 + len(text) + len(names)
shoff = (shoff + 15) & ~15
elf = bytearray(b"\x7fELF\x01\x01\x01" + bytes(9))
elf += struct.pack("<HHIIIIIHHHHHH", 2, 8, 1, 0x100000, 52, shoff, 0x20924001, 52, 32, 1, 40, 3, 2)
elf += struct.pack("<IIIIIIII", 1, 0x1000, 0x100000, 0x100000, len(text), len(text), 5, 16)
elf += bytes(0x1000 - len(elf)) + text + names
elf += bytes(shoff - len(elf)) + bytes(40)
elf += struct.pack("<IIIIIIIIII", 1, 1, 6, 0x100000, 0x1000, len(text), 0, 0, 16, 0)
elf += struct.pack("<IIIIIIIIII", 7, 3, 0, 0, 0x1000 + len(text), len(names), 0, 0, 1, 0)
open(sys.argv[1] + "/test.elf", "wb").write(elf)
open(sys.argv[1] + "/functions.csv", "w").write("Name,Start,End,Size\nFUN_00100000,0x100000,0x100008,8\n")
open(sys.argv[1] + "/config.toml", "w").write('[general]\ninput = "test.elf"\nghidra_output = "functions.csv"\noutput = "output"\n')
PY
E=; [ -f "$K/tools/ps2_recomp.exe" ] && E=.exe
(cd "$W" && $RUN "$K/tools/ps2_recomp$E" config.toml >recomp.log) || { cat "$W/recomp.log"; exit 1; }
cp "$W"/output/*.cpp "$W"/output/*.h "$W/runner/"
cp "$K"/profile/*.cpp "$K"/profile/*.h "$W/runner/"
# what radiata_prepare generates from the real game
cat > "$W/runner/radiata_overlays.cpp" <<'CPP'
#include "ps2_runtime.h"
#include <optional>
#include <span>
std::optional<PS2Runtime::RecompiledFunction> radiataResolveOverlay(std::span<const uint8_t>, uint32_t) { return std::nullopt; }
CPP
if [ -f "$K/lib.zip" ]; then $(command -v python || command -v python3) -m zipfile -e "$K/lib.zip" "$W/lib"; EXTRA="-Wa,-mbig-obj"; LINK="-static -s"
else tar -xzf "$K/lib.tar.gz" -C "$W/lib"; EXTRA=; LINK=-s; fi
F="-O1 -w -std=gnu++20 -msse4.1 $EXTRA -DNDEBUG -DPLATFORM_DESKTOP -DGRAPHICS_API_OPENGL_33 -DPS2X_ENABLE_IOP_RPC_TRACE=1 -DPS2_RUNTIME_LOGS=1"
I="$K/include"
for f in "$W"/runner/*.cpp; do
  $CXX $F "-I$W/runner" "-I$I/runtime" "-I$I/kernel" "-I$I/raylib" "-I$I/glfw" "-I$I/iop" -c "$f" -o "${f%.cpp}.o"
done
OBJECTS=$(ls "$W"/runner/*.o)
ORDER=$(while read -r line; do case $line in -*) echo "$line";; ?*) echo "$W/lib/$line";; esac; done < "$W/lib/order.txt")
$CXX $LINK $OBJECTS $ORDER -o "$W/game"
echo "kit links: ok"
rm -rf "$W"
