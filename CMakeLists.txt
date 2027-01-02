cmake_minimum_required(VERSION 3.10)

# Aurore (boreale-labs/Aurore, main) lives in library/aurore as a git submodule:
# xfangfang/borealis renamed, with our fixes and some from its other forks.
set(AURORE_LIBRARY ${CMAKE_CURRENT_SOURCE_DIR}/library/aurore/library)

# On the Switch, draw with deko3d (devkitPro's own GPU API) rather than mesa's
# OpenGL: mesa (libEGL + libglapi) was ~5 MB of the 9.4 MB .nro and most of
# the start-up time. -DAURORE_GRAPHICS=GL3 (make GL=1) builds the OpenGL
# variant. Set before Aurore's options so this default wins.
if (AURORE_PLATFORM MATCHES "^SWITCH2?$" AND NOT AURORE_GRAPHICS)   # a Switch 2 is drawn with drako3d, deko3d's API: DEKO3D too
    set(AURORE_GRAPHICS DEKO3D CACHE STRING "" FORCE)
endif ()

# The web simulator (web/README.md): the desktop build, compiled by
# Emscripten for a browser, with SDL3 and OpenGL ES 3 (WebGL 2) from
# Emscripten's own ports instead of the system's. Its toolchain file
# (emcmake) is only read by project(), below.
set(PULKA_WEB OFF)
if (CMAKE_TOOLCHAIN_FILE MATCHES "Emscripten\\.cmake$")
    set(PULKA_WEB ON)
endif ()
if (PULKA_WEB)
    set(AURORE_PLATFORM DESKTOP CACHE STRING "" FORCE)
    set(AURORE_WINDOW SDL3 CACHE STRING "" FORCE)
    set(USE_SYSTEM_SDL3 ON CACHE BOOL "" FORCE)
    set(AURORE_GRAPHICS GLES3 CACHE STRING "" FORCE)
    set(SDL3_DIR ${CMAKE_CURRENT_SOURCE_DIR}/web/cmake)
    add_compile_options(-pthread -sUSE_SDL=3 -sUSE_ZLIB=1 -fexceptions)
endif ()

# The desktop build is the simulator, built in Release: Aurore's debugging
# aids still read from the environment there (AURORE_INSPECTOR,
# AURORE_HOT_RELOAD…; docs/environment.md in Aurore). -DAURORE_DEV_TOOLS=AUTO
# leaves them out of a release build again.
# Its window is SDL3's, Aurore's default on the desktop
# (boreale-labs/Aurore#92); -DAURORE_WINDOW=GLFW builds the GLFW one.
if (AURORE_PLATFORM STREQUAL "DESKTOP" AND NOT PULKA_WEB)
    set(AURORE_DEV_TOOLS ON CACHE STRING "")
endif ()

# AURORE_PLATFORM / AURORE_GRAPHICS … options, and the PLATFORM_* and USE_*
# variables they set.
include(${AURORE_LIBRARY}/cmake/commonOption.cmake)

# Sets up the devkitPro cross-toolchain when AURORE_PLATFORM=SWITCH (SWITCH2: ounce-devkit's, `make switch2`).
include(${AURORE_LIBRARY}/cmake/toolchain.cmake)

project(pulka LANGUAGES CXX C)

if (PLATFORM_SWITCH)
    if (USE_DEKO3D)
        message(STATUS "Pulka renderer: deko3d")
    else ()
        message(STATUS "Pulka renderer: OpenGL (mesa)")
    endif ()
endif ()
# devkitPro's platform file defaults to Release (-O2 -g; elf2nro keeps no
# debug data). Aurore prints its "Build Type:" line before project() picks
# that default, so say what is actually used.
string(TOUPPER "${CMAKE_BUILD_TYPE}" PULKA_BUILD_TYPE_UC)
message(STATUS "Pulka build type: ${CMAKE_BUILD_TYPE}; C++ flags: ${CMAKE_CXX_FLAGS} ${CMAKE_CXX_FLAGS_${PULKA_BUILD_TYPE_UC}}")

# App metadata. The NACP version must match the release tag (CI checks it).
# release-please bumps these three lines (see release-please-config.json).
set(VERSION_MAJOR "1") # x-release-please-major
set(VERSION_MINOR "0") # x-release-please-minor
set(VERSION_ALTER "0") # x-release-please-patch
set(APP_VERSION "${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_ALTER}")
set(PROJECT_TITLEID "")
set(PROJECT_AUTHOR "JigSawFr")
set(PROJECT_ICON ${CMAKE_CURRENT_SOURCE_DIR}/icon.jpg)
set(PROJECT_RESOURCES ${CMAKE_CURRENT_SOURCE_DIR}/resources)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)

# On desktop Aurore looks for "<AURORE_RESOURCES_ROOT>/resources/" at runtime:
# point it at the merged copy assembled below.
if (PULKA_WEB)
    # Packaged into the page's file system at /app/resources (the web target's
    # --preload-file, below).
    set(AURORE_RESOURCES_ROOT /app)
