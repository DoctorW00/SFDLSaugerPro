#!/usr/bin/env bash
set -euo pipefail

BUILD_DIR="${BUILD_DIR:-build-linux}"
INSTALL_DIR="${INSTALL_DIR:-AppDir}"
BUILD_STATIC_UNRAR="${BUILD_STATIC_UNRAR:-ON}"
CREATE_APPIMAGE="${CREATE_APPIMAGE:-ON}"
INSTALL_DEPS="${INSTALL_DEPS:-ON}"
ARCH="$(uname -m)"

# ---------------------------------------------------------------------------
# Abhaengigkeiten (optional)
# ---------------------------------------------------------------------------
if [ "$INSTALL_DEPS" = "ON" ]; then
    if command -v apt-get >/dev/null 2>&1; then
        PKGS=(
            build-essential cmake ninja-build pkg-config wget file
            qt6-base-dev qt6-base-private-dev qt6-multimedia-dev
            qt6-5compat-dev qt6-tools-dev qt6-tools-dev-tools qt6-l10n-tools
        )
        # System-FFmpeg nur, wenn kein eigenes (statisches) FFmpeg angegeben ist
        if [ -z "${FFMPEG_ROOT:-}" ]; then
            PKGS+=(
                libavformat-dev libavcodec-dev libavdevice-dev
                libavfilter-dev libswscale-dev libswresample-dev libavutil-dev
            )
        fi
        sudo apt-get update
        sudo apt-get install -y "${PKGS[@]}"
    elif command -v dnf >/dev/null 2>&1; then
        PKGS=(
            gcc-c++ cmake ninja-build pkgconf-pkg-config wget file
            qt6-qtbase-devel qt6-qtmultimedia-devel qt6-qt5compat-devel qt6-qttools-devel
        )
        if [ -z "${FFMPEG_ROOT:-}" ]; then
            PKGS+=(ffmpeg-free-devel)
        fi
        sudo dnf install -y "${PKGS[@]}"
    fi
fi

# ---------------------------------------------------------------------------
# Konfigurieren und bauen
# ---------------------------------------------------------------------------
CMAKE_ARGS=(
    -B "$BUILD_DIR"
    -G Ninja
    -DCMAKE_BUILD_TYPE=Release
    -DCMAKE_INSTALL_PREFIX=/usr
    -DBUILD_STATIC_APP="$BUILD_STATIC_UNRAR"
)

if [ -n "${QT_ROOT:-}" ]; then
    CMAKE_ARGS+=(-DCMAKE_PREFIX_PATH="$QT_ROOT")
fi
if [ -n "${FFMPEG_ROOT:-}" ]; then
    CMAKE_ARGS+=(-DFFMPEG_ROOT="$FFMPEG_ROOT")
fi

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
    elif [ -f "icon.png" ]; then
        cp "icon.png" "$INSTALL_DIR/usr/share/icons/hicolor/256x256/apps/sfdlsaugerpro.png"
    else
        echo "[FEHLER] Kein Icon gefunden (icons/appicon.png oder icon.png)" >&2
        exit 1
    fi

    mkdir -p build-tools
    LINUXDEPLOY="build-tools/linuxdeploy-${ARCH}.AppImage"
    QT_PLUGIN="build-tools/linuxdeploy-plugin-qt-${ARCH}.AppImage"

    if [ ! -f "$LINUXDEPLOY" ]; then
        wget -q "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-${ARCH}.AppImage" -O "$LINUXDEPLOY"
        chmod +x "$LINUXDEPLOY"
    fi
    if [ ! -f "$QT_PLUGIN" ]; then
        wget -q "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-${ARCH}.AppImage" -O "$QT_PLUGIN"
        chmod +x "$QT_PLUGIN"
    fi

    QMAKE="$(command -v qmake6 || find /usr -name qmake6 2>/dev/null | head -n 1)"
    export QMAKE
    export APPIMAGE_EXTRACT_AND_RUN=1
    export OUTPUT="SFDLSaugerPro-${ARCH}.AppImage"

    "$LINUXDEPLOY" --appdir "$INSTALL_DIR" --plugin qt --output appimage
fi
