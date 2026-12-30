#!/bin/sh
# Builds SDL3 (static), PS2Recomp-plus with this kit's patch, and the kit folder.
#   build-runtime.sh <windows|linux> <work dir> <output folder>
set -eu
TARGET=$1
mkdir -p "$2" "$3"
W=$(cd "$2" && pwd); OUT=$(cd "$3" && pwd); KIT=$(cd "$(dirname "$0")" && pwd)

PLUS_REPO=https://github.com/joao-rab/PS2Recomp-plus.git
PLUS_COMMIT=240c2b4453cd94d99801f9a7d07bf799d17abb20   # the base of ps2recomp-plus.patch
SDL_VERSION=3.4.22
SDL_SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427

if [ "$TARGET" = windows ]; then
  # the tools run on the player's PC, which has no MinGW DLLs
  CM="-DCMAKE_TOOLCHAIN_FILE=$KIT/mingw.cmake -DCMAKE_EXE_LINKER_FLAGS=-static"
else
  CM="-DCMAKE_C_COMPILER=${CC:-gcc} -DCMAKE_CXX_COMPILER=${CXX:-g++}"
fi

curl -fsSL --retry 3 -o "$W/sdl.tar.gz" "https://github.com/libsdl-org/SDL/releases/download/release-$SDL_VERSION/SDL3-$SDL_VERSION.tar.gz"
echo "$SDL_SHA256  $W/sdl.tar.gz" | sha256sum -c -
tar -xzf "$W/sdl.tar.gz" -C "$W"
cmake -S "$W/SDL3-$SDL_VERSION" -B "$W/sdl-build" -G Ninja $CM -DCMAKE_BUILD_TYPE=Release -DSDL_SHARED=OFF \
  -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF -DCMAKE_INSTALL_PREFIX="$W/sdl"
cmake --build "$W/sdl-build"
cmake --install "$W/sdl-build"
mkdir -p "$W/sdl/share/licenses/SDL3"
cp "$W/SDL3-$SDL_VERSION/LICENSE.txt" "$W/sdl/share/licenses/SDL3/LICENSE.txt"

git clone -q "$PLUS_REPO" "$W/plus"
git -C "$W/plus" checkout -q "$PLUS_COMMIT"
git -C "$W/plus" submodule update --init --recursive
git -C "$W/plus" apply --whitespace=nowarn "$KIT/ps2recomp-plus.patch"
sh "$KIT/setup/add_translations.sh" "$W/plus" "$W/src"

cmake -S "$W/src" -B "$W/build" -G Ninja $CM -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$W/sdl" \
  -DPS2X_ENABLE_LTO=OFF -DPS2X_ENABLE_SCCACHE=OFF -DPS2X_ENABLE_AGRESSIVE_LOGS=OFF -DPS2X_ENABLE_FFMPEG=OFF \
  -DPS2X_BUILD_STUDIO=OFF -DPS2X_BUILD_ANALYZER=OFF -DPS2X_BUILD_TEST=OFF -DPS2X_BUILD_GS_REPLAY=OFF \
  -DPS2X_ENABLE_DEBUG_UI=ON
cmake --build "$W/build" --target ps2EntryRunner ps2_recomp
SRC="$W/src" BW="$W/build" SDL="$W/sdl" TARGET="$TARGET" sh "$KIT/setup/make_kit.sh" "$OUT"
