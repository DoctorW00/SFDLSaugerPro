@echo off
setlocal enabledelayedexpansion

if "%QT_ROOT%"=="" set "QT_ROOT=C:\Qt\qt6-6.12.0-static-ffmpeg"
if "%FFMPEG_ROOT%"=="" set "FFMPEG_ROOT=C:\Qt\ffmpeg-9.0.1-static-msvc"
if "%BUILD_DIR%"=="" set "BUILD_DIR=build-win"
if "%BUILD_STATIC_APP%"=="" set "BUILD_STATIC_APP=ON"

if "%VSCMD_VER%"=="" (
    echo [FEHLER] Bitte im x64 Native Tools Command Prompt for VS ausfuehren!
    exit /b 1
)

if not exist "%FFMPEG_ROOT%\lib\avformat.lib" (
    echo [INFO] FFmpeg nicht unter %FFMPEG_ROOT% gefunden. Starte FFmpeg-Build...
    if exist "%~dp0build_ffmpeg_windows.bat" (
        call "%~dp0build_ffmpeg_windows.bat"
        if errorlevel 1 exit /b 1
    ) else (
        echo [FEHLER] build_ffmpeg_windows.bat fehlt und FFMPEG_ROOT existiert nicht!
        exit /b 1
    )
)

if exist "%FFMPEG_ROOT%\lib\libSvtAv1Enc.lib" (
    if not exist "%FFMPEG_ROOT%\lib\SvtAv1Enc.lib" copy /y "%FFMPEG_ROOT%\lib\libSvtAv1Enc.lib" "%FFMPEG_ROOT%\lib\SvtAv1Enc.lib"
)

cmake -B "%BUILD_DIR%" -G Ninja ^
    -DCMAKE_BUILD_TYPE=Release ^
    -DCMAKE_PREFIX_PATH="%QT_ROOT%" ^
    -DFFMPEG_ROOT="%FFMPEG_ROOT%" ^
    -DBUILD_STATIC_APP=%BUILD_STATIC_APP%

if errorlevel 1 exit /b 1

cmake --build "%BUILD_DIR%" --config Release --parallel
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo === Build erfolgreich: %BUILD_DIR%\SFDLSaugerPro.exe ===
endlocal
