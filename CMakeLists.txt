cmake_minimum_required(VERSION 3.21)
if(POLICY CMP0144)
    cmake_policy(SET CMP0144 NEW)
endif()

project(SFDLSaugerPro VERSION 1.7.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(APPLE)
    enable_language(OBJCXX)
endif()

option(BUILD_STATIC_APP "Build standalone static executable including unrar" ON)
set(FFMPEG_ROOT "" CACHE PATH "Optional root directory of FFmpeg (contains include/ and lib/)")

find_package(Qt6 REQUIRED COMPONENTS
    Core Widgets Gui Network Xml Multimedia MultimediaWidgets Concurrent Core5Compat LinguistTools
)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

if(BUILD_STATIC_APP)
    set(UNRAR_SOURCES
        unrar/rar.cpp unrar/strlist.cpp unrar/strfn.cpp unrar/pathfn.cpp unrar/smallfn.cpp
        unrar/global.cpp unrar/file.cpp unrar/filefn.cpp unrar/filcreat.cpp unrar/archive.cpp
        unrar/arcread.cpp unrar/unicode.cpp unrar/system.cpp unrar/crypt.cpp unrar/crc.cpp
        unrar/rawread.cpp unrar/encname.cpp unrar/resource.cpp unrar/match.cpp unrar/timefn.cpp
        unrar/rdwrfn.cpp unrar/consio.cpp unrar/options.cpp unrar/errhnd.cpp unrar/rarvm.cpp
        unrar/secpassword.cpp unrar/rijndael.cpp unrar/getbits.cpp unrar/sha1.cpp unrar/sha256.cpp
        unrar/blake2s.cpp unrar/hash.cpp unrar/extinfo.cpp unrar/extract.cpp unrar/volume.cpp
        unrar/list.cpp unrar/find.cpp unrar/unpack.cpp unrar/headers.cpp unrar/threadpool.cpp
        unrar/rs16.cpp unrar/cmddata.cpp unrar/ui.cpp unrar/filestr.cpp unrar/scantree.cpp
        unrar/dll.cpp unrar/qopen.cpp unrar/largepage.cpp
    )
    if(WIN32)
        list(APPEND UNRAR_SOURCES unrar/isnt.cpp unrar/motw.cpp)
    endif()

    set(VALID_UNRAR_SOURCES "")
    foreach(SRC_FILE ${UNRAR_SOURCES})
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${SRC_FILE}")
            list(APPEND VALID_UNRAR_SOURCES "${SRC_FILE}")
        endif()
    endforeach()

    add_library(unrar_lib STATIC ${VALID_UNRAR_SOURCES})
    target_include_directories(unrar_lib PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/unrar"
        "${CMAKE_CURRENT_SOURCE_DIR}/unrardll"
    )
    target_compile_definitions(unrar_lib PUBLIC RARDLL SILENT _UNICODE UNICODE)

    if(WIN32)
        target_compile_definitions(unrar_lib PUBLIC
            _WIN_ALL
            WINVER=0x0601
            WIN32_LEAN_AND_MEAN
            NOMINMAX
        )
    else()
        target_compile_definitions(unrar_lib PUBLIC _UNIX)
    endif()

    set_target_properties(unrar_lib PROPERTIES
        CXX_STANDARD 14
        AUTOMOC OFF
        AUTOUIC OFF
        AUTORCC OFF
    )

    if(MSVC)
        if(BUILD_STATIC_APP)
            target_compile_options(unrar_lib PRIVATE /W0 /MT)
        else()
            target_compile_options(unrar_lib PRIVATE /W0 /MD)
        endif()
    else()
        target_compile_options(unrar_lib PRIVATE -w -Wno-error)
    endif()
else()
    add_library(unrar_lib INTERFACE)
    target_include_directories(unrar_lib INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/unrardll")
    if(WIN32)
        target_link_libraries(unrar_lib INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/unrardll/unrar.lib")
    else()
        find_library(UNRAR_SHARED_LIB NAMES unrar REQUIRED)
        target_link_libraries(unrar_lib INTERFACE ${UNRAR_SHARED_LIB})
    endif()
endif()

set(APP_SOURCES
    api.cpp webapi.cpp filebrowser.cpp appconfig.cpp headlessapp.cpp
    commandworker.cpp filewatcher.cpp main.cpp notificationclient.cpp
    qftp.cpp sfdlsauger.cpp sfdl.cpp ftplistfiles.cpp ftpdownload.cpp
    about.cpp settings.cpp crc32.cpp crcsfvmanager.cpp downloadmgr.cpp
    processstepmgr.cpp webservermgr.cpp filwatchermgr.cpp unrarmgr.cpp
    taskbarprogressmanager.cpp unrar.cpp qaesencryption.cpp unrarextractor.cpp
    chatirc.cpp livelogs.cpp webserver.cpp thememanager.cpp
    ftpclientlauncher.cpp speedreportgenerator.cpp systemcommandmanager.cpp
    filecleanupmanager.cpp downloadsessionmodel.cpp sessionstatusmodel.cpp
    sessiondatamodel.cpp
    transcodedialog.cpp videotranscoder.cpp videoplayerdialog.cpp
)

set(APP_HEADERS
    api.h webapi.h appconfig.h headlessapp.h FileOrganizer.h
    commandworker.h filewatcher.h httplib.h notificationclient.h
    qftp.h sfdlsauger.h sfdl.h ftplistfiles.h ftpdownload.h
    data.h about.h settings.h crc32.h crcsfvmanager.h
    downloadmgr.h processstepmgr.h webservermgr.h filwatchermgr.h
    unrarmgr.h taskbarprogressmanager.h unrar.h qaesencryption.h
    unrarextractor.h chatirc.h livelogs.h webserver.h thememanager.h
    ftpclientlauncher.h speedreportgenerator.h systemcommandmanager.h
    filecleanupmanager.h downloadsessionmodel.h sessionstatusmodel.h
    sessiondatamodel.h
    transcodedialog.h videotranscoder.h videoplayerdialog.h
)

set(APP_FORMS
    sfdlsauger.ui about.ui settings.ui chatirc.ui livelogs.ui
    transcodedialog.ui videoplayerdialog.ui
)

set(LIBCOMMUNI_SOURCES
    libcommuni/src/core/irc.cpp libcommuni/src/core/irccommand.cpp
    libcommuni/src/core/ircconnection.cpp libcommuni/src/core/irccore.cpp
    libcommuni/src/core/ircfilter.cpp libcommuni/src/core/ircmessage.cpp
    libcommuni/src/core/ircmessage_p.cpp libcommuni/src/core/ircmessagecomposer.cpp
    libcommuni/src/core/ircmessagedecoder.cpp libcommuni/src/core/ircmessagedecoder_none.cpp
    libcommuni/src/core/ircnetwork.cpp libcommuni/src/core/ircprotocol.cpp
    libcommuni/src/model/ircbuffer.cpp libcommuni/src/model/ircbuffermodel.cpp
    libcommuni/src/model/ircchannel.cpp libcommuni/src/model/ircmodel.cpp
    libcommuni/src/model/ircuser.cpp libcommuni/src/model/ircusermodel.cpp
    libcommuni/src/util/irccommandparser.cpp libcommuni/src/util/irccommandqueue.cpp
    libcommuni/src/util/irccompleter.cpp libcommuni/src/util/irclagtimer.cpp
    libcommuni/src/util/ircpalette.cpp libcommuni/src/util/irctextformat.cpp
    libcommuni/src/util/irctoken.cpp libcommuni/src/util/ircutil.cpp
)

set(LIBCOMMUNI_HEADERS
    libcommuni/include/IrcCore/irc.h libcommuni/include/IrcCore/irccommand.h
    libcommuni/include/IrcCore/ircconnection.h libcommuni/include/IrcCore/irccore.h
    libcommuni/include/IrcCore/ircfilter.h libcommuni/include/IrcCore/ircglobal.h
    libcommuni/include/IrcCore/ircmessage.h libcommuni/include/IrcCore/ircnetwork.h
    libcommuni/include/IrcCore/ircprotocol.h libcommuni/include/IrcCore/irccommand_p.h
    libcommuni/include/IrcCore/ircconnection_p.h libcommuni/include/IrcCore/irccore_p.h
    libcommuni/include/IrcCore/ircdebug_p.h libcommuni/include/IrcCore/ircmessage_p.h
    libcommuni/include/IrcCore/ircmessagecomposer_p.h libcommuni/include/IrcCore/ircmessagedecoder_p.h
    libcommuni/include/IrcCore/ircnetwork_p.h libcommuni/include/IrcModel/ircbuffer.h
    libcommuni/include/IrcModel/ircbuffermodel.h libcommuni/include/IrcModel/ircchannel.h
    libcommuni/include/IrcModel/ircmodel.h libcommuni/include/IrcModel/ircuser.h
    libcommuni/include/IrcModel/ircusermodel.h libcommuni/include/IrcModel/ircbuffer_p.h
    libcommuni/include/IrcModel/ircbuffermodel_p.h libcommuni/include/IrcModel/ircchannel_p.h
    libcommuni/include/IrcModel/ircuser_p.h libcommuni/include/IrcModel/ircusermodel_p.h
    libcommuni/include/IrcUtil/irccommandparser.h libcommuni/include/IrcUtil/irccommandqueue.h
    libcommuni/include/IrcUtil/irccompleter.h libcommuni/include/IrcUtil/irclagtimer.h
    libcommuni/include/IrcUtil/ircpalette.h libcommuni/include/IrcUtil/irctextformat.h
    libcommuni/include/IrcUtil/ircutil.h libcommuni/include/IrcUtil/irccommandparser_p.h
    libcommuni/include/IrcUtil/irccommandqueue_p.h libcommuni/include/IrcUtil/irclagtimer_p.h
    libcommuni/include/IrcUtil/irctoken_p.h
)

set(SINGLEAPP_SOURCES
    SingleApplication/singleapplication.cpp
    SingleApplication/singleapplication_p.cpp
)

set(SINGLEAPP_HEADERS
    SingleApplication/singleapplication.h
    SingleApplication/singleapplication_p.h
)

set(PLATFORM_SOURCES "")
if(WIN32)
    list(APPEND PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/SFDLSaugerPro.rc")
elseif(APPLE)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/taskbarprogressmanager_mac.mm")
        list(APPEND PLATFORM_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/taskbarprogressmanager_mac.mm")
    endif()
endif()

qt_add_executable(SFDLSaugerPro MANUAL_FINALIZATION
    ${APP_SOURCES} ${APP_HEADERS} ${APP_FORMS}
    gfx.qrc ${PLATFORM_SOURCES}
    ${LIBCOMMUNI_SOURCES} ${LIBCOMMUNI_HEADERS}
    ${SINGLEAPP_SOURCES} ${SINGLEAPP_HEADERS}
)

set_target_properties(SFDLSaugerPro PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
)

if(MSVC AND BUILD_STATIC_APP)
    set_property(TARGET SFDLSaugerPro PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

target_include_directories(SFDLSaugerPro PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/libcommuni/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/libcommuni/include/IrcCore"
    "${CMAKE_CURRENT_SOURCE_DIR}/libcommuni/include/IrcModel"
    "${CMAKE_CURRENT_SOURCE_DIR}/libcommuni/include/IrcUtil"
    "${CMAKE_CURRENT_SOURCE_DIR}/SingleApplication"
)

target_compile_definitions(SFDLSaugerPro PRIVATE
    QT_NO_WARNING_OUTPUT
    APP_VERSION="${PROJECT_VERSION}"
    QMAKE_TARGET_COMPANY="GrafSauger"
    APP_PRODUCT="SFDLSauger Pro"
    QMAKE_TARGET_DESCRIPTION="SFDLSauger Pro - SFDL Downloader [4] MLCBoard.com"
    QMAKE_TARGET_COPYRIGHT="2019 - 2027 by GrafSauger"
    IRC_STATIC BUILD_IRC_CORE BUILD_IRC_MODEL BUILD_IRC_UTIL
    QAPPLICATION_CLASS=QApplication
)

if(WIN32)
    target_compile_definitions(SFDLSaugerPro PRIVATE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
    )
    if(MSVC)
        target_compile_options(SFDLSaugerPro PRIVATE /FIwindows.h)
    endif()
endif()

set_source_files_properties(libcommuni/src/core/ircfilter.cpp PROPERTIES SKIP_AUTOMOC ON)

set(FFMPEG_COMPONENTS avdevice avfilter avformat avcodec swscale swresample avutil)

if(FFMPEG_ROOT OR DEFINED ENV{FFMPEG_ROOT})
    if(NOT FFMPEG_ROOT)
        set(FFMPEG_ROOT "$ENV{FFMPEG_ROOT}")
    endif()

    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        find_package(PkgConfig REQUIRED)
        set(ENV{PKG_CONFIG_PATH}
            "${FFMPEG_ROOT}/lib/pkgconfig:${FFMPEG_ROOT}/lib64/pkgconfig:$ENV{PKG_CONFIG_PATH}")

        set(_ff_mods libavdevice libavfilter libavformat libavcodec
                     libswscale libswresample libavutil)

        execute_process(
            COMMAND ${PKG_CONFIG_EXECUTABLE} --static --cflags-only-I ${_ff_mods}
            OUTPUT_VARIABLE _ff_cflags OUTPUT_STRIP_TRAILING_WHITESPACE
            RESULT_VARIABLE _ff_rc1)
        execute_process(
            COMMAND ${PKG_CONFIG_EXECUTABLE} --static --libs ${_ff_mods}
            OUTPUT_VARIABLE _ff_libs OUTPUT_STRIP_TRAILING_WHITESPACE
            RESULT_VARIABLE _ff_rc2)
        if(_ff_rc1 OR _ff_rc2)
            message(FATAL_ERROR
                "pkg-config findet FFmpeg nicht in ${FFMPEG_ROOT}/lib/pkgconfig")
        endif()

        string(REPLACE "-I" "" _ff_inc "${_ff_cflags}")
        separate_arguments(_ff_inc)
        separate_arguments(_ff_libs)
        target_include_directories(SFDLSaugerPro PRIVATE ${_ff_inc})
        set(FFMPEG_LIBS -Wl,--start-group ${_ff_libs} -Wl,--end-group)
        message(STATUS "FFmpeg libs: ${FFMPEG_LIBS}")
    else()
        find_path(FFMPEG_INCLUDE_DIR libavformat/avformat.h
            HINTS "${FFMPEG_ROOT}/include" ENV FFMPEG_ROOT
            PATH_SUFFIXES include NO_DEFAULT_PATH REQUIRED)
        target_include_directories(SFDLSaugerPro PRIVATE "${FFMPEG_INCLUDE_DIR}")
        set(FFMPEG_LIBS "")
        foreach(COMP ${FFMPEG_COMPONENTS})
            find_library(FFMPEG_${COMP}_LIB NAMES ${COMP}
                HINTS "${FFMPEG_ROOT}/lib" ENV FFMPEG_ROOT
                PATH_SUFFIXES lib NO_DEFAULT_PATH REQUIRED)
            list(APPEND FFMPEG_LIBS "${FFMPEG_${COMP}_LIB}")
        endforeach()
        foreach(EXT_CODEC libx264 x264 x265 SvtAv1Enc vvenc)
            find_library(FFMPEG_${EXT_CODEC}_LIB NAMES ${EXT_CODEC}
                HINTS "${FFMPEG_ROOT}/lib" ENV FFMPEG_ROOT
                PATH_SUFFIXES lib NO_DEFAULT_PATH)
            if(FFMPEG_${EXT_CODEC}_LIB)
                list(APPEND FFMPEG_LIBS "${FFMPEG_${EXT_CODEC}_LIB}")
            endif()
        endforeach()
        if(APPLE)
            list(APPEND FFMPEG_LIBS z bz2 iconv)
        endif()
    endif()
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
        libavformat libavcodec libavdevice libavfilter libswscale libswresample libavutil
    )
    set(FFMPEG_LIBS PkgConfig::FFMPEG)
endif()

set(TS_FILES i18n/German_de.ts i18n/English_en.ts)
set(QM_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/i18n")
file(MAKE_DIRECTORY ${QM_OUTPUT_DIR})

set(QRC_CONTENT "")
set(QM_TARGET_DEPS "")
foreach(TS_FILE ${TS_FILES})
    get_filename_component(TS_BASENAME ${TS_FILE} NAME_WE)
    set(QM_FILE "${QM_OUTPUT_DIR}/${TS_BASENAME}.qm")
    add_custom_command(
        OUTPUT ${QM_FILE}
        COMMAND Qt6::lrelease -silent "${CMAKE_CURRENT_SOURCE_DIR}/${TS_FILE}" -qm "${QM_FILE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${TS_FILE}"
    )
    set(QRC_CONTENT "${QRC_CONTENT}<file alias=\"${TS_BASENAME}.qm\">${QM_FILE}</file>")
    list(APPEND QM_TARGET_DEPS "${QM_FILE}")
endforeach()

set(I18N_QRC_FILE "${CMAKE_CURRENT_BINARY_DIR}/i18n_generated.qrc")
file(WRITE ${I18N_QRC_FILE} "<RCC><qresource prefix=\"/i18n\">${QRC_CONTENT}</qresource></RCC>")
add_custom_target(translations ALL DEPENDS ${QM_TARGET_DEPS})
target_sources(SFDLSaugerPro PRIVATE ${I18N_QRC_FILE})
add_dependencies(SFDLSaugerPro translations)

if(WIN32 AND FFMPEG_ROOT)
    target_link_directories(SFDLSaugerPro PRIVATE "${FFMPEG_ROOT}/lib")
endif()

target_link_libraries(SFDLSaugerPro PRIVATE
    Qt6::Core Qt6::Widgets Qt6::Gui Qt6::Network Qt6::Xml
    Qt6::Multimedia Qt6::MultimediaWidgets Qt6::Concurrent Qt6::Core5Compat
    unrar_lib ${FFMPEG_LIBS}
)

if(WIN32)
    target_link_libraries(SFDLSaugerPro PRIVATE
        ws2_32 user32 shell32 advapi32 ole32 oleaut32 uuid
        secur32 bcrypt ncrypt crypt32 strmiids mfuuid mfplat
        shlwapi gdi32 vfw32 d3d11 dxgi
    )
elseif(APPLE)
    target_link_libraries(SFDLSaugerPro PRIVATE
        "-framework Cocoa" "-framework CoreFoundation" "-framework CoreMedia"
        "-framework CoreVideo" "-framework VideoToolbox" "-framework AudioToolbox"
        "-framework Security"
    )
endif()

qt_finalize_executable(SFDLSaugerPro)

include(GNUInstallDirs)
install(TARGETS SFDLSaugerPro BUNDLE DESTINATION . RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

