#!/bin/sh
# Fills a kit folder with what the player's machine needs: the tools, the headers and the runtime libraries.
#   TARGET  windows (default; cross build with mingw-w64 posix) or linux
#   SRC     ps2recomp-plus with this kit's patch and menu texts (see add_translations.sh)
#   BW      its build for TARGET with SDL3, PS2X_ENABLE_DEBUG_UI=ON, PS2X_ENABLE_LTO=OFF and
#           PS2X_ENABLE_AGRESSIVE_LOGS=OFF (targets ps2EntryRunner and ps2_recomp)
#   SDL     SDL3 built static for TARGET (lib/libSDL3.a, share/licenses)
# Use: SRC=... BW=... SDL=... [TARGET=linux] sh make_kit.sh <output folder>
# The output folder receives kit/ and, for windows, Radiata-Setup.exe.
set -e
: "${SRC:?}" "${BW:?}" "${SDL:?}" "${1:?output folder}"
TARGET=${TARGET:-windows}
mkdir -p "$1"
OUT=$(cd "$1" && pwd); K="$OUT/kit"; HERE=$(cd "$(dirname "$0")" && pwd); REPO=$(cd "$HERE/.." && pwd)
if [ "$TARGET" = windows ]; then
  CXX=${KIT_CXX:-x86_64-w64-mingw32-g++-posix}; STRIP=x86_64-w64-mingw32-strip; E=.exe
  EXTRA="-Wa,-mbig-obj"; STATIC="-static -s -municode"
else
  CXX=${KIT_CXX:-g++}; STRIP=strip; E=
  EXTRA=; STATIC="-static-libstdc++ -static-libgcc -s"
fi
# the verbose logs fill log.txt with megabytes of sceSifSetDma lines
grep -q '^PS2X_ENABLE_AGRESSIVE_LOGS:BOOL=OFF' "$BW/CMakeCache.txt" ||
  { echo "configure BW with -DPS2X_ENABLE_AGRESSIVE_LOGS=OFF and rebuild it" >&2; exit 1; }
# Radiata's menu texts are not in ps2recomp-plus: build the copy made by add_translations.sh
grep -a -q "Speed up cutscenes (experimental)" "$(find "$BW" -name libps2_runtime.a | head -1)" ||
  { echo "BW lacks Radiata's menu texts: run add_translations.sh and build that copy" >&2; exit 1; }
rm -rf "$K"
mkdir -p "$K/tools" "$K/include/runtime/host" "$K/include/kernel" "$K/include/raylib" "$K/include/glfw" "$K/include/iop"
for d in data profile licenses defaults; do cp -r "$REPO/$d" "$K/$d"; done
cp "$BW/ps2xRecomp/ps2_recomp$E" "$K/tools/"
$CXX -O2 -std=gnu++20 $STATIC "$HERE/radiata_prepare.cpp" -o "$K/tools/radiata_prepare$E"
$STRIP "$K/tools/"*
# the player has no MinGW DLLs next to the tools (or worse, other versions in PATH)
if [ "$TARGET" = windows ] && x86_64-w64-mingw32-objdump -p "$K/tools/ps2_recomp.exe" | grep -qiE "DLL Name: lib(stdc|gcc|winpthread)"; then
  echo "link ps2_recomp.exe with -static" >&2; exit 1; fi
headers() { (cd "$1" && find . \( -name '*.h' -o -name '*.hpp' -o -name '*.inl' -o -name '*.inc' \) -exec cp --parents {} "$2" \;); }
headers "$SRC/ps2xRuntime/include" "$K/include/runtime"
headers "$SRC/ps2xRuntime/src/lib/Kernel" "$K/include/kernel"
cp "$SRC/ps2xRuntime/src/lib/host/host_overlay.h" "$K/include/runtime/host/"
headers "$BW/_deps/raylib-src/src" "$K/include/raylib"
headers "$BW/_deps/raylib-src/src/external/glfw/include" "$K/include/glfw"
headers "$SRC/ps2xIOP/include" "$K/include/iop"

L=$(mktemp -d)
# the two runner objects that do not depend on the game
F="-O2 -w -std=gnu++20 -msse4.1 $EXTRA -DNDEBUG -DPLATFORM_DESKTOP -DGRAPHICS_API_OPENGL_33 -DPS2X_ENABLE_IOP_RPC_TRACE=1 -DPS2_RUNTIME_LOGS=1 -DPS2X_ENABLE_DEBUG_UI=1"
I="$K/include"
INC="-I$I/runtime -I$I/kernel -I$I/raylib -I$I/glfw -I$I/iop -I$BW/_deps/rlimgui-src -I$BW/_deps/imgui-src"
$CXX $F $INC -c "$SRC/ps2xRuntime/src/main.cpp" -o "$L/main.o"
$CXX $F $INC -c "$SRC/ps2xRuntime/src/lib/ps2_debug_panel.cpp" -o "$L/ps2_debug_panel.o"
find_lib() { p=$(find "$BW" -name "$1" | head -1); [ -n "$p" ] || { echo "missing $1" >&2; exit 1; }; cp "$p" "$L/"; }
for a in libps2_runtime.a librlImGui.a libimgui.a libraylib.a libparallel-gs.a libgranite-vulkan.a libgranite-volk.a \
  libgranite-util.a libgranite-math.a libps2_state_zstd.a libps2_iop.a; do find_lib "$a"; done
cp "$SDL/lib/libSDL3.a" "$L/"
$STRIP -g "$L/"*.a "$L/"*.o
# same order as the link line of ps2EntryRunner
if [ "$TARGET" = windows ]; then
  SYSTEM1="-lm -lkernel32 -luser32 -lgdi32 -limm32 -lole32 -loleaut32 -lversion -luuid -ladvapi32 -lsetupapi -lshell32 -ldinput8"
  SYSTEM2="-lopengl32 -lglu32 -lwinmm -lkernel32 -luser32 -lgdi32 -lwinspool -lshell32 -lole32 -loleaut32 -luuid -lcomdlg32 -ladvapi32"
else
  SYSTEM1=
  # by file name: the player needs no -dev packages
  SYSTEM2="-l:libOpenGL.so.0 -l:libGLX.so.0 -lrt -lm -ldl -pthread"
fi
{
  printf '%s\n' main.o ps2_debug_panel.o libps2_runtime.a librlImGui.a libimgui.a libraylib.a libSDL3.a $SYSTEM1
  printf '%s\n' libparallel-gs.a libgranite-vulkan.a libgranite-volk.a libgranite-util.a libgranite-math.a \
    libps2_state_zstd.a libps2_iop.a libraylib.a $SYSTEM2
} > "$L/order.txt"
if [ "$TARGET" = windows ]; then (cd "$L" && zip -q -9 -r "$K/lib.zip" .); else (cd "$L" && tar -czf "$K/lib.tar.gz" .); fi
rm -rf "$L"

cp "$SRC/LICENSE" "$K/licenses/ps2recomp-GPL.txt"
cp "$SRC/ps2xRuntime/src/lib/host/Inter-LICENSE.txt" "$K/licenses/Inter.txt"
cp "$BW/_deps/raylib-src/LICENSE" "$K/licenses/raylib.txt"
cp "$SRC/ps2xRuntime/third_party/fsr1/LICENSE.txt" "$K/licenses/FSR1.txt"
find "$SDL/share/licenses" -type f -exec cp {} "$K/licenses/SDL3.txt" \;
[ "$TARGET" != windows ] || sh "$HERE/build_setup.sh" "$OUT/Radiata-Setup.exe"