elseif (PLATFORM_DESKTOP)
    set(AURORE_RESOURCES_ROOT ${CMAKE_BINARY_DIR})
endif ()

# Aurore links stdc++fs under clang, which Emscripten's libc++ has no
# need of: an empty stand-in.
if (PULKA_WEB)
    add_library(stdc++fs INTERFACE)
endif ()

add_subdirectory(${AURORE_LIBRARY} ${CMAKE_BINARY_DIR}/aurore)

# deko3d draws with nanovg's shaders, which Aurore compiles with uam (part of
# switch-dev) and builds into the library (<build>/aurore/dksh/).
# Without uam it only warns and looks for them in the romfs, where Pulka
# puts none: the app would stop at its first frame, so stop here instead.
if (PLATFORM_SWITCH AND USE_DEKO3D)
    file(READ ${CMAKE_BINARY_DIR}/aurore/dksh/dk_shaders.h PULKA_DKSH_HEADER)
    if (PULKA_DKSH_HEADER MATCHES "nullptr")
        message(FATAL_ERROR "Aurore could not compile the deko3d shaders: install uam (dkp-pacman -S uam)")
    endif ()
endif ()

# The Lantern client (boreale-labs/lantern-sdk, a submodule in library/lantern-sdk):
# the protocol's whole client, built from its sources with Pulka's
# toolchain. Its TLS transport depends on the platform: mbedTLS over the
# console's sockets on the Switch (devkitPro's switch-mbedtls), libcurl on a
# desktop, and none in a browser (source/sim/web_http.cpp answers instead).
set(LANTERN_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LANTERN_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(LANTERN_INSTALL OFF CACHE BOOL "" FORCE)
if (PLATFORM_SWITCH)
    set(LANTERN_CURL OFF CACHE STRING "" FORCE)
    set(LANTERN_MBEDTLS ON CACHE STRING "" FORCE)
elseif (PULKA_WEB)
    set(LANTERN_CURL OFF CACHE STRING "" FORCE)
    set(LANTERN_MBEDTLS OFF CACHE STRING "" FORCE)
else ()
    set(LANTERN_CURL ON CACHE STRING "" FORCE)
    set(LANTERN_MBEDTLS OFF CACHE STRING "" FORCE)
endif ()
add_subdirectory(library/lantern-sdk/cpp ${CMAKE_BINARY_DIR}/lantern)
list(APPEND PULKA_LIBS Lantern::lantern)
if (PLATFORM_SWITCH)
    list(APPEND PULKA_LIBS Lantern::mbedtls)
elseif (NOT PULKA_WEB)
    list(APPEND PULKA_LIBS Lantern::curl)
endif ()

# The HTTPS a console serves its files to the others over (lantern_app/peer_tls):
# mbedTLS on the Switch, and on a desktop that has it (libmbedtls-dev); without
# it a desktop build serves plain HTTP. A browser serves nothing.
option(PULKA_PEER_TLS "Serve files to other consoles over HTTPS (mbedTLS)" ON)
set(PULKA_PEER_TLS_LIBS)
if (PLATFORM_SWITCH)
    set(PULKA_PEER_TLS_LIBS mbedtls mbedx509 mbedcrypto)
elseif (PULKA_PEER_TLS AND NOT PULKA_WEB)
    find_path(MBEDTLS_INCLUDE_DIR mbedtls/ssl.h)
    find_library(MBEDTLS_LIBRARY mbedtls)
    find_library(MBEDX509_LIBRARY mbedx509)
    find_library(MBEDCRYPTO_LIBRARY mbedcrypto)
    if (MBEDTLS_INCLUDE_DIR AND MBEDTLS_LIBRARY AND MBEDX509_LIBRARY AND MBEDCRYPTO_LIBRARY)
        set(PULKA_PEER_TLS_LIBS ${MBEDTLS_LIBRARY} ${MBEDX509_LIBRARY} ${MBEDCRYPTO_LIBRARY})
        list(APPEND PULKA_INCLUDES ${MBEDTLS_INCLUDE_DIR})
    else ()
        message(STATUS "mbedTLS not found (libmbedtls-dev): files are shared over plain HTTP in this build")
    endif ()
endif ()
list(APPEND PULKA_LIBS ${PULKA_PEER_TLS_LIBS})

find_package(Threads REQUIRED)
list(APPEND PULKA_LIBS ${CMAKE_THREAD_LIBS_INIT})

# libcurl for the update check (util/http.cpp). On the Switch: devkitPro's
# switch-curl portlib (TLS through the console's ssl service), static, so its
# own dependencies are listed after it. zstd for the .ncz contents
# (install/content_stream.cpp): the switch-zstd portlib, the system's
# libzstd on a desktop. libwebp for the title database's icons
# (action/library_icons.cpp): switch-libwebp, the system's libwebp.
if (PLATFORM_SWITCH)
    list(APPEND PULKA_LIBS curl zstd webp z nx)
elseif (PULKA_WEB)
    # No libcurl in a browser (source/sim/web_http.cpp answers instead);
    # zstd and libwebp, which Emscripten has no port of, built from their
    # releases: zstd's decoder for the .ncz contents and its encoder for the
    # report as QR codes (util/report_qr), WebP's decoder for the icons.
    include(FetchContent)
    FetchContent_Declare(zstd
        URL https://github.com/facebook/zstd/releases/download/v1.6.0/zstd-1.6.0.tar.gz
        URL_HASH SHA256=2ba599ae2a257976278e7e71e998433a387bfd18aa7b78678229fd5d84f5e9b8
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE
        SOURCE_SUBDIR none)   # its sources only: Pulka compiles what it uses
    FetchContent_MakeAvailable(zstd)
    file(GLOB PULKA_ZSTD_SRC ${zstd_SOURCE_DIR}/lib/common/*.c ${zstd_SOURCE_DIR}/lib/decompress/*.c
                              ${zstd_SOURCE_DIR}/lib/compress/*.c)
    add_library(pulka_zstd STATIC ${PULKA_ZSTD_SRC})
    target_include_directories(pulka_zstd PUBLIC ${zstd_SOURCE_DIR}/lib)
    target_compile_definitions(pulka_zstd PRIVATE ZSTD_DISABLE_ASM ZSTD_MULTITHREAD=0)
    target_compile_options(pulka_zstd PRIVATE -w)
    FetchContent_Declare(libwebp
        URL https://storage.googleapis.com/downloads.webmproject.org/releases/webp/libwebp-1.6.0.tar.gz
        URL_HASH SHA256=e4ab7009bf0629fd11982d4c2aa83964cf244cffba7347ecd39019a9e38c4564
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE
        SOURCE_SUBDIR none)   # its sources only: Pulka compiles what it uses
    FetchContent_MakeAvailable(libwebp)
    file(GLOB PULKA_WEBP_SRC ${libwebp_SOURCE_DIR}/src/dec/*.c ${libwebp_SOURCE_DIR}/src/dsp/*.c
         ${libwebp_SOURCE_DIR}/src/utils/*.c)
    add_library(pulka_webp STATIC ${PULKA_WEBP_SRC})
    target_include_directories(pulka_webp PUBLIC ${libwebp_SOURCE_DIR}/src PRIVATE ${libwebp_SOURCE_DIR})
    target_compile_options(pulka_webp PRIVATE -w)
    list(APPEND PULKA_LIBS pulka_zstd pulka_webp)
else ()
    find_package(CURL REQUIRED)
    find_package(ZLIB REQUIRED)   # util/zip_read.cpp (the Switch links z above)
    find_library(ZSTD_LIBRARY zstd REQUIRED)
    find_path(ZSTD_INCLUDE_DIR zstd.h REQUIRED)
    find_library(WEBP_LIBRARY webp REQUIRED)
    find_path(WEBP_INCLUDE_DIR webp/decode.h REQUIRED)
    list(APPEND PULKA_LIBS CURL::libcurl ZLIB::ZLIB ${ZSTD_LIBRARY} ${WEBP_LIBRARY})
    list(APPEND PULKA_INCLUDES ${ZSTD_INCLUDE_DIR} ${WEBP_INCLUDE_DIR})
endif ()

# LZ4 (BSD-2, third_party/lz4, kept in the repository): the compressor of the
# developer tool that compresses an installed game (install/compress_title).
# One copy for every platform; no portlib or system library to find.
add_library(pulka_lz4 STATIC third_party/lz4/lz4.c third_party/lz4/lz4hc.c)
target_include_directories(pulka_lz4 PUBLIC third_party/lz4)
target_compile_options(pulka_lz4 PRIVATE -w)
list(APPEND PULKA_LIBS pulka_lz4)

# Sources: UI (C++) + service layer. The real service layer (source/core/*.c)
# talks to libnx and is Switch-only; the desktop build swaps in the simulated
# backend (source/sim/ and the kit's sim/) so the UI can be run and screenshotted on a PC.
# The kit (boreale-labs/boreale-kit, a submodule in library/boreale-kit) is built from
# its sources with Pulka's toolchain and flags, as the sources of source/kit are.
set(BOREALE_KIT ${CMAKE_CURRENT_SOURCE_DIR}/library/boreale-kit/source)
file(GLOB_RECURSE PULKA_SRC CONFIGURE_DEPENDS source/*.cpp source/*.c ${BOREALE_KIT}/*.cpp ${BOREALE_KIT}/*.c)
if (PLATFORM_SWITCH)
    list(FILTER PULKA_SRC EXCLUDE REGEX ".*/source/(kit/)?sim/.*")
    list(APPEND PULKA_SRC ${AURORE_LIBRARY}/../platforms/switch/src/switch_wrapper.c)
else ()
    list(FILTER PULKA_SRC EXCLUDE REGEX ".*/source/(kit/)?core/.*\\.c$")
    if (PULKA_WEB)
        list(FILTER PULKA_SRC EXCLUDE REGEX ".*/source/util/http\\.cpp$")
    else ()
        list(FILTER PULKA_SRC EXCLUDE REGEX ".*/source/sim/web_.*")
    endif ()
    # The console-free parts are shared with the simulator: one implementation.
    list(APPEND PULKA_SRC ${BOREALE_KIT}/core/calendar.c
                              ${BOREALE_KIT}/core/write_guard.c
                              ${BOREALE_KIT}/core/led.c
                              ${BOREALE_KIT}/core/nacp.c
                              ${BOREALE_KIT}/core/sys_platform.c
                              ${BOREALE_KIT}/core/capabilities.c
                              ${BOREALE_KIT}/core/sealed_box.c
                              ${BOREALE_KIT}/core/outbox.c)
endif ()

# What the Boréale homebrews share (boreale-labs/boreale-link, a submodule in
# library/boreale-link): the registry of the homebrews installed, the
# shared bell's files, the games' icons and names and the look they share,
# the flat files and the JSON they are written in.
set(BOREALE_LINK ${CMAKE_CURRENT_SOURCE_DIR}/library/boreale-link/source)
list(APPEND PULKA_SRC ${BOREALE_LINK}/bl_kv.c ${BOREALE_LINK}/bl_app.c ${BOREALE_LINK}/bl_json.c
                          ${BOREALE_LINK}/bl_jread.c ${BOREALE_LINK}/bl_notices.c ${BOREALE_LINK}/bl_updates.c
                          ${BOREALE_LINK}/bl_cache.c ${BOREALE_LINK}/bl_prefs.c
                          ${BOREALE_LINK}/bl_playtime.c
                          ${BOREALE_LINK}/bl_relay.c ${BOREALE_LINK}/bl_relay_nx.c ${BOREALE_LINK}/bl_link_conf.c
                          ${BOREALE_LINK}/bl_log.c ${BOREALE_LINK}/bl_trace.c
                          ${BOREALE_LINK}/bl_agent_conf.c ${BOREALE_LINK}/bl_hosver.c
                          ${BOREALE_LINK}/bl_grants.c ${BOREALE_LINK}/bl_address.c ${BOREALE_LINK}/bl_net.c)
# The kaiHEN of a Switch 2 (util/kaihen): boreale-link's console reader, its libnx half on a console only.
set(BOREALE_CONSOLE ${CMAKE_CURRENT_SOURCE_DIR}/library/boreale-link/modules/playguard/core)
list(APPEND PULKA_SRC ${BOREALE_CONSOLE}/console_info_pure.c)
if (PLATFORM_SWITCH)
    list(APPEND PULKA_SRC ${BOREALE_CONSOLE}/console_info.c ${BOREALE_LINK}/bl_awake.c ${BOREALE_LINK}/bl_playtime_nx.c)
endif ()

if (PLATFORM_SWITCH)
    # The console's CPU has the ARMv8 crypto extensions (util/crypto_hw): that one file asks for them, whatever the toolchain's default.
    set_source_files_properties(${BOREALE_KIT}/util/crypto_hw.cpp PROPERTIES COMPILE_OPTIONS "-march=armv8-a+crc+crypto")
endif ()

if (PULKA_PEER_TLS_LIBS)
    set_property(SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/source/lantern_app/peer_tls.cpp APPEND PROPERTY COMPILE_DEFINITIONS PULKA_PEER_TLS)
endif ()

program_target(${PROJECT_NAME} "${PULKA_SRC}")
set_target_properties(${PROJECT_NAME} PROPERTIES CXX_STANDARD 23)

target_include_directories(${PROJECT_NAME} PRIVATE source source/kit library/boreale-kit/source library/boreale-link/source
                           library/boreale-link/modules/playguard/core ${PULKA_INCLUDES})
# -ffunction-sections / -fdata-sections come from Aurore (PUBLIC) and
# --gc-sections from libnx's switch.specs.
# Warnings on Pulka's own sources (not Aurore, not the vendored
# stb); CI turns them into errors with -DPULKA_WERROR=ON.
option(PULKA_WERROR "Treat Pulka's compiler warnings as errors" OFF)
# Also a switch case falling into the next unmarked, a class with virtual
# functions whose destructor is not virtual (C++ only), and a name that hides
# another one (a local, a parameter, a lambda's or a member).
set(PULKA_WARNINGS -Wall -Wextra -Wimplicit-fallthrough -Wshadow $<$<COMPILE_LANGUAGE:CXX>:-Wnon-virtual-dtor>)
if (PULKA_WERROR)
    list(APPEND PULKA_WARNINGS -Werror)
endif ()
target_compile_options(${PROJECT_NAME} PRIVATE ${PULKA_WARNINGS})
# The commit built (at configure time): development builds are told apart by
# it (util/dev_builds.hpp). PULKA_COMMIT (CI: a pull request's head)
# wins over the checkout's. Empty outside a git checkout.
find_package(Git QUIET)
set(APP_COMMIT "")
if (DEFINED ENV{PULKA_COMMIT} AND NOT "$ENV{PULKA_COMMIT}" STREQUAL "")
    string(SUBSTRING "$ENV{PULKA_COMMIT}" 0 7 APP_COMMIT)
elseif (GIT_FOUND)
    execute_process(COMMAND ${GIT_EXECUTABLE} rev-parse --short=7 HEAD
                    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                    OUTPUT_VARIABLE APP_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
endif()
message(STATUS "Pulka commit: ${APP_COMMIT}")
# The pull request built (CI: PULKA_PR, its number), 0 for any other build:
# the change history says which pull request's build made a change.
set(APP_PR 0)
if ("$ENV{PULKA_PR}" MATCHES "^[1-9][0-9]*$")
    set(APP_PR "$ENV{PULKA_PR}")
endif ()
# Whether this build is the release pull request's own (CI: PULKA_RELEASE_PR=1
# on release-please's branch): app::release_pr(), so the header and Developer say
# it is a release candidate, not a build of main.
set(APP_RELEASE_PR 0)
if ("$ENV{PULKA_RELEASE_PR}" STREQUAL "1" AND NOT APP_PR EQUAL 0)
    set(APP_RELEASE_PR 1)
endif ()
# A published release (CI: the build release-please.yml calls for a vX.Y.Z tag,
# PULKA_RELEASE=1). Anything else is a development build: the version
# badge in the header (view/version_badge.hpp) says so, with the commit.
set(APP_RELEASE 0)
if ("$ENV{PULKA_RELEASE}" STREQUAL "1")
    set(APP_RELEASE 1)
endif ()
message(STATUS "Pulka release build: ${APP_RELEASE}")
# The release a development build leads to (CI: the kit's next_version.py, from
# the open release pull request), shown instead of APP_VERSION, which is the
# last release's: display only (app::display_version()), never the NACP's nor
# the update check's. Empty when unset or not X.Y.Z.
set(APP_NEXT_VERSION "")
if ("$ENV{PULKA_NEXT_VERSION}" MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    set(APP_NEXT_VERSION "$ENV{PULKA_NEXT_VERSION}")
endif ()
# On the two files that read them only: on every other file's command line
# the commit (and the pull request) would change it at each build, and ccache
# would have to preprocess each file again before finding it already compiled
# (the desktop's precompiled header, below, would be built anew every time).
set_property(SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/source/app.cpp APPEND PROPERTY COMPILE_DEFINITIONS
             APP_VERSION="${APP_VERSION}" APP_COMMIT="${APP_COMMIT}" APP_PR=${APP_PR} APP_RELEASE_PR=${APP_RELEASE_PR} APP_RELEASE=${APP_RELEASE}
             APP_NEXT_VERSION="${APP_NEXT_VERSION}")
target_link_libraries(${PROJECT_NAME} PRIVATE Aurore::aurore ${PULKA_LIBS})
# On the desktop: Aurore and the standard headers most files include,
# parsed once (a precompiled header) instead of in each of the 200-odd C++
# files: a change to a header many include (ui/ui.hpp, app.hpp) rebuilds in
# about half the time, on the web too (the desktop build, compiled by
# Emscripten). The Switch keeps compiling as before (its toolchain, and the
# release's reproducibility check, are left alone); a file that forgets an
# #include the header gives the desktop fails there. ccache takes these
# compilations with CCACHE_SLOPPINESS=pch_defines,time_macros (CI sets it),
# and clang must not write the header's date into the precompiled one:
# every file would be compiled again after each new copy of it.
if (PLATFORM_DESKTOP AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(${PROJECT_NAME} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-Xclang -fno-pch-timestamp>")
endif ()
if (PLATFORM_DESKTOP AND NOT CMAKE_VERSION VERSION_LESS 3.16)
    target_precompile_headers(${PROJECT_NAME} PRIVATE
        "$<$<COMPILE_LANGUAGE:CXX>:<aurore.hpp$<ANGLE-R>>"
        "$<$<COMPILE_LANGUAGE:CXX>:<format$<ANGLE-R>>"
        "$<$<COMPILE_LANGUAGE:CXX>:<algorithm$<ANGLE-R>>"
        "$<$<COMPILE_LANGUAGE:CXX>:<chrono$<ANGLE-R>>"
        "$<$<COMPILE_LANGUAGE:CXX>:<functional$<ANGLE-R>>"
        "$<$<COMPILE_LANGUAGE:CXX>:<memory$<ANGLE-R>>"
        "$<$<COMPILE_LANGUAGE:CXX>:<string$<ANGLE-R>>"
        "$<$<COMPILE_LANGUAGE:CXX>:<vector$<ANGLE-R>>")
endif ()
# Aurore's headers as system headers: their warnings are not Pulka's.
get_target_property(AURORE_INCLUDES Aurore::aurore INTERFACE_INCLUDE_DIRECTORIES)
target_include_directories(${PROJECT_NAME} SYSTEM PRIVATE ${AURORE_INCLUDES})
# On the Switch: a linker map (build/pulka.map) to see what makes the .nro big.
if (PLATFORM_SWITCH)
    target_link_options(${PROJECT_NAME} PRIVATE -Wl,-Map,${CMAKE_BINARY_DIR}/pulka.map)
endif ()
# The desktop simulator's demo (docs/contributing/simulator.md): the folder
# `make desktop` makes it in (tools/web_demo.cpp, tools/web_demo_art.py),
# read from there at each start; empty, none.
if (PLATFORM_DESKTOP AND NOT PULKA_WEB)
    set(PULKA_DESKTOP_DEMO "" CACHE PATH "Desktop simulator: the demo's files (tools/web_demo.cpp); empty for none")
    target_compile_definitions(${PROJECT_NAME} PRIVATE PULKA_DEMO_DIR="${PULKA_DESKTOP_DEMO}")
endif ()
# The web simulator: threads (a pool started with the page: a thread asked
# for later waits for the browser, which a busy main thread never lets it
# have), WebGL 2, the resources and the demo library server packaged
# (pulka.data), the environment for the page to set the PULKA_SIM_*
# variables and write the data folder's files before main() (and run
# dependencies to make main() wait for them or the CJK font), IDBFS to keep
# the data folder in the browser, and ccall for what the page calls while
# Pulka runs (source/sim/web_page.cpp, the kit's web/simulator.js).
if (PULKA_WEB)
    set(PULKA_WEB_DEMO ${CMAKE_BINARY_DIR}/demo CACHE PATH "Web simulator: the demo server's files (tools/web_demo.cpp)")
    target_link_options(${PROJECT_NAME} PRIVATE
        -pthread -fexceptions -sUSE_SDL=3 -sUSE_ZLIB=1
        -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sFULL_ES3
        # Not -sGROWABLE_ARRAYBUFFERS, which Emscripten suggests for threads
        # with memory growth: WebGL refuses views of a resizable buffer.
        -sALLOW_MEMORY_GROWTH -sINITIAL_MEMORY=128MB -sSTACK_SIZE=1MB -sDEFAULT_PTHREAD_STACK_SIZE=1MB
        -sPTHREAD_POOL_SIZE=16
        -sEXIT_RUNTIME=0
        -sEXPORTED_RUNTIME_METHODS=ENV,FS,IDBFS,ccall,addRunDependency,removeRunDependency
        -lidbfs.js
        # SHELL: keeps each pair together (CMake drops a repeated option).
        "SHELL:--preload-file ${CMAKE_BINARY_DIR}/resources@/app/resources"
        "SHELL:--preload-file ${PULKA_WEB_DEMO}@/app/samples/demo"
        # 2 MB that one setting alone needs (servers=together): next to the page, fetched when it is asked for (the kit's web/simulator.js).
        "SHELL:--exclude-file *together.nsp")
endif ()
# On the Switch: Aurore's userAppInit, which libnx calls before main, timed
# for the diagnostic report's start-up section (source/core/startup_hook.c).
if (PLATFORM_SWITCH)
    target_link_options(${PROJECT_NAME} PRIVATE -Wl,--wrap=userAppInit)
endif ()

# Resources: Aurore built-ins first, then ours on top, without Aurore's demo
# assets. On the Switch Aurore's desktop fonts (Inter, PromptFont's buttons)
# are dropped too (the system shared font is used); ours stay (resources/font:
# Cadran's figures).
# en-GB reuses the English strings, already in British spelling (Aurore looks
# the locale up verbatim), except the quoted system menu labels, spelt as on a
# US console ("Synchronize Clock via Internet").
set(AURORE_RESOURCES ${AURORE_LIBRARY}/../resources)
set(MERGED_RESOURCES ${CMAKE_BINARY_DIR}/resources)
set(ASSEMBLE_RESOURCES
    COMMAND ${CMAKE_COMMAND} -E remove_directory ${MERGED_RESOURCES}
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${AURORE_RESOURCES} ${MERGED_RESOURCES}
    COMMAND ${CMAKE_COMMAND} -E remove_directory ${MERGED_RESOURCES}/xml
    # Aurore's example themes: @res/themes lists Pulka's own.
    COMMAND ${CMAKE_COMMAND} -E remove_directory ${MERGED_RESOURCES}/themes
    COMMAND ${CMAKE_COMMAND} -E remove_directory ${MERGED_RESOURCES}/img/gallery
    COMMAND ${CMAKE_COMMAND} -E remove -f ${MERGED_RESOURCES}/img/tiles.png ${MERGED_RESOURCES}/img/demo_icon.jpg
            ${MERGED_RESOURCES}/img/aurore_96.png ${MERGED_RESOURCES}/img/aurore_256.png
    # The landscape and the font of the Horizon appearance (the kit's looks/README.md).
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${BOREALE_KIT}/../looks/horizon/img ${MERGED_RESOURCES}/img
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${BOREALE_KIT}/../looks/horizon/font ${MERGED_RESOURCES}/font
    # The palette Landscape, its pictures with it.
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${BOREALE_KIT}/../looks/landscape ${MERGED_RESOURCES}/themes/landscape
    # The kit's own strings (kit.json of every language), then ours on top.
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${BOREALE_KIT}/../resources ${MERGED_RESOURCES}
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${PROJECT_RESOURCES} ${MERGED_RESOURCES}
    # Boréale's sites, for the kit's screen of the Boréale universe (util/sites):
    # the menu boreale-site publishes, never a copy kept in this repository.
    COMMAND ${CMAKE_COMMAND} -E make_directory ${MERGED_RESOURCES}/boreale
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/library/boreale-site/simulator/sites.json ${MERGED_RESOURCES}/boreale/sites.json
    # What works with Pulka, ours and other authors' (action/works_with_flow), until the published list is read.
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/library/boreale-site/works-with.json ${MERGED_RESOURCES}/boreale/works-with.json
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${PROJECT_RESOURCES}/i18n/en-US ${MERGED_RESOURCES}/i18n/en-GB
    # About shows the latest releases from it (util/changelog.cpp).
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/CHANGELOG.md ${MERGED_RESOURCES}/CHANGELOG.md
    # ... and the highlights of the running version from its summary
    # (view/release_notes.cpp), the full list a press away. Not what is only
    # for the release's page on GitHub.
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/.github/release-notes ${MERGED_RESOURCES}/release-notes
    COMMAND ${CMAKE_COMMAND} -E remove -f ${MERGED_RESOURCES}/release-notes/README.md ${MERGED_RESOURCES}/release-notes/install.md
            ${MERGED_RESOURCES}/release-notes/about.md ${MERGED_RESOURCES}/img/emoji/README.md
    # Inside the app, the icon without the name (icon.jpg carries it for the
    # HOME menu; the screens say it): the brand kit's images/icon-512.png.
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/images/icon-512.png ${MERGED_RESOURCES}/img/app_icon.png
    # The shared agent, when prepared (make agent): the kit's Components screen installs it from here.
    COMMAND ${CMAKE_COMMAND} -DAGENT=${CMAKE_CURRENT_SOURCE_DIR}/build-agent -DDEST=${MERGED_RESOURCES}/sysmodules
            -DSKIP_AGENT=${PLATFORM_SWITCH2}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/bundle_sysmodules.cmake)

# The web simulator: Japanese, Korean and Chinese drawn with the characters
# the catalogs use, cut out of Noto Sans CJK (library/boreale-kit/tools/web_cjk_font.py), as the
# console draws them with its system fonts. It is served next to the page, not
# packaged: the page waits for it only in those languages, and fetches it
# after Pulka started in the others (web/README.md). Without the font or
# fontTools, the build goes on and those languages show boxes.
if (PULKA_WEB)
    set(PULKA_WEB_CJK_FONT "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc" CACHE FILEPATH
        "Web simulator: Noto Sans CJK (a .ttc) to take the CJK font from")
    find_package(Python3 COMPONENTS Interpreter)
    if (Python3_FOUND)
        execute_process(COMMAND ${Python3_EXECUTABLE} -c "import fontTools" RESULT_VARIABLE PULKA_NO_FONTTOOLS
                        OUTPUT_QUIET ERROR_QUIET)
    endif ()
    if (Python3_FOUND AND NOT PULKA_NO_FONTTOOLS AND EXISTS "${PULKA_WEB_CJK_FONT}")
        set(PULKA_CJK_CATALOGS)
        foreach (resources ${PROJECT_RESOURCES} ${BOREALE_KIT}/../resources ${AURORE_RESOURCES})
            file(GLOB catalogs ${resources}/i18n/ja/*.json ${resources}/i18n/ko/*.json
                 ${resources}/i18n/zh-Hans/*.json ${resources}/i18n/zh-Hant/*.json)
            list(APPEND PULKA_CJK_CATALOGS ${catalogs})
        endforeach ()
        add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/cjk.otf
            COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/library/boreale-kit/tools/web_cjk_font.py
                    ${PULKA_WEB_CJK_FONT} ${CMAKE_BINARY_DIR}/cjk.otf ${CMAKE_CURRENT_SOURCE_DIR}
            DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/library/boreale-kit/tools/web_cjk_font.py ${PULKA_CJK_CATALOGS}
            COMMENT "Cutting the web simulator's CJK font out of ${PULKA_WEB_CJK_FONT}")
        add_custom_target(${PROJECT_NAME}_cjk DEPENDS ${CMAKE_BINARY_DIR}/cjk.otf)
        set(PULKA_SITE_CJK COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_BINARY_DIR}/cjk.otf ${CMAKE_BINARY_DIR}/simulator/cjk.otf)
        message(STATUS "Web simulator CJK font: from ${PULKA_WEB_CJK_FONT}")
    else ()
        message(WARNING "Web simulator: no CJK font (needs Python 3 with fontTools and ${PULKA_WEB_CJK_FONT}): "
                        "Japanese, Korean and Chinese will show boxes")
    endif ()
endif ()
if (PLATFORM_SWITCH)
    # The .nro is not compressed: the catalogs (indented in the sources) go
    # into its RomFS as <name>.json.z, which Aurore inflates
    # (the kit's pack_catalogs.py, on the assembled copy). Without Python the
    # build goes on with the readable ones.
    find_program(PULKA_PYTHON NAMES python3 python)
    if (PULKA_PYTHON)
        set(PACK_CATALOGS COMMAND ${PULKA_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/library/boreale-kit/tools/pack_catalogs.py ${MERGED_RESOURCES})
    else ()
        message(WARNING "No Python: the catalogs go into the .nro's RomFS as they are (about 1.3 MB larger)")
        set(PACK_CATALOGS)
    endif ()
    add_custom_target(${PROJECT_NAME}.nro ALL DEPENDS ${PROJECT_NAME}
        COMMAND ${NX_NACPTOOL_EXE} --create "Pulka" "${PROJECT_AUTHOR}"
                "${APP_VERSION}" ${PROJECT_NAME}.nacp --titleid=${PROJECT_TITLEID}
        ${ASSEMBLE_RESOURCES}
        ${PACK_CATALOGS}
        COMMAND ${CMAKE_COMMAND} -E remove -f ${MERGED_RESOURCES}/font/aurore_text.ttf ${MERGED_RESOURCES}/font/aurore_buttons.ttf
                ${MERGED_RESOURCES}/font/OFL-Inter.txt ${MERGED_RESOURCES}/font/OFL-PromptFont.txt
        COMMAND ${NX_ELF2NRO_EXE} ${PROJECT_NAME}.elf ${PROJECT_NAME}.nro
                --icon=${PROJECT_ICON} --nacp=${PROJECT_NAME}.nacp
                --romfsdir=${MERGED_RESOURCES}
    )
else ()
    add_custom_target(${PROJECT_NAME}_resources ALL ${ASSEMBLE_RESOURCES})
    add_dependencies(${PROJECT_NAME} ${PROJECT_NAME}_resources)
endif ()

# The web simulator's site, ready to serve (web/README.md): the page from
# web/, Pulka and its packaged resources, in <build>/simulator/.
if (PULKA_WEB)
    set(PULKA_SITE ${CMAKE_BINARY_DIR}/simulator)
    # The header's look and menus (boreale.css, boreale.js), the fonts it
    # names (fonts/: Sora, Figtree, JetBrains Mono, the flags, their
    # licences) and the marks of Boréale's sites: boreale-site's, the
    # website's too (library/boreale-site).
    set(BOREALE_SITE_ASSETS ${CMAKE_CURRENT_SOURCE_DIR}/library/boreale-site/assets)
    add_custom_target(${PROJECT_NAME}_simulator ALL DEPENDS ${PROJECT_NAME}
        COMMAND ${CMAKE_COMMAND} -E remove_directory ${PULKA_SITE}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${PULKA_SITE}
        COMMAND ${CMAKE_COMMAND} -E copy
                ${CMAKE_CURRENT_SOURCE_DIR}/web/index.html ${CMAKE_CURRENT_SOURCE_DIR}/web/theme.js ${CMAKE_CURRENT_SOURCE_DIR}/library/boreale-kit/web/sim_logic.js
                ${CMAKE_CURRENT_SOURCE_DIR}/library/boreale-kit/web/simulator.js
                ${CMAKE_CURRENT_SOURCE_DIR}/web/app.js
                ${CMAKE_CURRENT_SOURCE_DIR}/web/params.json
                ${CMAKE_CURRENT_SOURCE_DIR}/library/boreale-kit/web/sw.js ${CMAKE_CURRENT_SOURCE_DIR}/web/manifest.webmanifest ${PROJECT_ICON}
                ${CMAKE_BINARY_DIR}/${PROJECT_NAME}.js ${CMAKE_BINARY_DIR}/${PROJECT_NAME}.wasm
                ${CMAKE_BINARY_DIR}/${PROJECT_NAME}.data ${PULKA_WEB_DEMO}/files/together.nsp
                ${CMAKE_CURRENT_SOURCE_DIR}/images/apple-touch-icon.png
                ${CMAKE_CURRENT_SOURCE_DIR}/images/icon-192.png ${CMAKE_CURRENT_SOURCE_DIR}/images/icon-512.png
                ${PULKA_SITE}
        COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/branding/icon.svg ${PULKA_SITE}/icon.svg
        COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/branding/mark.svg ${PULKA_SITE}/mark.svg
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${BOREALE_SITE_ASSETS}/marks ${PULKA_SITE}/marks
        COMMAND ${CMAKE_COMMAND} -E copy ${BOREALE_SITE_ASSETS}/boreale.css ${BOREALE_SITE_ASSETS}/boreale.js ${PULKA_SITE}
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${BOREALE_SITE_ASSETS}/fonts ${PULKA_SITE}/fonts
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${BOREALE_SITE_ASSETS}/landscape ${PULKA_SITE}/landscape
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/library/boreale-site/simulator ${PULKA_SITE}
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/web/i18n ${PULKA_SITE}/i18n
        ${PULKA_SITE_CJK}
        COMMENT "Assembling the web simulator's site in ${PULKA_SITE}")
    if (TARGET ${PROJECT_NAME}_cjk)
        add_dependencies(${PROJECT_NAME}_simulator ${PROJECT_NAME}_cjk)
    endif ()
endif ()

