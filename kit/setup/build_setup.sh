#!/bin/sh
# Builds Radiata-Setup.exe with mingw-w64:  sh build_setup.sh [out.exe]
# KIT_VERSION (digits and dots, for example 1.0) goes into the program.
set -e
cd "$(dirname "$0")"
OUT="${1:-../../Radiata-Setup.exe}"
x86_64-w64-mingw32-windres setup.rc -O coff -o setup.res
x86_64-w64-mingw32-gcc -O2 -Wall -Wno-unused-parameter -Wno-misleading-indentation -municode -mwindows -s setup.c setup.res -o "$OUT" \
  -DKIT_VERSION="${KIT_VERSION:-0.1}" -lcomctl32 -lcomdlg32 -lshell32 -lole32 -luuid -lbcrypt -static
rm -f setup.res
echo "built $OUT"
