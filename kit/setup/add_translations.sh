#!/bin/sh
# Makes the copy of ps2recomp-plus that the kit's runtime is built from: the fork plus Radiata's menu texts
# (radiata_i18n.inc). The fork itself is not changed. Build the copy and give it to make_kit.sh as SRC.
# Use: sh add_translations.sh <ps2recomp-plus> <new folder>
set -e
[ $# -eq 2 ] || { echo "use: sh add_translations.sh <ps2recomp-plus> <new folder>" >&2; exit 1; }
[ ! -e "$2" ] || { echo "$2 already exists" >&2; exit 1; }
HERE=$(cd "$(dirname "$0")" && pwd)
cp -r "$1" "$2"
inc="$2/ps2xRuntime/src/lib/host/menu_i18n.inc"
printf '\n' >> "$inc"
cat "$HERE/radiata_i18n.inc" >> "$inc"
echo "ready: $2"
