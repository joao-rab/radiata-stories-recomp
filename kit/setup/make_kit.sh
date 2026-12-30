#!/bin/sh
# Fills this kit with the runtime of ps2recomp-plus (run on Linux with mingw-w64 posix).
#   SRC  the copy of ps2recomp-plus made by add_translations.sh
#   BW   its MinGW build with SDL3, PS2X_ENABLE_DEBUG_UI=ON and PS2X_ENABLE_AGRESSIVE_LOGS=OFF
#        (ps2EntryRunner and ps2_recomp)
#   SDL  SDL3 for MinGW (lib/libSDL3.a, share/licenses)
# Use: SRC=... BW=... SDL=... sh make_kit.sh <Radiata-Kit2 folder>
set -e
: "${SRC:?}" "${BW:?}" "${SDL:?}" "${1:?kit folder}"
OUT=$(cd "$1" && pwd); K="$OUT/kit"; HERE=$(cd "$(dirname "$0")" && pwd)
CXX=x86_64-w64-mingw32-g++-posix
# the verbose logs fill log.txt with megabytes of sceSifSetDma lines
grep -q '^PS2X_ENABLE_AGRESSIVE_LOGS:BOOL=OFF' "$BW/CMakeCache.txt" ||
  { echo "configure BW with -DPS2X_ENABLE_AGRESSIVE_LOGS=OFF and rebuild it" >&2; exit 1; }
# Radiata's menu texts are not in ps2recomp-plus: build the copy made by add_translations.sh
grep -a -q "Speed up cutscenes (experimental)" "$(find "$BW" -name libps2_runtime.a | head -1)" ||
  { echo "BW lacks Radiata's menu texts: run add_translations.sh and build that copy" >&2; exit 1; }
rm -rf "$K/include" "$K/lib.zip"
mkdir -p "$K/tools" "$K/licenses" "$K/profile" "$K/include/runtime" "$K/include/kernel" "$K/include/raylib" "$K/include/glfw" "$K/include/iop"
cp "$BW/ps2xRecomp/ps2_recomp.exe" "$K/tools/"
$CXX -O2 -std=gnu++20 -static -s -municode "$HERE/radiata_prepare.cpp" -o "$K/tools/radiata_prepare.exe"
x86_64-w64-mingw32-strip "$K/tools/"*.exe
# the player has no MinGW DLLs next to the tools (or worse, other versions in PATH)
if x86_64-w64-mingw32-objdump -p "$K/tools/ps2_recomp.exe" | grep -qiE "DLL Name: lib(stdc|gcc|winpthread)"; then
  echo "link ps2_recomp.exe with -static" >&2; exit 1; fi
# the game profile (kit/profile) belongs to this kit, not to ps2recomp-plus
headers() { (cd "$1" && find . \( -name '*.h' -o -name '*.hpp' -o -name '*.inl' -o -name '*.inc' \) -exec cp --parents {} "$2" \;); }
headers "$SRC/ps2xRuntime/include" "$K/include/runtime"
headers "$SRC/ps2xRuntime/src/lib/Kernel" "$K/include/kernel"
mkdir -p "$K/include/runtime/host"
cp "$SRC/ps2xRuntime/src/lib/host/host_overlay.h" "$K/include/runtime/host/"
headers "$BW/_deps/raylib-src/src" "$K/include/raylib"
headers "$BW/_deps/raylib-src/src/external/glfw/include" "$K/include/glfw"
headers "$SRC/ps2xIOP/include" "$K/include/iop"

L=$(mktemp -d)
# the two runner objects that do not depend on the game
F="-O2 -w -std=gnu++20 -msse4.1 -Wa,-mbig-obj -DNDEBUG -DPLATFORM_DESKTOP -DGRAPHICS_API_OPENGL_33 -DPS2X_ENABLE_IOP_RPC_TRACE=1 -DPS2_RUNTIME_LOGS=1 -DPS2X_ENABLE_DEBUG_UI=1"
I="$K/include"
INC="-I$I/runtime -I$I/kernel -I$I/raylib -I$I/glfw -I$I/iop -I$BW/_deps/rlimgui-src -I$BW/_deps/imgui-src"
$CXX $F $INC -c "$SRC/ps2xRuntime/src/main.cpp" -o "$L/main.o"
$CXX $F $INC -c "$SRC/ps2xRuntime/src/lib/ps2_debug_panel.cpp" -o "$L/ps2_debug_panel.o"
find_lib() { p=$(find "$BW" -name "$1" | head -1); [ -n "$p" ] || { echo "missing $1" >&2; exit 1; }; cp "$p" "$L/"; }
for a in libps2_runtime.a librlImGui.a libimgui.a libraylib.a libparallel-gs.a libgranite-vulkan.a libgranite-volk.a \
  libgranite-util.a libgranite-math.a libps2_state_zstd.a libps2_iop.a; do find_lib "$a"; done
cp "$SDL/lib/libSDL3.a" "$L/"
x86_64-w64-mingw32-strip -g "$L/"*.a "$L/"*.o
# same order as the link line of ps2EntryRunner
printf '%s\n' main.o ps2_debug_panel.o libps2_runtime.a librlImGui.a libimgui.a libraylib.a libSDL3.a \
  -lm -lkernel32 -luser32 -lgdi32 -limm32 -lole32 -loleaut32 -lversion -luuid -ladvapi32 -lsetupapi -lshell32 -ldinput8 \
  libparallel-gs.a libgranite-vulkan.a libgranite-volk.a libgranite-util.a libgranite-math.a libps2_state_zstd.a \
  libps2_iop.a libraylib.a -lopengl32 -lglu32 -lwinmm -lkernel32 -luser32 -lgdi32 -lwinspool -lshell32 -lole32 \
  -loleaut32 -luuid -lcomdlg32 -ladvapi32 > "$L/order.txt"
(cd "$L" && zip -q -9 -r "$K/lib.zip" .)
rm -rf "$L"

cp "$SRC/LICENSE" "$K/licenses/ps2recomp-GPL.txt"
cp "$SRC/ps2xRuntime/src/lib/host/Inter-LICENSE.txt" "$K/licenses/Inter.txt"
cp "$BW/_deps/raylib-src/LICENSE" "$K/licenses/raylib.txt"
cp "$SRC/ps2xRuntime/third_party/fsr1/LICENSE.txt" "$K/licenses/FSR1.txt"
find "$SDL/share/licenses" -type f -exec cp {} "$K/licenses/SDL3.txt" \;
sh "$HERE/build_setup.sh" "$OUT/Radiata-Setup.exe"
