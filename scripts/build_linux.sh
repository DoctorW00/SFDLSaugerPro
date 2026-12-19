#!/usr/bin/env bash
set -euo pipefail

BUILD_DIR="${BUILD_DIR:-build-linux}"
INSTALL_DIR="${INSTALL_DIR:-AppDir}"
BUILD_STATIC_UNRAR="${BUILD_STATIC_UNRAR:-ON}"
CREATE_APPIMAGE="${CREATE_APPIMAGE:-ON}"
ARCH="$(uname -m)"

if command -v apt-get >/dev/null 2>&1; then
    sudo apt-get update
    sudo apt-get install -y \
        build-essential cmake ninja-build pkg-config wget file \
        qt6-base-dev qt6-base-private-dev qt6-multimedia-dev \
        qt6-5compat-dev qt6-tools-dev qt6-tools-dev-tools qt6-l10n-tools \
        libavformat-dev libavcodec-dev libavdevice-dev \
        libavfilter-dev libswscale-dev libswresample-dev libavutil-dev
elif command -v dnf >/dev/null 2>&1; then
    sudo dnf install -y \
        gcc-c++ cmake ninja-build pkgconf-pkg-config wget file \
        qt6-qtbase-devel qt6-qtmultimedia-devel qt6-qt5compat-devel qt6-qttools-devel \
        ffmpeg-free-devel
fi

CMAKE_ARGS=(
    -B "$BUILD_DIR"
    -G Ninja
    -DCMAKE_BUILD_TYPE=Release
    -DCMAKE_INSTALL_PREFIX=/usr
    -DBUILD_STATIC_APP="$BUILD_STATIC_UNRAR"
)

[ -n "${QT_ROOT:-}" ] && CMAKE_ARGS+=(-DCMAKE_PREFIX_PATH="$QT_ROOT")
[ -n "${FFMPEG_ROOT:-}" ] && CMAKE_ARGS+=(-DFFMPEG_ROOT="$FFMPEG_ROOT")

cmake "${CMAKE_ARGS[@]}"
cmake --build "$BUILD_DIR" --parallel

rm -rf "$INSTALL_DIR"
DESTDIR="$(pwd)/$INSTALL_DIR" cmake --install "$BUILD_DIR"

if [ "$CREATE_APPIMAGE" = "ON" ]; then
    mkdir -p "$INSTALL_DIR/usr/share/applications"
    mkdir -p "$INSTALL_DIR/usr/share/icons/hicolor/256x256/apps"

    cat > "$INSTALL_DIR/usr/share/applications/sfdlsaugerpro.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=SFDLSauger Pro
Exec=SFDLSaugerPro
Icon=sfdlsaugerpro
Categories=Network;FileTransfer;
EOF

    if [ -f "icons/appicon.png" ]; then
        cp "icons/appicon.png" "$INSTALL_DIR/usr/share/icons/hicolor/256x256/apps/sfdlsaugerpro.png"
    else
        printf '\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR\x00\x00\x00\x01\x00\x00\x00\x01\x08\x06\x00\x00\x00\x1f\x15\xc4\x89\x00\x00\x00\nIDATx\x9cc\x00\x01\x00\x00\x05\x00\x01\r\n-\xb4\x00\x00\x00\x00IEND\xaeB`\x82' > "$INSTALL_DIR/usr/share/icons/hicolor/256x256/apps/sfdlsaugerpro.png"
    fi

    mkdir -p build-tools
    LINUXDEPLOY="build-tools/linuxdeploy-${ARCH}.AppImage"
    QT_PLUGIN="build-tools/linuxdeploy-plugin-qt-${ARCH}.AppImage"

    [ ! -f "$LINUXDEPLOY" ] && wget -q "https://github.com{ARCH}.AppImage" -O "$LINUXDEPLOY" && chmod +x "$LINUXDEPLOY"
    [ ! -f "$QT_PLUGIN" ] && wget -q "https://github.com{ARCH}.AppImage" -O "$QT_PLUGIN" && chmod +x "$QT_PLUGIN"

    export QMAKE="$(command -v qmake6 || find /usr -name qmake6 2>/dev/null | head -n 1)"
    export APPIMAGE_EXTRACT_AND_RUN=1
    export OUTPUT="SFDLSaugerPro-${ARCH}.AppImage"

    "$LINUXDEPLOY" --appdir "$INSTALL_DIR" --plugin qt --output appimage
fi
