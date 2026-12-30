#!/bin/sh
# Packs the Linux program two ways, an AppImage and a tarball with the same folder.
#   package.sh <radiata-stories program> <folder with kit/> <version> <output dir>
set -eu
EXE=RadiataStories
NAME="Radiata Stories Recomp"
SLUG=radiata-stories-recomp
program=$1
built=$(cd "$2" && pwd)
version=$3
mkdir -p "$4"
outdir=$(cd "$4" && pwd)
repo=$(cd "$(dirname "$0")/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

tool_url=https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage
tool_sha256=ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
runtime_url=https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
runtime_sha256=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d

app="$work/$EXE-$version-linux-x64"
mkdir -p "$app/usr/bin"
cp "$program" "$app/usr/bin/$EXE"
chmod +x "$app/usr/bin/$EXE"
cp -r "$built/kit" "$app/usr/bin/kit"
cp "$repo/kit/linux/icon.png" "$app/$SLUG.png"
cp "$repo/recomplauncher.json" "$repo/README.md" "$repo/LICENSE" "$app/"
cat > "$app/AppRun" <<'END'
#!/bin/sh
here=$(dirname "$(readlink -f "$0")")
exec "$here/usr/bin/RadiataStories" "$@"
END
chmod +x "$app/AppRun"
cat > "$app/$SLUG.desktop" <<END
[Desktop Entry]
Type=Application
Name=$NAME
Exec=AppRun
Icon=$SLUG
Terminal=true
Categories=Game;
END

tar -C "$work" -czf "$outdir/$EXE-$version-linux-x64.tar.gz" "$(basename "$app")"
curl -fsSL --retry 3 -o "$work/appimagetool" "$tool_url"
echo "$tool_sha256  $work/appimagetool" | sha256sum -c -
chmod +x "$work/appimagetool"
curl -fsSL --retry 3 -o "$work/runtime" "$runtime_url"
echo "$runtime_sha256  $work/runtime" | sha256sum -c -
APPIMAGE_EXTRACT_AND_RUN=1 ARCH=x86_64 "$work/appimagetool" --runtime-file "$work/runtime" "$app" "$outdir/$EXE-$version-linux-x64.AppImage"
