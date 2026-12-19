#!/usr/bin/env bash
set -euo pipefail

ARCH="$(uname -m)"
WORK_ROOT="${WORK_ROOT:-$PWD/ffmpeg-build-$ARCH}"
PREFIX="${FFMPEG_INSTALL:-$PWD/ffmpeg-9.0.1-linux-$ARCH}"
NCPU="$(nproc)"

mkdir -p "$WORK_ROOT" "$PREFIX"
export CFLAGS="-O2 -fPIC"
export CXXFLAGS="-O2 -fPIC"

# 1. VVenC (H.266)
if [ ! -f "$PREFIX/lib/libvvenc.a" ]; then
    git clone --depth 1 https://github.com/fraunhoferhhi/vvenc.git "$WORK_ROOT/vvenc"
    cmake -S "$WORK_ROOT/vvenc" -B "$WORK_ROOT/vvenc-b" -DBUILD_SHARED_LIBS=OFF -DVVENC_INSTALL_FULLFEATURE_APP=OFF -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_PREFIX="$PREFIX"
    cmake --build "$WORK_ROOT/vvenc-b" -j"$NCPU" && cmake --install "$WORK_ROOT/vvenc-b"
fi

# 2. SVT-AV1 (AV1)
if [ ! -f "$PREFIX/lib/libSvtAv1Enc.a" ]; then
    git clone --depth 1 https://github.com/AOMediaCodec/SVT-AV1.git "$WORK_ROOT/svtav1"
    cmake -S "$WORK_ROOT/svtav1" -B "$WORK_ROOT/svtav1-b" -DBUILD_SHARED_LIBS=OFF -DBUILD_APPS=OFF -DBUILD_DEC=OFF -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_PREFIX="$PREFIX"
    cmake --build "$WORK_ROOT/svtav1-b" -j"$NCPU" && cmake --install "$WORK_ROOT/svtav1-b"
fi

# 3. x265 (HEVC)
if [ ! -f "$PREFIX/lib/libx265.a" ]; then
    git clone --depth 1 https://github.com/videolan/x265.git "$WORK_ROOT/x265"
    cmake -S "$WORK_ROOT/x265/source" -B "$WORK_ROOT/x265-b" \
        -DENABLE_SHARED=OFF -DENABLE_CLI=OFF -DENABLE_ASSEMBLY=OFF -DENABLE_LIBNUMA=OFF \
        -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
        -DLIB_INSTALL_DIR=lib -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_PREFIX="$PREFIX"
    cmake --build "$WORK_ROOT/x265-b" -j"$NCPU" && cmake --install "$WORK_ROOT/x265-b"
    mkdir -p "$PREFIX/lib/pkgconfig"
    if [ ! -f "$PREFIX/lib/pkgconfig/x265.pc" ]; then
        printf "prefix=%s\nlibdir=\${prefix}/lib\nincludedir=\${prefix}/include\nName: x265\nDescription: HEVC\nVersion: 4.1\nLibs: -L\${libdir} -lx265\nLibs.private: -lstdc++ -lm -lpthread -ldl\nCflags: -I\${includedir}\n" "$PREFIX" > "$PREFIX/lib/pkgconfig/x265.pc"
    fi

fi

# 4. x264 (AVC)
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
    export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig:$PREFIX/lib64/pkgconfig:$PREFIX/lib/aarch64-linux-gnu/pkgconfig"
    "$WORK_ROOT/ffmpeg-9.0.1/configure" \
        --prefix="$PREFIX" --arch="$ARCH" --target-os=linux \
        --pkg-config-flags="--static" \
        --enable-gpl --enable-version3 --enable-nonfree \
        --enable-static --disable-shared --disable-programs --disable-doc \
        --enable-libx264 --enable-libx265 --enable-libsvtav1 --enable-libvvenc \
        --extra-cflags="-I$PREFIX/include -fPIC" \
        --extra-ldflags="-L$PREFIX/lib -L$PREFIX/lib64 -L$PREFIX/lib/aarch64-linux-gnu" \
        --extra-libs="-lpthread -lm -ldl -lstdc++" || { tail -n 50 ffbuild/config.log; exit 1; }
    make -j"$NCPU" && make install
fi

