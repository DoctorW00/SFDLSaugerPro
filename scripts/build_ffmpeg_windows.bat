@echo off
setlocal enabledelayedexpansion

:: ============================================================================
:: KONFIGURATION
:: ============================================================================
set "MSYS2_DIR=C:\msys64"
set "FFMPEG_SRC=C:\Qt\ffmpeg-9.0.1"
set "FFMPEG_INSTALL=C:\Qt\ffmpeg-9.0.1-static-msvc"
set "BUILD_DIR=C:\Qt\ffmpeg-9.0.1-build"

set "MSYS_SRC=/c/Qt/ffmpeg-9.0.1"
set "MSYS_INSTALL=/c/Qt/ffmpeg-9.0.1-static-msvc"
set "MSYS_BUILD=/c/Qt/ffmpeg-9.0.1-build"

set "VVENC_REPO_URL=https://github.com/fraunhoferhhi/vvenc.git"
set "SVTAV1_URL=https://github.com/AOMediaCodec/SVT-AV1.git"
set "X265_URL=https://github.com/videolan/x265.git"
set "X264_URL=https://code.videolan.org/videolan/x264.git"
set "FFMPEG_9_0_1_TAR_XZ_URL=https://ffmpeg.org/releases/ffmpeg-9.0.1.tar.xz"

if "%VSCMD_VER%"=="" (
    echo [FEHLER] Bitte starte dieses Skript im x64 Native Tools Command Prompt for VS!
    pause
    exit /b 1
)

if not exist "%FFMPEG_INSTALL%" mkdir "%FFMPEG_INSTALL%"
set MSYS2_PATH_TYPE=inherit

"%MSYS2_DIR%\usr\bin\bash.exe" -lc "pacman -S --needed --noconfirm mingw-w64-x86_64-nasm mingw-w64-x86_64-pkg-config mingw-w64-x86_64-ffnvcodec-headers make diffutils perl gawk sed grep"
if errorlevel 1 (
    echo [FEHLER] pacman konnte die MSYS2-Pakete nicht installieren
    exit /b 1
)

:: ============================================================================
:: 0a: VVenC (H.266) nativ mit MSVC -MT
:: ============================================================================
if not exist "%FFMPEG_INSTALL%\lib\vvenc.lib" (
    echo === Baue VVenC [H.266] ===
    if not exist "C:\Qt\vvenc" (
        git clone --depth 1 "%VVENC_REPO_URL%" C:\Qt\vvenc
        if errorlevel 1 exit /b 1
    )
    cmake -S C:\Qt\vvenc -B C:\Qt\vvenc-build -DBUILD_SHARED_LIBS=OFF -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded -DVVENC_INSTALL_FULLFEATURE_APP=OFF -DCMAKE_INSTALL_PREFIX="%FFMPEG_INSTALL%"
    if errorlevel 1 exit /b 1
    cmake --build C:\Qt\vvenc-build --config Release --parallel
    if errorlevel 1 exit /b 1
    cmake --install C:\Qt\vvenc-build --config Release
    if errorlevel 1 exit /b 1
)

:: ============================================================================
:: 0b: SVT-AV1 (AV1) nativ mit MSVC -MT
:: ============================================================================
if not exist "%FFMPEG_INSTALL%\lib\SvtAv1Enc.lib" (
    echo === Baue SVT-AV1 [AV1] ===
    if not exist "C:\Qt\SVT-AV1" git clone --depth 1 "%SVTAV1_URL%" C:\Qt\SVT-AV1
    cmake -S C:\Qt\SVT-AV1 -B C:\Qt\svtav1-build -DBUILD_SHARED_LIBS=OFF -DBUILD_APPS=OFF -DBUILD_DEC=OFF -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded -DCMAKE_INSTALL_PREFIX="%FFMPEG_INSTALL%"
    if errorlevel 1 exit /b 1
    cmake --build C:\Qt\svtav1-build --config Release --parallel
    if errorlevel 1 exit /b 1
    cmake --install C:\Qt\svtav1-build --config Release
    if errorlevel 1 exit /b 1
)

