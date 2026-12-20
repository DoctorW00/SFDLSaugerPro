#!/usr/bin/env bash
set -euo pipefail

ARCH="$(uname -m)"
WORK_ROOT="${WORK_ROOT:-$PWD/ffmpeg-build-$ARCH}"
PREFIX="${FFMPEG_INSTALL:-$PWD/ffmpeg-9.0.1-macos-$ARCH}"
NCPU="$(sysctl -n hw.ncpu)"

mkdir -p "$WORK_ROOT" "$PREFIX"
export MACOSX_DEPLOYMENT_TARGET="11.0"
export CFLAGS="-O2 -fPIC -arch $ARCH"
export CXXFLAGS="-O2 -fPIC -arch $ARCH"
export LDFLAGS="-arch $ARCH"

# 1. VVenC
if [ ! -f "$PREFIX/lib/libvvenc.a" ]; then
    git clone --depth 1 https://github.com/fraunhoferhhi/vvenc.git "$WORK_ROOT/vvenc"
    cmake -S "$WORK_ROOT/vvenc" -B "$WORK_ROOT/vvenc-b" -DBUILD_SHARED_LIBS=OFF -DVVENC_INSTALL_FULLFEATURE_APP=OFF -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_PREFIX="$PREFIX"
    cmake --build "$WORK_ROOT/vvenc-b" -j"$NCPU" && cmake --install "$WORK_ROOT/vvenc-b"
fi

# 2. SVT-AV1
if [ ! -f "$PREFIX/lib/libSvtAv1Enc.a" ]; then
    git clone --depth 1 https://github.com/AOMediaCodec/SVT-AV1.git "$WORK_ROOT/svtav1"
    cmake -S "$WORK_ROOT/svtav1" -B "$WORK_ROOT/svtav1-b" -DBUILD_SHARED_LIBS=OFF -DBUILD_APPS=OFF -DBUILD_DEC=OFF -DCMAKE_INSTALL_PREFIX="$PREFIX"
    cmake --build "$WORK_ROOT/svtav1-b" -j"$NCPU" && cmake --install "$WORK_ROOT/svtav1-b"
fi

# 3. x265
if [ ! -f "$PREFIX/lib/libx265.a" ]; then
    git clone --depth 1 https://github.com/videolan/x265.git "$WORK_ROOT/x265"
    sed -i '' -e '/cmake_policy(SET CMP0025 OLD)/d' \
              -e '/cmake_policy(SET CMP0054 OLD)/d' \
              "$WORK_ROOT/x265/source/CMakeLists.txt"
    cmake -S "$WORK_ROOT/x265/source" -B "$WORK_ROOT/x265-b" -DENABLE_SHARED=OFF -DENABLE_CLI=OFF -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_INSTALL_PREFIX="$PREFIX"
    cmake --build "$WORK_ROOT/x265-b" -j"$NCPU" && cmake --install "$WORK_ROOT/x265-b"
fi

# x265.pc file
mkdir -p "$PREFIX/lib/pkgconfig"
if [ ! -f "$PREFIX/lib/pkgconfig/x265.pc" ]; then
    printf 'prefix=%s\nlibdir=${prefix}/lib\nincludedir=${prefix}/include\n\nName: x265\nDescription: H.265/HEVC encoder\nVersion: 4.1\nLibs: -L${libdir} -lx265\nLibs.private: -lc++ -lm -ldl\nCflags: -I${includedir}\n' "$PREFIX" > "$PREFIX/lib/pkgconfig/x265.pc"
fi

# 4. x264
if [ ! -f "$PREFIX/lib/libx264.a" ]; then
    git clone --depth 1 https://code.videolan.org/videolan/x264.git "$WORK_ROOT/x264"
    mkdir -p "$WORK_ROOT/x264-b" && cd "$WORK_ROOT/x264-b"
    "$WORK_ROOT/x264/configure" --prefix="$PREFIX" --enable-static --enable-pic --disable-cli
    make -j"$NCPU" && make install
fi

# 5. FFmpeg 9.0.1
if [ ! -f "$PREFIX/lib/libavformat.a" ]; then
    curl -L "https://ffmpeg.org/releases/ffmpeg-9.0.1.tar.xz" -o "$WORK_ROOT/ffmpeg.tar.xz"
    tar -xf "$WORK_ROOT/ffmpeg.tar.xz" -C "$WORK_ROOT"
    mkdir -p "$WORK_ROOT/ffmpeg-b" && cd "$WORK_ROOT/ffmpeg-b"
    export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig"
    echo "== vvenc-Dateien im Prefix =="
    find "$PREFIX" -iname '*vvenc*' | head -n 20
    echo "== pkg-config libvvenc =="
    pkg-config --print-errors --modversion libvvenc || true

    "$WORK_ROOT/ffmpeg-9.0.1/configure" \
        --prefix="$PREFIX" --arch="$ARCH" --target-os=darwin \
        --pkg-config-flags="--static" \
        --enable-gpl --enable-version3 --enable-nonfree \
        --enable-static --disable-shared --disable-programs --disable-doc \
        --enable-videotoolbox --enable-audiotoolbox \
        --enable-libx264 --enable-libx265 --enable-libsvtav1 --enable-libvvenc \
        --extra-cflags="-I$PREFIX/include -fPIC -arch $ARCH" \
        --extra-ldflags="-L$PREFIX/lib -arch $ARCH" \
        --extra-libs="-lc++ -lm -lpthread" \
        || { tail -n 60 ffbuild/config.log; exit 1; }
    make -j"$NCPU" && make install
fi
