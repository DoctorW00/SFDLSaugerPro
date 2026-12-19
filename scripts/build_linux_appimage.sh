#!/usr/bin/env bash
set -euo pipefail

QT_ROOT="${QT_ROOT:-${QT_ROOT_DIR:-}}"
export QMAKE="${QMAKE:-$QT_ROOT/bin/qmake}"

if [ -z "$QT_ROOT" ] || [ ! -x "$QMAKE" ]; then
    echo "qmake nicht gefunden: QMAKE='$QMAKE' QT_ROOT='$QT_ROOT'" >&2
    exit 1
fi

export PATH="$QT_ROOT/bin:$PATH"
export LD_LIBRARY_PATH="$QT_ROOT/lib:${LD_LIBRARY_PATH:-}"
echo "Verwende Qt: $QT_ROOT"

ARCH="$(uname -m)"
BUILD_DIR="build-linux-$ARCH"
APPDIR="SFDLSaugerPro.AppDir"
VERSION=$(grep -oP 'project\(SFDLSaugerPro VERSION \K[0-9.]+' CMakeLists.txt || echo "1.7.0")

cmake -B "$BUILD_DIR" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
	-DFFMPEG_ROOT="$PWD/ffmpeg-9.0.1-linux-$ARCH" \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DBUILD_STATIC_APP=ON
cmake --build "$BUILD_DIR" --parallel

rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/bin" "$APPDIR/usr/share/applications" "$APPDIR/usr/share/icons/hicolor/512x512/apps"
cp "$BUILD_DIR/SFDLSaugerPro" "$APPDIR/usr/bin/"
cp icon.png "$APPDIR/usr/share/icons/hicolor/512x512/apps/SFDLSaugerPro.png"

cat > "$APPDIR/usr/share/applications/SFDLSaugerPro.desktop" <<EOF
[Desktop Entry]
Name=SFDLSaugerPro
Exec=SFDLSaugerPro
Icon=SFDLSaugerPro
Type=Application
Categories=Utility;
EOF

mkdir -p tools
LD_BIN="tools/linuxdeploy-${ARCH}.AppImage"
QT_BIN="tools/linuxdeploy-plugin-qt-${ARCH}.AppImage"
GST_BIN="tools/linuxdeploy-plugin-gstreamer"

[ -f "$LD_BIN" ] || wget -q "https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20251107-1/linuxdeploy-${ARCH}.AppImage" -O "$LD_BIN"
[ -f "$QT_BIN" ] || wget -q "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/1-alpha-20250213-1/linuxdeploy-plugin-qt-${ARCH}.AppImage" -O "$QT_BIN"
[ -f "$GST_BIN" ] || wget -q "https://raw.githubusercontent.com/linuxdeploy/linuxdeploy-plugin-gstreamer/refs/heads/master/linuxdeploy-plugin-gstreamer.sh" -O "$GST_BIN"

chmod +x "$LD_BIN" "$QT_BIN" "$GST_BIN"

export PATH="$PWD/tools:$PATH"
export EXTRA_QT_PLUGINS="multimedia"
export APPIMAGE_EXTRACT_AND_RUN=1
export OUTPUT="SFDLSaugerPro-v${VERSION}-${ARCH}.AppImage"

"$LD_BIN" --appdir "$APPDIR" --plugin qt --plugin gstreamer --output appimage

