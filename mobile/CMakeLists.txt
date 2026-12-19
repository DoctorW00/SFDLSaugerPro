cmake_minimum_required(VERSION 3.21)
project(SFDLSaugerProMobile VERSION 1.7.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Xml Concurrent Quick QuickControls2 QuickDialogs2 Qml)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

set(UNRAR_SOURCES
    ${ROOT}/unrar/rar.cpp ${ROOT}/unrar/strlist.cpp ${ROOT}/unrar/strfn.cpp
    ${ROOT}/unrar/pathfn.cpp ${ROOT}/unrar/smallfn.cpp ${ROOT}/unrar/global.cpp
    ${ROOT}/unrar/file.cpp ${ROOT}/unrar/filefn.cpp ${ROOT}/unrar/filcreat.cpp
    ${ROOT}/unrar/archive.cpp ${ROOT}/unrar/arcread.cpp ${ROOT}/unrar/unicode.cpp
    ${ROOT}/unrar/system.cpp ${ROOT}/unrar/crypt.cpp ${ROOT}/unrar/crc.cpp
    ${ROOT}/unrar/rawread.cpp ${ROOT}/unrar/encname.cpp ${ROOT}/unrar/resource.cpp
    ${ROOT}/unrar/match.cpp ${ROOT}/unrar/timefn.cpp ${ROOT}/unrar/rdwrfn.cpp
    ${ROOT}/unrar/consio.cpp ${ROOT}/unrar/options.cpp ${ROOT}/unrar/errhnd.cpp
    ${ROOT}/unrar/rarvm.cpp ${ROOT}/unrar/secpassword.cpp ${ROOT}/unrar/rijndael.cpp
    ${ROOT}/unrar/getbits.cpp ${ROOT}/unrar/sha1.cpp ${ROOT}/unrar/sha256.cpp
    ${ROOT}/unrar/blake2s.cpp ${ROOT}/unrar/hash.cpp ${ROOT}/unrar/extinfo.cpp
    ${ROOT}/unrar/extract.cpp ${ROOT}/unrar/volume.cpp ${ROOT}/unrar/list.cpp
    ${ROOT}/unrar/find.cpp ${ROOT}/unrar/unpack.cpp ${ROOT}/unrar/headers.cpp
    ${ROOT}/unrar/threadpool.cpp ${ROOT}/unrar/rs16.cpp ${ROOT}/unrar/cmddata.cpp
    ${ROOT}/unrar/ui.cpp ${ROOT}/unrar/filestr.cpp ${ROOT}/unrar/scantree.cpp
    ${ROOT}/unrar/dll.cpp ${ROOT}/unrar/qopen.cpp ${ROOT}/unrar/largepage.cpp
)
if(WIN32)
    list(APPEND UNRAR_SOURCES ${ROOT}/unrar/isnt.cpp ${ROOT}/unrar/motw.cpp)
endif()
foreach(SRC_FILE ${UNRAR_SOURCES})
    if(EXISTS "${SRC_FILE}")
        list(APPEND VALID_UNRAR_SOURCES "${SRC_FILE}")
    endif()
endforeach()

add_library(unrar_lib STATIC ${VALID_UNRAR_SOURCES})
target_include_directories(unrar_lib PUBLIC "${ROOT}/unrar" "${ROOT}/unrardll")
target_compile_definitions(unrar_lib PUBLIC RARDLL SILENT)

if(WIN32)
    target_compile_definitions(unrar_lib PUBLIC _WIN_ALL WINVER=0x0601 _UNICODE UNICODE)
else()
    target_compile_definitions(unrar_lib PUBLIC _UNIX)
endif()

set_target_properties(unrar_lib PROPERTIES CXX_STANDARD 14 AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
if(MSVC)
    target_compile_options(unrar_lib PRIVATE /W0 /MT)
else()
    target_compile_options(unrar_lib PRIVATE -w -Wno-error)
endif()

set(MOBILE_SOURCES
    ${ROOT}/api.cpp ${ROOT}/filebrowser.cpp ${ROOT}/appconfig.cpp
    ${ROOT}/headlessapp.cpp ${ROOT}/commandworker.cpp ${ROOT}/filewatcher.cpp
    ${ROOT}/notificationclient.cpp ${ROOT}/qftp.cpp ${ROOT}/sfdl.cpp
    ${ROOT}/ftplistfiles.cpp ${ROOT}/ftpdownload.cpp ${ROOT}/crc32.cpp
    ${ROOT}/crcsfvmanager.cpp ${ROOT}/downloadmgr.cpp ${ROOT}/processstepmgr.cpp
    ${ROOT}/webservermgr.cpp ${ROOT}/filwatchermgr.cpp ${ROOT}/unrarmgr.cpp
    ${ROOT}/taskbarprogressmanager.cpp ${ROOT}/unrar.cpp ${ROOT}/qaesencryption.cpp
    ${ROOT}/unrarextractor.cpp ${ROOT}/webserver.cpp ${ROOT}/thememanager.cpp
    ${ROOT}/ftpclientlauncher.cpp ${ROOT}/speedreportgenerator.cpp
    ${ROOT}/systemcommandmanager.cpp ${ROOT}/filecleanupmanager.cpp
    ${ROOT}/downloadsessionmodel.cpp ${ROOT}/sessionstatusmodel.cpp
    ${ROOT}/sessiondatamodel.cpp
    main.cpp AppConfigController.cpp DownloadPathHelper.cpp
)

qt_add_executable(SFDLSaugerProMobile MANUAL_FINALIZATION WIN32 ${MOBILE_SOURCES} qml.qrc
    AppConfigController.h DownloadPathHelper.h)

target_include_directories(SFDLSaugerProMobile PRIVATE "${ROOT}")

target_compile_definitions(SFDLSaugerProMobile PRIVATE
    QT_NO_WARNING_OUTPUT
    APP_VERSION="1.7.0"
    QMAKE_TARGET_COMPANY="GrafSauger"
    APP_PRODUCT="SFDLSauger Pro Mobile"
    QMAKE_TARGET_DESCRIPTION="SFDLSauger Pro - SFDL Downloader [4] MLCBoard.com"
    QMAKE_TARGET_COPYRIGHT="2019 - 2026 by GrafSauger"
    QAPPLICATION_CLASS=QGuiApplication
)

target_link_libraries(SFDLSaugerProMobile PRIVATE
    Qt6::Core Qt6::Gui Qt6::Network Qt6::Xml Qt6::Concurrent
    Qt6::Quick Qt6::QuickControls2 Qt6::QuickDialogs2 Qt6::Qml
    unrar_lib
)

if(WIN32)
    target_link_libraries(SFDLSaugerProMobile PRIVATE ws2_32 user32 shell32 advapi32 ole32 oleaut32 uuid)
endif()

if(ANDROID)
    set_target_properties(SFDLSaugerProMobile PROPERTIES
        QT_ANDROID_PACKAGE_SOURCE_DIR  "${CMAKE_CURRENT_SOURCE_DIR}/android"
        QT_ANDROID_PACKAGE_NAME         "org.grafsauger.sfdlsaugerpro"
        QT_ANDROID_APP_NAME             "SFDLSauger Pro"
        QT_ANDROID_VERSION_NAME         "${PROJECT_VERSION}"
        QT_ANDROID_VERSION_CODE         170
        QT_ANDROID_MIN_SDK_VERSION      28
        QT_ANDROID_TARGET_SDK_VERSION   35
    )
endif()

qt_finalize_executable(SFDLSaugerProMobile)
