#!/usr/bin/env bash
set -euo pipefail

ARCH="arm64"
BUILD_DIR="build-macos-arm64"
QT_PREFIX="$(brew --prefix qt)"
FFMPEG_ROOT="${FFMPEG_ROOT:-$PWD/ffmpeg-9.0.1-macos-arm64}"
VERSION=$(grep -oE 'project\(SFDLSaugerPro VERSION [0-9.]+' CMakeLists.txt | awk '{print $3}')
VERSION="${VERSION:-1.7.0}"

cmake -B "$BUILD_DIR" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$QT_PREFIX" \
    -DFFMPEG_ROOT="$FFMPEG_ROOT" \
    -DBUILD_STATIC_APP=ON \
    -DCMAKE_OSX_ARCHITECTURES="arm64" \
    -DCMAKE_OSX_DEPLOYMENT_TARGET="11.0"

cmake --build "$BUILD_DIR" --parallel

APP="$BUILD_DIR/SFDLSaugerPro.app"
mkdir -p "$APP/Contents/Resources"
[ -f "icon.icns" ] && cp "icon.icns" "$APP/Contents/Resources/icon.icns"

# 1. Qt6 Frameworks & Plugins buendeln
"$QT_PREFIX/bin/macdeployqt" "$APP" -always-overwrite

# 2. Iterative Suche nach verbleibenden Homebrew-Abhaengigkeiten (@rpath / /opt/homebrew)
FRAMEWORKS_DIR="$APP/Contents/Frameworks"
mkdir -p "$FRAMEWORKS_DIR"

for pass in 1 2 3 4; do
    CHANGED=0
    while IFS= read -r -d '' bin; do
        while IFS= read -r dep; do
            case "$dep" in
                /opt/homebrew/*|@rpath/*)
                    libname="$(basename "$dep")"
                    src_lib="/opt/homebrew/lib/$libname"
                    [ -f "$dep" ] && src_lib="$dep"
                    if [ -f "$src_lib" ] && [ ! -f "$FRAMEWORKS_DIR/$libname" ]; then
                        cp -L "$src_lib" "$FRAMEWORKS_DIR/$libname"
                        chmod 755 "$FRAMEWORKS_DIR/$libname"
                        install_name_tool -id "@executable_path/../Frameworks/$libname" "$FRAMEWORKS_DIR/$libname"
                        CHANGED=1
                    fi
                    if [ -f "$FRAMEWORKS_DIR/$libname" ]; then
                        install_name_tool -change "$dep" "@executable_path/../Frameworks/$libname" "$bin" 2>/dev/null || true
                    fi
                    ;;
            esac
        done < <(otool -L "$bin" | awk 'NR>1 {print $1}')
    done < <(find "$APP/Contents" -type f \( -perm +111 -o -name "*.dylib" \) -print0)
    [ "$CHANGED" -eq 0 ] && break
done

# 3. Ad-hoc Signierung (zwingend fuer Apple Silicon arm64)
find "$FRAMEWORKS_DIR" -type f \( -name "*.dylib" -o -perm +111 \) -exec codesign --force --sign - {} \;
codesign --force --deep --entitlements entitlements.plist --sign - "$APP"

# 4. DMG bauen
DMG_NAME="SFDLSaugerPro-v${VERSION}-macOS-arm64.dmg"
rm -f "$DMG_NAME"
hdiutil create -volname "SFDLSauger Pro" -srcfolder "$APP" -ov -format UDZO "$DMG_NAME"
