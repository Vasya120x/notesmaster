#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$(readlink -f "$0")")"

cmake -S . -B build_linux -DCMAKE_BUILD_TYPE=Release
cmake --build build_linux

APPDIR="AppDir"
rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/bin" "$APPDIR/usr/share/icons/hicolor/256x256/apps" "$APPDIR/usr/share/applications"

cp build_linux/NotesMaster "$APPDIR/usr/bin/NotesMaster"

ICON_PNG="$APPDIR/usr/share/icons/hicolor/256x256/apps/NotesMaster.png"
if command -v convert >/dev/null 2>&1; then
    convert -size 256x256 xc:'#2d7dd2' -fill white -gravity center -pointsize 120 -annotate 0 'N' "$ICON_PNG"
elif command -v python3 >/dev/null 2>&1; then
    python3 - "$ICON_PNG" <<'PYEOF'
import struct, zlib, sys
path = sys.argv[1]
w = h = 256
raw = b''
for y in range(h):
    raw += b'\x00' + bytes((45, 125, 210)) * w
def chunk(tag, data):
    c = struct.pack('>I', len(data)) + tag + data
    return c + struct.pack('>I', zlib.crc32(tag + data) & 0xffffffff)
png = b'\x89PNG\r\n\x1a\n'
png += chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
png += chunk(b'IDAT', zlib.compress(raw))
png += chunk(b'IEND', b'')
open(path, 'wb').write(png)
PYEOF
else
    echo "Neither ImageMagick nor python3 available for icon generation" >&2
    exit 1
fi

cat > "$APPDIR/usr/share/applications/NotesMaster.desktop" <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=NotesMaster
Comment=Notes manager
Exec=NotesMaster %U
Icon=NotesMaster
Terminal=false
Categories=Utility;TextEditor;
DESKTOP

mkdir -p tools
if [ ! -f tools/linuxdeploy-x86_64.AppImage ]; then
    wget -O tools/linuxdeploy-x86_64.AppImage https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage
fi
if [ ! -f tools/linuxdeploy-plugin-qt-x86_64.AppImage ]; then
    wget -O tools/linuxdeploy-plugin-qt-x86_64.AppImage https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage
fi
chmod +x tools/linuxdeploy-x86_64.AppImage tools/linuxdeploy-plugin-qt-x86_64.AppImage

export QUAKE=no
export QML_SOURCES_PATHS="$PWD/src"
export LD_LIBRARY_PATH="$PWD/build_linux:${LD_LIBRARY_PATH:-}"

./tools/linuxdeploy-x86_64.AppImage \
    --appdir "$APPDIR" \
    --executable "$APPDIR/usr/bin/NotesMaster" \
    --desktop-file "$APPDIR/usr/share/applications/NotesMaster.desktop" \
    --icon-file "$ICON_PNG" \
    --plugin qt \
    --output appimage

echo "Done: NotesMaster-x86_64.AppImage"