@echo off
setlocal

:: ==========================================
:: KONFIGURATION
:: ==========================================
set "QT_VERSION=6.12.0"
set "SRC_DIR=C:\Qt\qt-everywhere-src-%QT_VERSION%"
set "BUILD_DIR=C:\Qt\qt6-build-%QT_VERSION%-static-ffmpeg"
set "PREFIX=C:\Qt\qt6-%QT_VERSION%-static-ffmpeg"
set "QT6_EVERYWHERE_TAR_XZ_URL=https://download.qt.io/archive/qt/6.12/6.12.0/single/qt-everywhere-src-6.12.0.tar.xz"

:: Installationsordner des selbst gebauten statischen FFmpeg
:: Muss include\ und lib\ enthalten
set "FFMPEG_RAW_DIR=C:\Qt\ffmpeg-9.0.1-static-msvc"

:: CMake erwartet Schrägstriche
set "FFMPEG_DIR=%FFMPEG_RAW_DIR:\=/%"

set "CORES=%NUMBER_OF_PROCESSORS%"
set "PATH=C:\ninja;%PATH%"

echo Source:  %SRC_DIR%
echo Build:   %BUILD_DIR%
echo Install: %PREFIX%
echo FFmpeg:  %FFMPEG_RAW_DIR%
echo QT6_EVERYWHERE_TAR_XZ_URL: %QT6_EVERYWHERE_TAR_XZ_URL%

if not exist "%SRC_DIR%\configure.bat" (
    echo === Lade Qt %QT_VERSION% Quellen ===
    curl -fL -o "C:\Qt\qt-everywhere-src-%QT_VERSION%.tar.xz" "%QT6_EVERYWHERE_TAR_XZ_URL%"
    tar -xf "C:\Qt\qt-everywhere-src-%QT_VERSION%.tar.xz" -C "C:\Qt"
    del "C:\Qt\qt-everywhere-src-%QT_VERSION%.tar.xz"
)

:: ==========================================
:: VORAUSSETZUNGEN PRUEFEN
:: ==========================================
if not exist "%SRC_DIR%\configure.bat" (
    echo [FEHLER] Qt-Quellcode nicht gefunden: %SRC_DIR%
    exit /b 1
)

if not exist "%FFMPEG_RAW_DIR%\include" (
    echo [FEHLER] FFmpeg include-Verzeichnis nicht gefunden:
    echo          %FFMPEG_RAW_DIR%\include
    exit /b 1
)

if not exist "%FFMPEG_RAW_DIR%\lib" (
    echo [FEHLER] FFmpeg lib-Verzeichnis nicht gefunden:
    echo          %FFMPEG_RAW_DIR%\lib
    exit /b 1
)

where ninja >nul 2>&1
if errorlevel 1 (
    echo [FEHLER] Ninja nicht gefunden. Passe den PATH-Eintrag im Skript an.
    exit /b 1
)

:: ==========================================
:: FRISCHES BUILD-VERZEICHNIS
:: ==========================================
if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"
cd /d "%BUILD_DIR%"
if errorlevel 1 (
    echo [FEHLER] Konnte Build-Verzeichnis nicht betreten.
    exit /b 1
)

:: ==========================================
:: QT KONFIGURIEREN
:: ==========================================
call "%SRC_DIR%\configure.bat" ^
  -cmake-generator Ninja ^
  -static ^
  -static-runtime ^
  -release ^
  -optimize-size ^
  -no-pch ^
  -prefix "%PREFIX%" ^
  -opensource -confirm-license ^
  -nomake examples -nomake tests ^
  -submodules qtbase,qtmultimedia,qt5compat,qtshadertools,qttools ^
  -schannel ^
  -qt-zlib -qt-libpng -qt-libjpeg -qt-freetype -qt-harfbuzz -qt-pcre ^
  -qt-sqlite ^
  -opengl desktop ^
  -c++std c++20 ^
  -- ^
  -DFFMPEG_DIR="%FFMPEG_DIR%" ^
  -DQT_FEATURE_ffmpeg_deploy=OFF ^
  -DQT_FEATURE_assistant=OFF ^
  -DQT_FEATURE_designer=OFF ^
  -DQT_FEATURE_pixeltool=OFF ^
  -DCMAKE_OBJECT_PATH_MAX=1000 ^
  -DCMAKE_CXX_USE_RESPONSE_FILE_FOR_OBJECTS=1 ^
  -DCMAKE_CXX_USE_RESPONSE_FILE_FOR_LIBRARIES=1 ^
  -DCMAKE_NINJA_FORCE_RESPONSE_FILE=1

if errorlevel 1 (
    echo.
    echo [FEHLER] Configure fehlgeschlagen. Pruefe config.log und die Configure-Ausgabe.
    exit /b 1
)

:: ==========================================
:: BUILD UND INSTALLATION
:: ==========================================
cmake --build . --parallel %CORES%
if errorlevel 1 (
    echo [FEHLER] Build fehlgeschlagen!
    exit /b 1
)

cmake --install .
if errorlevel 1 (
    echo [FEHLER] Installation fehlgeschlagen!
    exit /b 1
)

cd /d C:\
rmdir /s /q "%BUILD_DIR%"

echo.
echo Fertig! Qt %QT_VERSION% wurde installiert in:
echo %PREFIX%
echo.
echo Pruefe in der Configure-Ausgabe, ob Qt Multimedia das FFmpeg-Backend
echo erkannt und aktiviert hat.
if "%CI%"=="" pause