:: ============================================================================
:: 0c: x265 (HEVC) nativ mit MSVC -MT (inkl. CMake 4.x & NASM 3.x Fix)
:: ============================================================================
if not exist "%FFMPEG_INSTALL%\lib\x265-static.lib" (
    echo === Baue x265 [HEVC] ===
    if exist "C:\Qt\x265-build" rmdir /s /q "C:\Qt\x265-build"
    if not exist "C:\Qt\x265\source\CMakeLists.txt" (
        if exist "C:\Qt\x265" rmdir /s /q "C:\Qt\x265"
        git clone "%X265_URL%" C:\Qt\x265
    )
    powershell -Command "(Get-Content 'C:\Qt\x265\source\CMakeLists.txt') -replace 'cmake_policy\(SET CMP0025 OLD\)', '' -replace 'cmake_policy\(SET CMP0054 OLD\)', '' | Set-Content 'C:\Qt\x265\source\CMakeLists.txt'"
    cmake -S C:\Qt\x265\source -B C:\Qt\x265-build -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DENABLE_SHARED=OFF -DENABLE_CLI=OFF -DSTATIC_LINK_CRT=ON -DHIGH_BIT_DEPTH=OFF -DENABLE_ASSEMBLY=OFF -DCMAKE_INSTALL_PREFIX="%FFMPEG_INSTALL%"
    if errorlevel 1 exit /b 1
    cmake --build C:\Qt\x265-build --config Release --parallel
    if errorlevel 1 exit /b 1
    cmake --install C:\Qt\x265-build --config Release
    if errorlevel 1 exit /b 1
)

if exist "%FFMPEG_INSTALL%\lib\x265-static.lib" (
    copy /y "%FFMPEG_INSTALL%\lib\x265-static.lib" "%FFMPEG_INSTALL%\lib\x265.lib"
)

:: ============================================================================
:: 0d: x264 (AVC) nativ mit MSVC -MT
:: ============================================================================
if not exist "%FFMPEG_INSTALL%\lib\libx264.lib" (
    echo === Baue x264 [AVC] ===
    if not exist "C:\Qt\x264" git clone --depth 1 "%X264_URL%" C:\Qt\x264
    "%MSYS2_DIR%\usr\bin\bash.exe" -lc "mkdir -p /c/Qt/x264-build && cd /c/Qt/x264-build && CC=cl /c/Qt/x264/configure --prefix='%MSYS_INSTALL%' --enable-static --disable-cli --extra-cflags='-MT' && make -j%NUMBER_OF_PROCESSORS% && make install"
    if errorlevel 1 exit /b 1
)

if not exist "%FFMPEG_SRC%\configure" (
    echo === Lade FFmpeg 9.0.1 Quellen ===
    curl -L -o "C:\Qt\ffmpeg-9.0.1.tar.xz" "%FFMPEG_9_0_1_TAR_XZ_URL%"
    tar -xf "C:\Qt\ffmpeg-9.0.1.tar.xz" -C "C:\Qt"
    del "C:\Qt\ffmpeg-9.0.1.tar.xz"
)

:: ============================================================================
:: SCHRITT 1: FFmpeg 9.0.1 GPL + alle 4 Codecs statisch bauen
:: ============================================================================
if exist "%BUILD_DIR%" rmdir /s /q "%BUILD_DIR%"
mkdir "%BUILD_DIR%"

echo === Baue FFmpeg 9.0.1 GPL statisch ===
"%MSYS2_DIR%\usr\bin\bash.exe" -lc "export PKG_CONFIG_PATH='%MSYS_INSTALL%/lib/pkgconfig:/mingw64/lib/pkgconfig' && export PKG_CONFIG='/mingw64/bin/pkg-config --static' && export PATH=\"$(cygpath -p \"$PATH\"):$PATH\" && cd '%MSYS_BUILD%' && '%MSYS_SRC%/configure' --prefix='%MSYS_INSTALL%' --toolchain=msvc --arch=x86_64 --target-os=win64 --enable-gpl --enable-version3 --enable-nonfree --enable-static --disable-shared --disable-programs --disable-doc --disable-debug --enable-libx264 --enable-libx265 --enable-libsvtav1 --enable-libvvenc --enable-nvenc --extra-cflags='-MT -I%MSYS_INSTALL%/include -I/mingw64/include' && make -j%NUMBER_OF_PROCESSORS% && make install"

if %ERRORLEVEL% neq 0 (
    echo [FEHLER] FFmpeg Build fehlgeschlagen! Logs: %BUILD_DIR%\ffbuild\config.log
    pause
    exit /b %ERRORLEVEL%
)

:: ============================================================================
:: SCHRITT 2: lib*.a Dateien in *.lib umbenennen (fuer Qt CMake)
:: ============================================================================
cd /d "%FFMPEG_INSTALL%\lib"
for %%f in (lib*.a) do (
    set "name=%%~nf"
    if not exist "!name:~3!.lib" ren "%%f" "!name:~3!.lib"
)

powershell -Command "Get-ChildItem '%FFMPEG_INSTALL%\lib\pkgconfig\*.pc' | ForEach-Object { (Get-Content $_.FullName) -replace '-libpath:', '-L' | Set-Content $_.FullName }"

echo === FERTIG! ===
if "%CI%"=="" pause
