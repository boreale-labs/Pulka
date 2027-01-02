# Thin shim over CMake — the real build is in CMakeLists.txt.
#
#   make              -> ./pulka.nro            (needs devkitPro, DEVKITPRO set)
#   make dist         -> ./pulka.zip            (unzip onto the SD card root)
#   make switch2      -> ./pulka-switch2.nro    (compiles for a Switch 2: needs ounce-devkit, drako3d and uam2; it never ran on a console)
#   make agent        -> build-agent/             (the shared agent, exefs.nsp and version.txt; `make` prepares it first and bundles it)
#   make desktop      -> ./build-desktop/pulka  (UI with a simulated backend and the demo; SDL3, built with it,
#                        and Playwright for the demo's pictures: DESKTOP_DEMO= builds it without)
#   make web          -> ./build-web/simulator/     (the web simulator; needs Emscripten's emcmake)
#   make web-serve    -> make web, served at http://localhost:8000
#   make test         -> host unit tests (plain gcc/g++, ASan + UBSan + libstdc++'s assertions; parallel, all suites)
#   make check        -> make test, then the resource and source checks and compat.json
#   make fuzz         -> libFuzzer runs of the parsers (clang; FUZZ_SECONDS=30 each, parallel)
#   make nxlink       -> push to a Switch running hbmenu (press Y there first)
#
# GL=1 builds the Switch .nro with OpenGL (mesa) instead of deko3d.
# JOBS=n sets the parallel build (and host test) jobs (default: every core).
# SAN= turns the sanitizers of the host tests off (e.g. a compiler without
# them). COV=--coverage builds them for gcov (CI: with gcc and SAN=, summarised
# by gcovr).
# SOURCE_DATE_EPOCH (default: the last commit's time) dates every file of the
# release zips, so the same commit gives the same zip.
# CMAKE_C_COMPILER_LAUNCHER / CMAKE_CXX_COMPILER_LAUNCHER=ccache in the
# environment are picked up by CMake (CI uses them). CMAKE_ARGS=... is passed
# to the configure step of `make` (so `make dist`) and `make desktop` (CI
# builds both with CMAKE_ARGS=-DPULKA_WERROR=ON, warnings as errors).

TARGET  := pulka
BUILD   := build
# The kit (library/boreale-kit, a submodule): its sources are built by the suites that need them; its own suites run in its repository.
KIT     := library/boreale-kit/source
DESKTOP := build-desktop
WEB     := build-web
CC      ?= gcc
CXX     ?= g++
TESTOUT := $(BUILD)/host-tests
JOBS    ?= $(shell nproc 2>/dev/null || echo 4)
SAN     ?= -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined
COV     ?=
# `ccache` in front of each compilation of the host tests (CI), empty otherwise.
CCACHE  ?=
# -Wshadow as the app is built (CMakeLists.txt); -Ilibrary/boreale-kit/tests:
# the kit's check.h, the CHECK() every suite uses, and its fs.hpp, temp_dir.hpp
# and fake_switch_base.h. _GLIBCXX_ASSERTIONS: libstdc++ checks what the
# sanitizers cannot see, an index within a vector's capacity but past its
# size, front() of an empty container, a string_view cut past its end
# (the fuzz targets below take it too).
CWARN   := -Wall -Wextra -Wshadow -Werror -D_GLIBCXX_ASSERTIONS $(SAN) $(COV) -Itests -Ilibrary/boreale-kit/tests
SOURCE_DATE_EPOCH ?= $(shell git log -1 --format=%ct 2>/dev/null || echo 0)
# A zip that depends only on the files: one date for all, entries in a fixed
# order, no extra file attributes (-X), and TZ=UTC as a zip keeps local times.
# Run inside the tree, the zip file last.
ZIP_TREE = find . -exec touch -h -d @$(SOURCE_DATE_EPOCH) {} + && find . -mindepth 1 | LC_ALL=C sort | TZ=UTC zip -X -@
CMAKE_ARGS ?=
JSON_HPP := library/aurore/library/include/aurore/extern/nlohmann/json.hpp

.PHONY: all switch2 clean dist nxlink desktop web web-serve site test fuzz check atlas-contract agent FORCE

RENDERER := $(if $(GL),-DAURORE_GRAPHICS=GL3,-DAURORE_GRAPHICS=DEKO3D)

# The shared agent (library/boreale-link/agent/, the sysmodule that holds the
# console's one broker connection), carried in the app's romfs
# (cmake/bundle_sysmodules.cmake). It follows the submodule: a release's
# published file on a vX.Y.Z tag, else compiled from the commit, which takes
# boreale-kit's console helpers from the sibling submodule and needs devkitPro.
# Either way it says what it is (library/boreale-kit/tools/carry_agent.py).
AGENT_DIR := library/boreale-link/agent
CARRIED   := build-agent
agent:
	@MAKE="$(MAKE)" CARRY_RELEASE_ONLY="$(PULKA_RELEASE)" python3 library/boreale-kit/tools/carry_agent.py $(CARRIED)

all: agent
	@cmake -B $(BUILD) -S . -DAURORE_PLATFORM=SWITCH $(RENDERER) $(CMAKE_ARGS)
	@cmake --build $(BUILD) --target $(TARGET).nro -j $(JOBS)
	@cp $(BUILD)/$(TARGET).nro  $(TARGET).nro
	@cp $(BUILD)/$(TARGET).nacp $(TARGET).nacp

# A Switch 2 (libounce, a libnx fork, drawn with drako3d): the same code, built with ounce-devkit's toolchain
# (docs/contributing/build.md). The agent goes in as a kaiHEN plugin (library/boreale-kit/tools/carry_agent.py --switch2), not as a
# sysmodule; it compiles only: no installer,
# and the build has never run on a console. The result is pulka-switch2.nro.
SWITCH2_BUILD := build-switch2
switch2:
	@MAKE="$(MAKE)" python3 library/boreale-kit/tools/carry_agent.py --switch2 $(CARRIED)-switch2
	@. "$$DEVKITPRO/switch2vars.sh" && aarch64-none-elf-cmake -B $(SWITCH2_BUILD) -S . -DAURORE_PLATFORM=SWITCH2 \
	    -DAURORE_GRAPHICS=DEKO3D $(CMAKE_ARGS) && cmake --build $(SWITCH2_BUILD) --target $(TARGET).nro -j $(JOBS)
	@cp $(SWITCH2_BUILD)/$(TARGET).nro $(TARGET)-switch2.nro

# Layout on the SD card: the folder the Boréale apps share, switch/boreale/
# (hbmenu / hb-appstore / sphaira convention) + the sphaira GitHub-updater
# entry. The GPL text travels with the binary.
dist: all
	@echo making dist ...
	@rm -rf out/ $(TARGET).zip
	@mkdir -p out/switch/boreale out/config/sphaira/github
	@cp $(BUILD)/$(TARGET).nro out/switch/boreale/
	@cp LICENSE out/switch/boreale/$(TARGET)-LICENSE.txt
	@cp packaging/sphaira/$(TARGET).json out/config/sphaira/github/
	@cd out && $(ZIP_TREE) ../$(TARGET).zip

# The simulators' demo (web/README.md, docs/contributing/simulator.md): its
# library server and the other services' answers about its made-up games,
# made on the host by tools/web_demo.cpp (the install suites' package
# builders, with libzstd and zlib) and tools/web_demo_art.py (its pictures:
# SVG scenes rendered in Chromium through Playwright, saved with Pillow, by
# ART_PYTHON), into <build>/demo/: packaged with the web simulator, read from
# there by the desktop one.
WEB_DEMO_SOURCES := tools/web_demo.cpp $(KIT)/util/aes.cpp source/install/rsa.cpp source/install/pfs.cpp \
                source/install/cnmt.cpp source/install/nca.cpp $(KIT)/util/sha256.cpp
%/web_demo: $(WEB_DEMO_SOURCES) $(wildcard tests/install/*.hpp) $(BUILD)/lantern-host/liblantern.a
	@mkdir -p $*
	$(CXX) -std=c++23 -O1 -isystem library/lantern-sdk/cpp/include -Isource -Isource/kit -I$(KIT) -Itests -Itests/install -Ilibrary/boreale-kit/tests -isystem library/aurore/library/include \
	    -Wall -Wextra -Wshadow -Werror $(WEB_DEMO_SOURCES) $(BUILD)/lantern-host/liblantern.a -lzstd -lz -o $@
ART_PYTHON ?= python3
%/demo/lantern/apps.json: %/web_demo tools/web_demo_games.json tools/web_demo_art.py library/boreale-kit/tools/art_scenes.py tools/web_demo_sources.py
	@rm -rf $*/demo
	@$(if $(filter $*,$(DESKTOP)),PULKA_DEMO_DAY=2026-10-08 )$*/web_demo $*/demo tools/web_demo_games.json
	@$(ART_PYTHON) tools/web_demo_art.py tools/web_demo_games.json $*/demo || { rm -rf $*/demo; exit 1; }
.PRECIOUS: %/web_demo %/demo/lantern/apps.json

# Then Pulka with Emscripten.
web: $(WEB)/demo/lantern/apps.json
	@emcmake cmake -B $(WEB) -S . -DCMAKE_BUILD_TYPE=Release -DPULKA_WEB_DEMO=$(abspath $(WEB))/demo $(CMAKE_ARGS)
	@"$$(command -v cmake)" --build $(WEB) -j $(JOBS)

web-serve: web
	@python3 web/serve.py $(WEB)/simulator 8000

# The website (site/README.md), the simulator in it when built: served at
# http://localhost:8000/.
site:
	@rm -rf build-site
	@SITE_SIMULATOR=$(WEB)/simulator python3 tools/build_site.py build-site .
	@python3 tools/check_site_links.py build-site
	@if [ -d $(WEB)/simulator ]; then cp -r $(WEB)/simulator build-site/simulator; fi
	@python3 web/serve.py build-site 8000

# The desktop simulator with the demo (DESKTOP_DEMO=1, the default; empty:
# without it, and without Playwright).
DESKTOP_DEMO ?= 1
desktop: $(if $(DESKTOP_DEMO),$(DESKTOP)/demo/lantern/apps.json)
	@cmake -B $(DESKTOP) -S . -DAURORE_PLATFORM=DESKTOP -DCMAKE_BUILD_TYPE=Release \
	    -DPULKA_DESKTOP_DEMO=$(if $(DESKTOP_DEMO),$(abspath $(DESKTOP))/demo,) $(CMAKE_ARGS)
	@cmake --build $(DESKTOP) -j $(JOBS)

# Host tests: one program per suite, built straight from its sources (no
# object files, so gcov's .gcno/.gcda sit next to the program in
# build/host-tests/). A suite is three variables: <name>_SRC (its sources,
# the test last), <name>_FLAGS (the standard, defines, include paths; a C++
# suite without one gets TEST_CXXFLAGS) and an optional <name>_LIBS; the test
# source's suffix picks the compiler.
# `make test` builds and runs every suite in parallel (JOBS) and keeps going
# when one fails, so a run reports every failing suite, not the first: each
# suite's output is in build/host-tests/<name>.log, and <name>.ok marks a
# passed one (CI reads both for the job summary).

# C: the kit's console-free C ($(KIT)/core, $(KIT)/util).

# C++: the UI-free helpers and flow logic ($(KIT)/util, $(KIT)/action,
# source/util), by default with TEST_CXXFLAGS (a <name>_FLAGS only where a
# suite differs). Aurore's headers (nlohmann/json) as system headers: their
# warnings are not Pulka's (clang 22 deprecates json.hpp's literal
# operators, under -Werror). util/date stands on core/calendar.c: a suite
# that links it builds that C file too (its <name>_CSRC, without having to
# say so).
TEST_CXXFLAGS   := -std=c++23 -Isource -Isource/kit -I$(KIT) -Ilibrary/boreale-link/source -isystem library/aurore/library/include
CALENDAR_C      := $(KIT)/core/calendar.c
CALENDAR_CFLAGS := -std=gnu11 -I$(KIT)/core
K := source/kit
# Aurore's Cadran (library/aurore): the kit's UI helpers, tested here.
C := library/aurore/library/lib/cadran
# A secret sealed for this console: AES and HMAC, and the console's key
# (the desktop build's random one: sim/sim_device_key.cpp).
SECRET_BOX := $(KIT)/util/secret_box.cpp $(KIT)/util/aes.cpp $(KIT)/sim/sim_device_key.cpp
# The Lantern SDK (library/lantern-sdk, a submodule), built once for the host
# suites: its client library as a static archive, no curl or mbedtls adapter
# (the suites script the transport). Built again when the submodule moves.
LANTERN_HOST := $(BUILD)/lantern-host
LANTERN_LIB  := $(LANTERN_HOST)/liblantern.a
LANTERN_INC  := -isystem library/lantern-sdk/cpp/include
$(LANTERN_LIB): $(wildcard library/lantern-sdk/cpp/CMakeLists.txt library/lantern-sdk/cpp/src/*.cpp library/lantern-sdk/cpp/include/lantern/*.hpp)
	@mkdir -p $(BUILD)
	@test -f library/lantern-sdk/cpp/CMakeLists.txt || { echo "the Lantern SDK is missing: run git submodule update --init"; exit 1; }
	cmake -S library/lantern-sdk/cpp -B $(LANTERN_HOST) -DCMAKE_BUILD_TYPE=Release -DLANTERN_BUILD_TESTS=OFF -DLANTERN_BUILD_EXAMPLES=OFF -DLANTERN_INSTALL=OFF -DLANTERN_CURL=OFF -DLANTERN_MBEDTLS=OFF > $(LANTERN_HOST).log 2>&1 || { cat $(LANTERN_HOST).log; exit 1; }
	cmake --build $(LANTERN_HOST) --target lantern -j$(JOBS) > $(LANTERN_HOST).log 2>&1 || { tail -n 30 $(LANTERN_HOST).log; exit 1; }
# The kit's connection to a server (lantern_kit/, its suites are the kit's), under Pulka's own reading of it.
LANTERN_SESSION := $(KIT)/util/clear_link.cpp $(KIT)/lantern_kit/session.cpp $(KIT)/lantern_kit/backup_offer.cpp $(KIT)/util/services.cpp $(KIT)/lantern_kit/server.cpp $(C)/util/safe_text.cpp \
                   $(KIT)/lantern_kit/maintenance.cpp $(KIT)/util/maintenance.cpp $(KIT)/util/date.cpp \
                   $(KIT)/lantern_kit/line.cpp $(KIT)/util/waiting_line.cpp $(KIT)/lantern_kit/server_probe.cpp $(KIT)/util/app_backup.cpp
# Lantern's apps and sections as the neutral catalogue.
lantern_catalog_SRC   := source/lantern_app/catalog_map.cpp source/library/catalog.cpp source/library/facts.cpp source/library/services.cpp $(KIT)/util/sha256.cpp $(KIT)/util/paths.cpp tests/lantern_catalog/test.cpp
lantern_catalog_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
lantern_catalog_LIBS  := $(LANTERN_LIB)
$(TESTOUT)/lantern_catalog: $(LANTERN_LIB)
# A Lantern server read over a scripted network.
lantern_session_SRC   := source/lantern_app/fetch.cpp $(LANTERN_SESSION) source/lantern_app/catalog_map.cpp source/library/catalog.cpp source/library/facts.cpp $(KIT)/util/sha256.cpp $(KIT)/util/paths.cpp tests/lantern_session/test.cpp
lantern_session_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
lantern_session_LIBS  := $(LANTERN_LIB)
$(TESTOUT)/lantern_session: $(LANTERN_LIB)
# Its catalogue kept for a maintenance: the file, and what is not read of it.
lantern_kept_SRC   := source/lantern_app/kept_catalogue.cpp source/lantern_app/fetch.cpp $(LANTERN_SESSION) source/lantern_app/catalog_map.cpp source/library/catalog.cpp source/library/facts.cpp $(KIT)/util/sha256.cpp $(KIT)/util/paths.cpp tests/lantern_kept/test.cpp
lantern_kept_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
lantern_kept_LIBS  := $(LANTERN_LIB)
$(TESTOUT)/lantern_kept: $(LANTERN_LIB)
# A server's account, over a scripted one.
lantern_account_SRC   := source/lantern_app/account.cpp source/lantern_app/fetch.cpp $(LANTERN_SESSION) source/lantern_app/catalog_map.cpp source/library/catalog.cpp source/library/facts.cpp $(KIT)/util/sha256.cpp $(KIT)/util/paths.cpp tests/lantern_account/test.cpp
lantern_account_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
lantern_account_LIBS  := $(LANTERN_LIB)
$(TESTOUT)/lantern_account: $(LANTERN_LIB)
# A package read by signed ranges, over a scripted network.
lantern_range_SRC   := source/lantern_app/range_source.cpp source/lantern_app/without_server.cpp source/lantern_app/line_watch.cpp source/install/split_stream.cpp source/lantern_app/fetch.cpp $(LANTERN_SESSION) source/lantern_app/catalog_map.cpp source/library/catalog.cpp source/library/facts.cpp $(KIT)/util/sha256.cpp $(KIT)/util/paths.cpp tests/lantern_range/test.cpp
lantern_range_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
lantern_range_LIBS  := $(LANTERN_LIB) -pthread
$(TESTOUT)/lantern_range: $(LANTERN_LIB)
# How fast a download went, as its server is told.
lantern_measured_SRC   := source/lantern_app/measured.cpp source/download/time_spent.cpp tests/lantern_measured/test.cpp
lantern_measured_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
lantern_measured_LIBS  := $(LANTERN_LIB)
$(TESTOUT)/lantern_measured: $(LANTERN_LIB)
# A package put together from an older copy and the ranges that differ.
lantern_delta_SRC   := source/lantern_app/delta.cpp source/lantern_app/peer_session.cpp source/lantern_app/fetch.cpp $(LANTERN_SESSION) source/lantern_app/catalog_map.cpp source/library/catalog.cpp source/library/facts.cpp $(KIT)/util/sha256.cpp $(KIT)/util/paths.cpp tests/lantern_delta/test.cpp
lantern_delta_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
lantern_delta_LIBS  := $(LANTERN_LIB)
$(TESTOUT)/lantern_delta: $(LANTERN_LIB)
# Peers found, and a package read from one, over a scripted network.
lantern_peers_SRC   := source/lantern_app/peers.cpp source/lantern_app/peer_session.cpp source/lantern_app/delta.cpp source/lantern_app/fetch.cpp $(LANTERN_SESSION) source/lantern_app/catalog_map.cpp \
                       source/library/catalog.cpp source/library/facts.cpp \
                       $(KIT)/util/sha256.cpp $(KIT)/util/paths.cpp tests/lantern_peers/test.cpp
lantern_peers_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
lantern_peers_LIBS  := $(LANTERN_LIB)
$(TESTOUT)/lantern_peers: $(LANTERN_LIB)
# A port's game data looked for on the SD card.
lantern_ports_SRC   := source/lantern_app/port_data.cpp source/library/catalog.cpp tests/lantern_ports/test.cpp
lantern_ports_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
lantern_ports_LIBS  := $(LANTERN_LIB)
$(TESTOUT)/lantern_ports: $(LANTERN_LIB)
# What a peer serves, over loopback: plain HTTP, and HTTPS as the console has
# it (libmbedtls-dev), read with the SDK's own mbedTLS transport.
LANTERN_ADAPTERS := library/lantern-sdk/cpp/adapters
lantern_peers_serve_SRC   := source/lantern_app/peer_book.cpp source/lantern_app/peer_service.cpp source/lantern_app/peer_tls.cpp source/lantern_app/peer_session.cpp \
                             source/lantern_app/given_games.cpp source/install/given.cpp source/install/cnmt.cpp \
                             $(LANTERN_ADAPTERS)/mbedtls/mbedtls_transport.cpp $(LANTERN_ADAPTERS)/http1/http1.cpp $(LANTERN_ADAPTERS)/http1/tcp.cpp \
                             $(KIT)/util/paths.cpp tests/lantern_peers_serve/test.cpp
lantern_peers_serve_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC) -DPULKA_PEER_TLS -I$(LANTERN_ADAPTERS)/mbedtls -I$(LANTERN_ADAPTERS)/http1
lantern_peers_serve_LIBS  := $(LANTERN_LIB) -lmbedtls -lmbedx509 -lmbedcrypto -lpthread
$(TESTOUT)/lantern_peers_serve: $(LANTERN_LIB)

# A `nup` package placed on the SD card (.part files, parts, resume, placed.json).
nup_place_SRC   := source/lantern_app/nup_place.cpp source/lantern_app/line_watch.cpp source/lantern_app/fetch.cpp $(LANTERN_SESSION) source/lantern_app/catalog_map.cpp source/library/catalog.cpp source/library/facts.cpp $(KIT)/util/sha256.cpp $(KIT)/util/paths.cpp tests/nup_place/test.cpp
nup_place_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
nup_place_LIBS  := $(LANTERN_LIB)
$(TESTOUT)/nup_place: $(LANTERN_LIB)

# The links a package is read over (one, then more beside it), over a scripted server; the Platform is the test's.
lantern_link_SRC   := source/lantern_app/package.cpp source/lantern_app/without_server.cpp source/lantern_app/kept_catalogue.cpp source/lantern_app/file_chunks.cpp source/lantern_app/line_watch.cpp source/lantern_app/nup_place.cpp source/lantern_app/range_source.cpp source/lantern_app/delta.cpp source/lantern_app/peer_session.cpp \
                      $(KIT)/lantern_kit/credential_store.cpp $(SECRET_BOX) source/install/split_stream.cpp source/lantern_app/fetch.cpp $(LANTERN_SESSION) source/lantern_app/catalog_map.cpp $(KIT)/lantern_kit/system.cpp \
                      source/library/catalog.cpp source/library/facts.cpp $(KIT)/util/sha256.cpp $(KIT)/util/paths.cpp tests/lantern_link/test.cpp
lantern_link_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
lantern_link_LIBS  := $(LANTERN_LIB) -pthread
$(TESTOUT)/lantern_link: $(LANTERN_LIB)

# The SD card's file system (FAT32 or exFAT), probed with a 4 GiB file, and what the split setting makes of it.
sd_fs_SRC := source/lantern_app/sd_fs.cpp $(KIT)/util/paths.cpp tests/sd_fs/test.cpp

# A launcher found on the card, and SeedSwap's dump_dirs completed with the deposit folder.
# A downloaded NSZ made into its NSP on the card.
convert_place_SRC = $(sort $(INSTALL_FORMATS) source/install/package.cpp source/install/content_stream.cpp source/install/unpack.cpp source/lantern_app/convert_place.cpp $(filter-out tests/%,$(nup_place_SRC))) tests/convert_place/test.cpp
convert_place_FLAGS = $(nup_place_FLAGS)
convert_place_LIBS  = $(nup_place_LIBS) -lzstd
$(TESTOUT)/convert_place: $(LANTERN_LIB)

launchers_SRC   := source/lantern_app/launchers.cpp $(KIT)/util/paths.cpp tests/launchers/test.cpp

# An app's whole life: read, installed, updated by a delta from the SD card's copy, removed.
homebrew_cycle_SRC   := source/lantern_app/delta.cpp source/lantern_app/peer_session.cpp source/lantern_app/fetch.cpp $(LANTERN_SESSION) source/lantern_app/catalog_map.cpp source/library/catalog.cpp source/library/facts.cpp source/homebrew/install.cpp source/homebrew/open_source.cpp source/homebrew/console_check.cpp source/saves/archive.cpp $(KIT)/util/sha256.cpp $(KIT)/util/paths.cpp $(KIT)/util/zip_write.cpp tests/homebrew_cycle/test.cpp
homebrew_cycle_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
homebrew_cycle_LIBS  := $(LANTERN_LIB) -lz
$(TESTOUT)/homebrew_cycle: $(LANTERN_LIB)

# A source of homebrew in Bivouac's open format: its files read, one beside another, where a file may go.
open_source_SRC  := source/homebrew/open_source.cpp source/library/catalog.cpp source/library/facts.cpp source/saves/archive.cpp $(KIT)/util/sha256.cpp $(KIT)/util/paths.cpp $(KIT)/util/zip_write.cpp tests/open_source/test.cpp
open_source_LIBS := -lz

# The sources of homebrew the user reads (sources.json), and what of theirs is already on the SD card.
homebrew_sources_SRC  := source/homebrew/sources.cpp source/homebrew/open_source.cpp source/library/catalog.cpp source/library/facts.cpp source/saves/archive.cpp $(KIT)/util/paths.cpp $(KIT)/util/sha256.cpp $(KIT)/util/zip_write.cpp tests/homebrew_sources/test.cpp
homebrew_sources_LIBS := -lz

# Bivouac's camp between a phone and the console: its links, the request read, then the listener over loopback.
camp_SRC  := source/homebrew/camp.cpp $(filter-out tests/%,$(open_source_SRC)) tests/camp/test.cpp
camp_LIBS := -lz
camp_server_SRC  := source/homebrew/camp_server.cpp $(filter-out tests/%,$(camp_SRC)) tests/camp_server/test.cpp
camp_server_LIBS := -lz -lpthread

# Which console a homebrew was built for (Switch 1 or Switch 2), and what may go where.
homebrew_console_SRC := source/homebrew/console_check.cpp tests/homebrew_console/test.cpp

# A homebrew package written onto the SD card, and the book of what is installed.
homebrew_install_SRC   := source/homebrew/install.cpp source/homebrew/open_source.cpp source/homebrew/console_check.cpp source/library/catalog.cpp source/library/facts.cpp source/saves/archive.cpp $(KIT)/util/sha256.cpp $(KIT)/util/paths.cpp $(KIT)/util/zip_write.cpp tests/homebrew_install/test.cpp
homebrew_install_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
homebrew_install_LIBS  := $(LANTERN_LIB) -lz
$(TESTOUT)/homebrew_install: $(LANTERN_LIB)

# What was kept under Bivouac's earlier address (migrations step 5).
bivouac_moved_SRC   := source/homebrew/bivouac_moved.cpp source/homebrew/sources.cpp $(KIT)/util/http_cache.cpp $(filter-out tests/%,$(homebrew_install_SRC)) tests/bivouac_moved/test.cpp
bivouac_moved_FLAGS := $(homebrew_install_FLAGS)
bivouac_moved_LIBS  := $(homebrew_install_LIBS)
$(TESTOUT)/bivouac_moved: $(LANTERN_LIB)

# A Lantern server's homebrew catalogue as the tab's items.
homebrew_map_SRC   := source/lantern_app/homebrew_map.cpp source/lantern_app/fetch.cpp $(LANTERN_SESSION) source/lantern_app/catalog_map.cpp source/library/catalog.cpp source/library/facts.cpp $(KIT)/util/sha256.cpp $(KIT)/util/paths.cpp tests/homebrew_map/test.cpp
homebrew_map_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
homebrew_map_LIBS  := $(LANTERN_LIB)
$(TESTOUT)/homebrew_map: $(LANTERN_LIB)

# What Pulka tells a Lantern server of the console, and the homebrew found on the SD card for it.
console_telemetry_SRC    := source/util/console_telemetry.cpp source/homebrew/on_card.cpp source/library/installed.cpp source/library/titles.cpp source/library/catalog.cpp source/library/facts.cpp $(KIT)/util/paths.cpp tests/console_telemetry/test.cpp
console_telemetry_CSRC   := $(KIT)/core/nacp.c $(KIT)/util/title_id.c
console_telemetry_CFLAGS := -std=gnu11 -I$(KIT)/core -I$(KIT)
console_telemetry_FLAGS  := $(TEST_CXXFLAGS) $(LANTERN_INC)
console_telemetry_LIBS   := $(LANTERN_LIB) -lz
$(TESTOUT)/console_telemetry: $(LANTERN_LIB)

# The install formats (source/install/: crypto, PFS0/HFS0, XCI, CNMT, NCA),
# pure C++ with the kit's SHA-256.
INSTALL_FORMATS := $(KIT)/util/aes.cpp source/install/rsa.cpp source/install/pfs.cpp source/install/cnmt.cpp \
                   source/install/nca.cpp $(KIT)/util/sha256.cpp
install_SRC := $(INSTALL_FORMATS) tests/install/test.cpp
# A content (.nca or .ncz) as it arrives, made the bytes of its NCA; zstd
# from the system (libzstd-dev), compression too, for the NCZ it builds.
install_stream_SRC  := $(INSTALL_FORMATS) source/install/content_stream.cpp tests/install_stream/test.cpp
install_stream_LIBS := -lzstd
# An NSZ made into its NSP, an XCZ into its XCI, with no key.
unpack_SRC  := $(INSTALL_FORMATS) source/install/package.cpp source/install/content_stream.cpp source/install/unpack.cpp tests/unpack/test.cpp
unpack_LIBS := -lzstd
# The integrity tree of a RomFS section.
ivfc_SRC := source/install/ivfc.cpp $(KIT)/util/sha256.cpp tests/ivfc/test.cpp
# The compression layer of an NCA section (blocks and bucket tree); liblz4 from
# the system (liblz4-dev), the layer's codec is the caller's.
compressed_storage_SRC  := source/install/compressed_storage.cpp tests/compressed_storage/test.cpp
compressed_storage_LIBS := -llz4 -pthread
# The integrity tree of a RomFS section.
ivfc_SRC := source/install/ivfc.cpp $(KIT)/util/sha256.cpp tests/ivfc/test.cpp
# An update's RomFS section over a base game's (relocation and subsection tables); liblz4 only for the shared builders.
report_qr_SRC  := $(KIT)/util/report_qr.cpp tests/report_qr/test.cpp
report_qr_LIBS := -lzstd
# The parental control over the exchange with other consoles, read from a fake pctl.
free_comm_SRC    := source/util/free_comm.cpp tests/free_comm/test.cpp
free_comm_CSRC   := source/core/parental.c library/boreale-link/source/bl_trace.c
free_comm_CFLAGS := -std=gnu11 -Isource -Itests/free_comm -Ilibrary/boreale-link/source
free_comm_FLAGS  := $(TEST_CXXFLAGS) -Itests/free_comm

bktr_SRC  := $(INSTALL_FORMATS) source/install/bktr.cpp source/install/ivfc.cpp tests/bktr/test.cpp
bktr_LIBS := -llz4
# A Program NCA made over with its RomFS compressed (liblz4 from the system).
recompress_SRC  := $(INSTALL_FORMATS) source/install/compressed_storage.cpp source/install/ivfc.cpp source/install/bktr.cpp source/install/recompress.cpp \
                   tests/recompress/test.cpp
recompress_LIBS := -llz4 -pthread
# The content meta of a recompressed program, and the .cnmt.nca that holds it.
recompress_meta_SRC  := $(INSTALL_FORMATS) source/install/ivfc.cpp source/install/recompress_meta.cpp tests/recompress_meta/test.cpp
recompress_meta_LIBS := -llz4
# An installed title made over with its program compressed, as a transaction,
# faults and crashes injected everywhere (liblz4 from the system).
compress_title_SRC  := $(INSTALL_FORMATS) source/install/compressed_storage.cpp source/install/ivfc.cpp source/install/bktr.cpp source/install/recompress.cpp \
                       source/install/recompress_meta.cpp source/install/compress_title.cpp tests/compress_title/test.cpp
compress_title_LIBS := -llz4 -pthread
# A package (NSP, NSZ, XCI) installed as one transaction, on a console in memory.
install_txn_SRC  := $(INSTALL_FORMATS) source/install/content_stream.cpp source/install/package.cpp \
                    source/install/installer.cpp source/install/relay_source.cpp tests/install_txn/test.cpp
install_txn_LIBS := -lzstd
# An installed game read again as the package it came from (what a console gives to another).
install_given_SRC  := $(filter-out tests/%,$(install_txn_SRC)) source/install/given.cpp tests/install_given/test.cpp
install_given_LIBS := -lzstd
# A console gives a game it installed to another on a permit, over loopback and HTTPS; the other installs it.
lantern_given_SRC   := $(filter-out tests/%,$(lantern_peers_serve_SRC)) $(filter-out source/install/cnmt.cpp tests/%,$(install_txn_SRC)) \
                       tests/lantern_given/test.cpp
lantern_given_FLAGS := $(lantern_peers_serve_FLAGS)
lantern_given_LIBS  := $(lantern_peers_serve_LIBS) -lzstd -Wl,--wrap=connect
$(TESTOUT)/lantern_given: $(LANTERN_LIB)
# The library's neutral parts (source/library/: addresses, endpoints, title ids).
LIBRARY_FORMATS := source/library/catalog.cpp
library_SRC := $(LIBRARY_FORMATS) tests/library/test.cpp
# What an earlier Pulka left on the SD card (servers, sealed credentials), read by the kit: still signed in.
old_servers_SRC   := $(KIT)/util/clear_link.cpp source/library/old_servers.cpp $(KIT)/lantern_kit/shared_servers.cpp $(KIT)/lantern_kit/servers.cpp $(KIT)/lantern_kit/server.cpp $(KIT)/lantern_kit/credential_store.cpp \
                     $(SECRET_BOX) $(KIT)/util/sha256.cpp $(KIT)/util/paths.cpp $(C)/util/safe_text.cpp tests/old_servers/test.cpp
old_servers_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
old_servers_LIBS  := $(LANTERN_LIB)
$(TESTOUT)/old_servers: $(LANTERN_LIB)
# What to read again after the servers list changed under Pulka (the kit's screen of them).
server_changes_SRC := $(KIT)/util/clear_link.cpp source/library/server_changes.cpp $(KIT)/lantern_kit/servers.cpp $(KIT)/lantern_kit/server.cpp $(KIT)/util/paths.cpp $(C)/util/safe_text.cpp tests/server_changes/test.cpp
server_changes_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
server_changes_LIBS  := $(LANTERN_LIB)
$(TESTOUT)/server_changes: $(LANTERN_LIB)
# What is kept by a server's id, under the one it has in the shared list.
server_ids_SRC := source/library/server_ids.cpp $(KIT)/util/paths.cpp tests/server_ids/test.cpp
library_titles_SRC := source/library/catalog.cpp source/library/facts.cpp source/library/titles.cpp tests/library_titles/test.cpp
# The catalogues of several servers as one.
library_together_SRC := $(filter-out tests/%,$(library_titles_SRC)) source/library/together.cpp tests/library_together/test.cpp
# What is known of the games beyond their catalogue (Nlib API's), kept on
# the SD card.
library_facts_SRC := source/library/facts.cpp tests/library_facts/test.cpp
# Which source says what of a game, in which order.
info_order_SRC := source/library/info_order.cpp source/library/about.cpp source/library/catalog.cpp $(KIT)/util/paths.cpp tests/info_order/test.cpp
# The user's servers out of a report and a journal shared, through the kit's own way out.
report_privacy_SRC := $(KIT)/util/clear_link.cpp source/action/report_privacy_logic.cpp $(KIT)/lantern_kit/servers.cpp $(KIT)/lantern_kit/server.cpp $(KIT)/util/outgoing.cpp \
                      $(KIT)/util/privacy.cpp $(KIT)/util/log_upload.cpp $(KIT)/util/log_files.cpp $(KIT)/util/paths.cpp tests/report_privacy/test.cpp
report_privacy_CSRC := library/boreale-link/source/bl_kv.c library/boreale-link/source/bl_link_conf.c
report_privacy_CFLAGS := -std=gnu11 -Ilibrary/boreale-link/source
# Whether installing here is risky: emuMMC and the names of Nintendo's servers.
safety_logic_SRC := source/action/safety_logic.cpp tests/safety_logic/test.cpp
# The tables of the lists exported (the Library, what is to get, the wishlist, the homebrew), in the kit's four formats.
export_logic_SRC   := source/action/export_logic.cpp source/library/catalog.cpp source/library/facts.cpp source/library/titles.cpp \
                      $(KIT)/util/table_export.cpp $(KIT)/util/table_export_csv.cpp $(KIT)/util/table_export_json.cpp $(KIT)/util/table_export_xlsx.cpp \
                      $(KIT)/util/table_export_pdf.cpp $(KIT)/util/zip_write.cpp $(KIT)/util/paths.cpp tests/export_logic/test.cpp
export_logic_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
export_logic_LIBS  := $(LANTERN_LIB) -lz
$(TESTOUT)/export_logic: $(LANTERN_LIB)
space_logic_SRC := source/action/space_logic.cpp tests/space_logic/test.cpp
# What a game's page answers first, and what its first button does.
game_stand_SRC := source/action/game_stand.cpp tests/game_stand/test.cpp
# An installed title read back: its contents there, of their size, hashing to their ids.
verify_title_SRC := $(INSTALL_FORMATS) source/install/recompress_meta.cpp source/install/verify_title.cpp tests/verify_title/test.cpp
# Which packages of a catalogue repair a game.
library_repair_SRC := source/library/catalog.cpp source/library/repair_plan.cpp tests/library_repair/test.cpp
# A game's local save copies: their names and which to delete.
local_backups_SRC := source/saves/local_backups.cpp tests/local_backups/test.cpp
save_history_SRC   := source/saves/history.cpp source/saves/local_backups.cpp $(KIT)/util/paths.cpp tests/save_history/test.cpp
# What this console has sent of its saves, and what is left to send ...
save_sync_SRC := source/saves/sync_book.cpp source/saves/history.cpp source/saves/local_backups.cpp $(KIT)/util/paths.cpp tests/save_sync/test.cpp
# ... and the server it goes to, over a scripted network (source/lantern_app/save_sync).
lantern_save_sync_SRC   := source/lantern_app/save_sync.cpp $(filter-out tests/%,$(save_sync_SRC)) $(LANTERN_SESSION) $(KIT)/util/sha256.cpp tests/lantern_save_sync/test.cpp
lantern_save_sync_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
lantern_save_sync_LIBS  := $(LANTERN_LIB)
$(TESTOUT)/lantern_save_sync: $(LANTERN_LIB)
# What Pulka says of the entries of the notification bell: order, tab, which can be ignored.
NOTICE_RULES := $(KIT)/util/date.cpp $(KIT)/action/notice_logic.cpp source/action/notice_rules.cpp
notice_rules_SRC := $(NOTICE_RULES) tests/notice_rules/test.cpp
# Which settings mean something now, and the tabs Pulka can start on.
settings_rules_SRC := source/action/settings_rules.cpp tests/settings_rules/test.cpp
# What must hold before a game is compressed in place (loader and FS patched).
compress_logic_SRC := $(KIT)/util/paths.cpp $(KIT)/util/patches.cpp source/action/compress_logic.cpp tests/compress_logic/test.cpp
# How well known the games are, their trend and critics (popular.json, Atlas).
library_popular_SRC := source/library/popular.cpp tests/library_popular/test.cpp
# The games still to come and how many follow each (upcoming.json, Atlas).
library_upcoming_SRC := source/library/upcoming.cpp source/library/signals.cpp tests/library_upcoming/test.cpp
# Where each game is read, by language (reach.json, Atlas).
library_reach_SRC := source/library/reach.cpp source/library/signals.cpp tests/library_reach/test.cpp
# A count with its thousands grouped (the reviews of a game's sheet).
library_digits_SRC := source/library/digits.cpp tests/library_digits/test.cpp
# How far a fetch of Atlas' files is, as the line shows it.
library_progress_SRC := tests/library_progress/test.cpp
# The other stores a game is sold on (also.json, Atlas).
library_also_SRC := source/library/also.cpp source/library/signals.cpp tests/library_also/test.cpp
# Which games Home's Atlas rows pick: Tonight's pick, in your language, missing from your series.
library_rows_SRC := source/library/rows.cpp source/library/reach.cpp source/library/recommend.cpp source/library/popular.cpp source/library/seen.cpp source/library/signals.cpp tests/library_rows/test.cpp
# The rankings of the Charts screen and of Home's row, made of Atlas' data.
library_charts_SRC := source/library/charts.cpp source/library/catalog.cpp source/library/facts.cpp source/library/popular.cpp source/library/signals.cpp source/library/titles.cpp tests/library_charts/test.cpp
# When each game was first seen on a server; the wishlist's ids.
library_seen_SRC := source/library/seen.cpp tests/library_seen/test.cpp
# A game's save as a zip archive, and back.
save_archive_SRC  := source/saves/archive.cpp $(KIT)/util/sha256.cpp $(KIT)/util/zip_write.cpp $(KIT)/util/paths.cpp tests/save_archive/test.cpp
save_archive_LIBS := -lz
# The copies of JKSV and Checkpoint taken into the history: never guessed, never changed.
save_foreign_SRC  := source/saves/foreign.cpp source/saves/history.cpp source/saves/local_backups.cpp source/saves/archive.cpp $(KIT)/util/sha256.cpp $(KIT)/util/zip_write.cpp $(KIT)/util/paths.cpp tests/save_foreign/test.cpp
save_foreign_LIBS := -lz
# A save replaced by an archive, over a journalled stand-in: cuts and failures.
save_restore_SRC  := source/saves/restore.cpp source/saves/archive.cpp $(KIT)/util/sha256.cpp $(KIT)/util/zip_write.cpp $(KIT)/util/paths.cpp tests/save_restore/test.cpp
save_restore_LIBS := -lz
# The note that a restore is under way: left by a cut, never a newer one's.
save_pending_SRC  := source/saves/pending.cpp source/saves/local_backups.cpp $(KIT)/util/paths.cpp tests/save_pending/test.cpp
# The cheat files on the SD card: build ids, their paths, those installed.
library_services_SRC := source/library/services.cpp $(KIT)/util/paths.cpp tests/library_services/test.cpp
# What the demo server says, in every language of the app (the simulators' only).
sim_demo_text_SRC := source/sim/sim_demo_text.cpp tests/sim_demo_text/test.cpp
# What Atlas knows of each game beyond its popularity (games.json,
# similar.json), and the recommendations made from every signal.
library_signals_SRC := source/library/signals.cpp tests/library_signals/test.cpp
# When the wished games come out (dates.json), and which were told.
library_releases_SRC := source/library/signals.cpp source/library/release_dates.cpp source/library/release_watch.cpp \
                        tests/library_releases/test.cpp
# What Atlas' last run changed (changes.json): the games new, the trends moved.
library_changes_SRC := source/library/signals.cpp source/library/changes.cpp tests/library_changes/test.cpp
# What the bell tells of Atlas' new games and trends, each once (news.json).
library_news_SRC := source/library/signals.cpp source/library/changes.cpp source/library/seen.cpp \
                    source/library/news.cpp tests/library_news/test.cpp
# Atlas' index.json, and which of its files to download again.
library_index_SRC := source/library/signals.cpp source/library/insights_index.cpp $(KIT)/util/sha256.cpp tests/library_index/test.cpp
library_recommend_SRC := source/library/signals.cpp source/library/popular.cpp source/library/seen.cpp \
                         source/library/recommend.cpp tests/library_recommend/test.cpp
# The console's games by title (base game, update, add-ons) and what a
# catalogue has beyond them.
library_installed_SRC := source/library/catalog.cpp source/library/facts.cpp source/library/titles.cpp source/library/installed.cpp tests/library_installed/test.cpp
# What the console said of its games at the last read, kept on the SD card.
library_kept_games_SRC := source/library/kept_games.cpp tests/library_kept_games/test.cpp
# The play times, over the file the Boréale homebrews share (boreale-link's bl_playtime).
library_play_times_SRC    := source/library/play_times.cpp tests/library_play_times/test.cpp
library_play_times_CSRC   := library/boreale-link/source/bl_playtime.c library/boreale-link/source/bl_kv.c
library_play_times_CFLAGS := -std=gnu11 -Ilibrary/boreale-link/source
# Which games the console is asked about first: those the play log saw last.
library_home_order_SRC := source/library/home_order.cpp source/library/catalog.cpp tests/library_home_order/test.cpp
# Where the first read of the games is, and when it is said on screen.
library_read_progress_SRC := source/library/read_progress.cpp tests/library_read_progress/test.cpp
# The downloads' queue (source/download/): its file, the journals in it, the
# speed, the placeholders no job keeps.
download_queue_SRC  := $(filter-out tests/%,$(install_txn_SRC)) source/download/queue.cpp source/library/catalog.cpp $(KIT)/util/paths.cpp \
                       tests/download_queue/test.cpp
download_queue_LIBS := -lzstd
# Where the time of a download goes, and what holds it back.
time_spent_SRC := source/download/time_spent.cpp tests/time_spent/test.cpp
# What would make it go faster on this console; the causes against the Lantern SDK's own.
download_advice_SRC   := source/download/time_spent.cpp source/download/advice.cpp tests/download_advice/test.cpp
download_advice_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
download_advice_LIBS  := $(LANTERN_LIB)
$(TESTOUT)/download_advice: $(LANTERN_LIB)
# The full build the app tells the console and the agent (source/util/app_build).
app_build_SRC := source/util/app_build.cpp tests/app_build/test.cpp
# What Pulka says to Home Assistant through the agent (source/link/): the
# `state` document built from the queue, and the orders it takes.
link_state_SRC    := $(filter-out tests/%,$(download_queue_SRC)) source/download/recovery.cpp source/link/link_state.cpp tests/link_state/test.cpp
link_state_LIBS   := -lzstd
# boreale-link's JSON writer is C: built apart, as the kit's calendar is.
link_state_CSRC   := library/boreale-link/source/bl_json.c
link_state_CFLAGS := -std=gnu11 -Ilibrary/boreale-link/source
# Which server a download goes on from, and what each one served.
library_reads_SRC := tests/library_reads/test.cpp

download_roster_SRC  := $(filter-out tests/%,$(download_queue_SRC)) source/download/recovery.cpp source/download/roster.cpp tests/download_roster/test.cpp
download_roster_LIBS := -lzstd
# A package read from the job's server, then from another one that has the file, over scripted servers.
download_sources_SRC   := $(sort $(filter-out tests/%,$(lantern_link_SRC) $(download_roster_SRC))) $(KIT)/lantern_kit/servers.cpp source/action/download_sources.cpp source/install/two_sources.cpp tests/download_sources/test.cpp
download_sources_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
download_sources_LIBS  := $(LANTERN_LIB) -lzstd -pthread
$(TESTOUT)/download_sources: $(LANTERN_LIB)
# Two consoles linked by the simulated radio: one installs from the other with no server, cut half-way and resumed.
direct_link_transfer_SRC   := $(sort $(filter-out tests/%,$(download_sources_SRC) $(lantern_given_SRC))) source/lantern_app/peers.cpp source/lantern_app/peers_lookup.cpp \
                              $(KIT)/util/direct_link.cpp $(KIT)/util/keep_awake.cpp $(KIT)/sim/sim_env.cpp tests/direct_link_transfer/test.cpp
# The simulated radio is C: built by $(CC), beside the calendar that util/date brings.
direct_link_transfer_CSRC   = $(CALENDAR_C) $(KIT)/sim/sim_direct_link.c
direct_link_transfer_CFLAGS = $(CALENDAR_CFLAGS) -Isource
direct_link_transfer_FLAGS := $(lantern_peers_serve_FLAGS)
direct_link_transfer_LIBS  := $(lantern_peers_serve_LIBS) -lzstd -Wl,--wrap=connect,--wrap=sendto,--wrap=recvfrom
$(TESTOUT)/direct_link_transfer: $(LANTERN_LIB)
# What a failed download's error means and what can be done about it.
download_recovery_SRC  := $(filter-out tests/%,$(download_queue_SRC)) source/download/recovery.cpp tests/download_recovery/test.cpp
download_recovery_LIBS := -lzstd
# The games a server's people sent to this console: the file, and what became of each.
sent_games_SRC  := $(filter-out tests/%,$(download_queue_SRC)) source/download/recovery.cpp source/download/sent_games.cpp tests/sent_games/test.cpp
sent_games_LIBS := -lzstd
# ... and the server that has them (source/lantern_app/sent_games).
lantern_sent_SRC   := $(filter-out tests/%,$(download_queue_SRC)) source/download/recovery.cpp source/download/sent_games.cpp source/lantern_app/sent_games.cpp $(LANTERN_SESSION) tests/lantern_sent/test.cpp
lantern_sent_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
lantern_sent_LIBS  := $(LANTERN_LIB) -lzstd
$(TESTOUT)/lantern_sent: $(LANTERN_LIB)
# The wish list tied to an account: the file, how two lists become one ...
wish_book_SRC := source/library/wish_book.cpp $(KIT)/util/paths.cpp tests/wish_book/test.cpp
# ... and the server that has the account's (source/lantern_app/wishes).
lantern_wishes_SRC   := source/library/wish_book.cpp source/lantern_app/wishes.cpp $(filter-out tests/%,$(lantern_sent_SRC)) tests/lantern_wishes/test.cpp
lantern_wishes_FLAGS := $(TEST_CXXFLAGS) $(LANTERN_INC)
lantern_wishes_LIBS  := $(LANTERN_LIB) -lzstd
$(TESTOUT)/lantern_wishes: $(LANTERN_LIB)
# Why a server could not be read, in words everyone reads.
library_server_reason_SRC  := $(filter-out tests/%,$(download_queue_SRC)) source/download/recovery.cpp source/library/server_reason.cpp tests/library_server_reason/test.cpp
library_server_reason_LIBS := -lzstd
# A package's first bytes from a file fetched ahead, the rest from its source.
prefix_source_SRC := source/install/prefix_source.cpp tests/prefix_source/test.cpp
# A package that goes on from another supply where the first one failed.
relay_source_SRC := source/install/relay_source.cpp tests/relay_source/test.cpp
# CyberFoil-DB's packs (names, icons) and their manifest; a title list made a pack.
titledb_SRC := source/titledb/pack.cpp source/titledb/manifest.cpp source/titledb/list.cpp source/titledb/nlib.cpp tests/titledb/test.cpp
# Their folders on the SD card: updates checked by their SHA-256, the sources' order.
titledb_store_SRC := $(filter-out tests/%,$(titledb_SRC)) source/titledb/store.cpp $(KIT)/util/sha256.cpp $(KIT)/util/paths.cpp \
                     tests/titledb_store/test.cpp
# A range over several connections at once, handed on in order.
split_stream_SRC  := source/install/split_stream.cpp tests/split_stream/test.cpp
split_stream_LIBS := -pthread

# A package from two servers at once, over simulated ones; TWO_SOURCES_TABLE=1 measures what is gained.
two_sources_SRC  := source/install/split_stream.cpp source/install/two_sources.cpp tests/two_sources/test.cpp
two_sources_LIBS := -pthread

# install/http_source.cpp over http::range() and http::resource_size() of the test's own.
http_source_SRC  := source/install/http_source.cpp source/install/split_stream.cpp tests/http_source/test.cpp
http_source_LIBS := -pthread
# The desktop build's console (sim/sim_install.cpp) behind install::Console.
install_sim_SRC  := $(filter-out tests/%,$(install_txn_SRC)) source/install/console_core.cpp source/sim/sim_install.cpp \
                    $(KIT)/util/paths.cpp $(KIT)/sim/sim_env.cpp tests/install_sim/test.cpp
install_sim_CSRC := $(KIT)/sim/sim_sysinfo.c
install_sim_CFLAGS := -std=gnu11 -I$(KIT)/core -Isource
install_sim_LIBS := -lzstd
# The agent's time server in agent.conf (boreale-link's bl_agent_conf, C: built apart).
agent_conf_SRC    := source/link/agent_conf.cpp $(KIT)/util/paths.cpp tests/agent_conf/test.cpp
agent_conf_CSRC   := library/boreale-link/source/bl_agent_conf.c library/boreale-link/source/bl_kv.c library/boreale-link/source/bl_log.c
agent_conf_CFLAGS := -std=gnu11 -Ilibrary/boreale-link/source
# The header-only helpers: utf8, emoji, text, json_util.
config_SRC   := $(KIT)/util/look_extra.cpp $(KIT)/util/paths.cpp $(KIT)/util/date.cpp $(KIT)/action/notice_logic.cpp source/util/config.cpp tests/config/test.cpp
# What an encrypted backup of Pulka holds, and its settings put into another config.json.
own_backup_SRC  := $(filter-out tests/%,$(config_SRC)) source/library/seen.cpp source/util/own_backup.cpp $(KIT)/util/sha256.cpp $(KIT)/util/zip_write.cpp $(KIT)/util/backup_pack.cpp tests/own_backup/test.cpp
own_backup_LIBS := -lz
# The download and its resume: without PULKA_SIM_DEV_BUILDS the desktop
# build takes the console's path, here against a fake http::download and
# http::redirect in the test (-D__SWITCH__ would reach date.cpp's switch.h).
# Aurore's own string tables (core/i18n.cpp), read from other threads while
# the language changes. A copy of the files at the submodule's commit, first
# in the include path, made again when that commit changes (the stamp holds
# it, rewritten only then). C++23, as Aurore is built (its headers use
# defaulted comparisons).
I18N_COPY    := $(TESTOUT)/aurore_i18n
I18N_STAMP   := $(TESTOUT)/aurore_i18n.commit
I18N_COMMIT  := $(shell git -C library/aurore rev-parse HEAD 2>/dev/null)
$(I18N_STAMP): FORCE | $(TESTOUT)
	@echo '$(I18N_COMMIT)' | cmp -s - $@ || echo '$(I18N_COMMIT)' > $@
$(I18N_COPY)/i18n.cpp: $(I18N_STAMP) | $(TESTOUT)
	@rm -rf $(I18N_COPY) && mkdir -p $(I18N_COPY)/library/lib/core $(I18N_COPY)/library/include/aurore/core
	@git -C library/aurore show HEAD:library/lib/core/i18n.cpp > $(I18N_COPY)/library/lib/core/i18n.cpp
	@git -C library/aurore show HEAD:library/include/aurore/core/i18n.hpp > $(I18N_COPY)/library/include/aurore/core/i18n.hpp
	@git -C library/aurore show HEAD:library/include/aurore/core/platform.hpp > $(I18N_COPY)/library/include/aurore/core/platform.hpp
	@# The suffix without a space, as newer clang wants it (-Wdeprecated-literal-operator),
	@# in this copy only: Aurore itself is built as it is.
	@sed 's/operator"" _i18n/operator""_i18n/' $(I18N_COPY)/library/lib/core/i18n.cpp > $@
# With its string and file helpers (core/util.cpp), and the logger and hooks they log through, as they are.
i18n_threads_SRC   := $(I18N_COPY)/i18n.cpp library/aurore/library/lib/core/util.cpp library/aurore/library/lib/core/inflate.cpp library/aurore/library/lib/core/logger.cpp library/aurore/library/lib/core/hooks.cpp library/aurore/library/lib/core/profile.cpp tests/i18n_threads/test.cpp
i18n_threads_FLAGS := -std=c++23 -isystem $(I18N_COPY)/library/include -isystem library/aurore/library/include \
                      $(addprefix -isystem library/aurore/library/,include/aurore/extern lib/extern/nanovg/src \
                        include/aurore/extern/tinyxml2 lib/extern/tweeny/include lib/extern/yoga) \
                      -DAURORE_RESOURCES='"./"'
i18n_threads_LIBS  := -pthread
# A C source a C++ suite links (clang++ refuses to build a .c as C++).
# The callbacks a store tells of its changes (header only).
# A whole text read as a number (header only).
# What the eShop prices left in the data folder, removed (a migration step).
no_prices_SRC := $(KIT)/util/paths.cpp source/util/no_prices.cpp tests/no_prices/test.cpp
# A cache folder's files past their life, removed.
cache_purge_SRC := source/util/cache_purge.cpp tests/cache_purge/test.cpp

# What the bell had read, carried to config.json; the journals exported before exports/, moved there (migration steps).
boreale_folders_SRC := $(KIT)/util/paths.cpp source/util/boreale_folders.cpp tests/boreale_folders/test.cpp
notices_read_SRC := $(KIT)/util/paths.cpp $(NOTICE_RULES) source/util/notices_read.cpp tests/notices_read/test.cpp
# What the app kept as PlayShelf, taken over under its new name (the kit's app_rename, then a migration step). The
# console's keys are the kit's fake ones, one for each app's name, as on the Switch.
from_playshelf_SRC := $(filter-out %/sim_device_key.cpp,$(SECRET_BOX)) $(KIT)/util/sha256.cpp $(KIT)/util/paths.cpp $(KIT)/util/app_rename.cpp source/lantern_app/launchers.cpp source/util/from_playshelf.cpp tests/from_playshelf/test.cpp
journal_exports_SRC := $(KIT)/util/paths.cpp source/util/journal_exports.cpp tests/journal_exports/test.cpp

TESTS := $(sort $(patsubst %_SRC,%,$(filter %_SRC,$(.VARIABLES))))
TEST_PROGRAMS := $(addprefix $(TESTOUT)/,$(TESTS))
TEST_OKS := $(addsuffix .ok,$(TEST_PROGRAMS))
# Every header: a suite is rebuilt when one changes (coarse, but a suite
# compiles in seconds and CI always starts cold).
TEST_HEADERS := $(wildcard library/boreale-kit/tests/*.h library/boreale-kit/tests/*.hpp tests/*.hpp tests/*/*.h tests/*/*.hpp source/*.hpp source/*/*.h source/*/*.hpp source/kit/*/*.h source/kit/*/*.hpp $(KIT)/*.hpp $(KIT)/*/*.h $(KIT)/*/*.hpp)

$(TESTOUT):
	@mkdir -p $@

# make only compares dates: this file is rewritten when the compiler or the
# flags change (CC=clang, SAN=, COV=--coverage), so the suites are rebuilt.
TEST_FLAGS_FILE := $(TESTOUT)/flags
$(TEST_FLAGS_FILE): FORCE | $(TESTOUT)
	@echo "$(CC) $(CXX) $(CWARN)" | cmp -s - $@ || echo "$(CC) $(CXX) $(CWARN)" > $@
FORCE:

# The suite's program. Second expansion: the pattern's stem names the
# variables above.
.SECONDEXPANSION:
# An optional <name>_CSRC (C files, with <name>_CFLAGS) is built by $(CC)
# into <name>.<file>.o each and linked into a C++ suite; one that links
# util/date.cpp gets CALENDAR_C (with CALENDAR_CFLAGS) when it names none.
test_flags  = $(or $($1_FLAGS),$(if $(filter %.cpp,$($1_SRC)),$(TEST_CXXFLAGS)))
# util/secret_box.cpp opens through core/sealed_box.c: a suite that links it gets that C file too.
SEALED_C    := $(KIT)/core/sealed_box.c
sealed_c     = $(if $(filter $(KIT)/util/secret_box.cpp,$($1_SRC)),$(SEALED_C))
# util/clear_link.cpp reads addresses with boreale-link's bl_address.c, built the same way.
ADDRESS_C   := library/boreale-link/source/bl_address.c
address_c    = $(if $(filter $(KIT)/util/clear_link.cpp,$($1_SRC)),$(ADDRESS_C))
test_csrc   = $(or $($1_CSRC),$(if $(filter $(KIT)/util/date.cpp,$($1_SRC)),$(CALENDAR_C))) $(call sealed_c,$1) $(call address_c,$1)
test_cflags = $(if $($1_CSRC),$($1_CFLAGS),$(CALENDAR_CFLAGS))
test_cobj   = $(TESTOUT)/$1.$(basename $(notdir $2)).o
test_cobjs  = $(foreach c,$(call test_csrc,$1),$(call test_cobj,$1,$c))
# Each source of a suite is compiled to its own object, then the objects are
# linked: ccache (CCACHE=ccache, as CI sets it) can only take a compilation of
# one file, not a compile-and-link. The driver is the suite's, as when the
# sources were compiled in one command (g++ reads a .c as C++).
test_cc     = $(if $(filter %.cpp,$($1_SRC)),$(CXX),$(CC))
test_sobj   = $(TESTOUT)/$1.d/$(subst /,_,$2).o
$(TEST_PROGRAMS): $(TESTOUT)/%: $$($$*_SRC) $$(call test_csrc,$$*) $(TEST_HEADERS) $(TEST_FLAGS_FILE) | $(TESTOUT)
	$(foreach c,$(call test_csrc,$*),$(CCACHE) $(CC) $(call test_cflags,$*) $(CWARN) -c $c -o $(call test_cobj,$*,$c) &&) true
	@mkdir -p $(TESTOUT)/$*.d
	$(foreach s,$($*_SRC),$(CCACHE) $(call test_cc,$*) $(call test_flags,$*) $(CWARN) -c $s -o $(call test_sobj,$*,$s) &&) true
	$(call test_cc,$*) $(call test_flags,$*) $(CWARN) $(foreach s,$($*_SRC),$(call test_sobj,$*,$s)) $(call test_cobjs,$*) $($*_LIBS) -o $@

# Running it: the output goes to <name>.log and the terminal; <name>.ok only
# when it passed.
$(TEST_OKS): $(TESTOUT)/%.ok: $(TESTOUT)/%
	@rm -f $@
	@$< > $<.log 2>&1; r=$$?; cat $<.log; if [ $$r -eq 0 ]; then touch $@; else echo "$*: exit status $$r" >&2; exit $$r; fi

test:
	@test -f $(JSON_HPP) || { echo "Aurore is missing (nlohmann/json for the tests): run git submodule update --init"; exit 1; }
	@rm -f $(TEST_OKS)
	@$(MAKE) --no-print-directory -k $(if $(findstring -j,$(MAKEFLAGS)),,-j$(JOBS)) -Otarget $(TEST_OKS)


# Atlas' published files (jsDelivr) read by Pulka's own readers: tools/atlas_contract.py. Needs the
# network; the weekly workflow atlas-contract.yml runs it.
ATLAS_CONTRACT_SOURCES := tools/atlas_contract.cpp source/library/also.cpp source/library/changes.cpp source/library/release_dates.cpp source/library/popular.cpp \
                          source/library/reach.cpp source/library/signals.cpp source/library/upcoming.cpp
$(BUILD)/atlas_contract: $(ATLAS_CONTRACT_SOURCES) $(wildcard source/library/*.hpp)
	@mkdir -p $(BUILD)
	$(CXX) -std=c++23 -O1 -Wall -Wextra -Wshadow -Werror -Isource -Isource/kit -I$(KIT) -Ilibrary/boreale-link/source -isystem library/aurore/library/include $(ATLAS_CONTRACT_SOURCES) -o $@
atlas-contract: $(BUILD)/atlas_contract
	python3 tools/atlas_contract.py $<

# Fuzzing: one libFuzzer program per parser of outside data (tests/fuzz/,
# see tests/README.md), built by clang with ASan and UBSan, each run for
# FUZZ_SECONDS from the seed corpus in tests/fuzz/<name>/corpus (left as it
# is: what a run finds goes to build/fuzz/<name>.corpus), with the libFuzzer
# dictionary tests/fuzz/<name>/dict when there is one. In parallel like
# `make test`, all of them even when one fails; a crash leaves its input as
# build/fuzz/<name>-crash-* (replay it: build/fuzz/<name> <that file>). A
# target is <name>_FUZZ (its sources, the fuzz target last; a .c one makes
# it a C program), an optional <name>_FUZZ_CSRC (one C source a C++ target
# links), <name>_FUZZ_FLAGS and <name>_FUZZ_LIBS. A parser a suite tests
# takes that suite's sources: $(filter-out tests/%,$(<suite>_SRC)).
FUZZOUT      := $(BUILD)/fuzz
FUZZ_SECONDS ?= 30
FUZZ_CC      ?= clang
FUZZ_CXX     ?= clang++
FUZZ_SAN     := -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer -g -O1
FUZZ_CFLAGS  := -Wall -Wextra -Wshadow -Werror -D_GLIBCXX_ASSERTIONS $(FUZZ_SAN) -Itests/fuzz -Isource -Isource/kit -I$(KIT) -isystem library/aurore/library/include
report_qr_FUZZ    := $(filter-out tests/%,$(report_qr_SRC)) tests/fuzz/report_qr/fuzz.cpp
report_qr_FUZZ_LIBS := -lzstd
zip_read_FUZZ      := $(KIT)/util/zip_read.cpp tests/fuzz/zip_read/fuzz.cpp
zip_read_FUZZ_LIBS := -lz
changelog_FUZZ     := $(KIT)/util/date.cpp $(KIT)/util/changelog.cpp $(KIT)/util/update.cpp tests/fuzz/changelog/fuzz.cpp
changelog_FUZZ_CSRC := $(CALENDAR_C)
config_FUZZ        := $(filter-out tests/%,$(config_SRC)) tests/fuzz/config/fuzz.cpp
config_FUZZ_CSRC   := $(CALENDAR_C)
install_pfs_FUZZ  := $(filter-out tests/%,$(install_SRC)) tests/fuzz/install_pfs/fuzz.cpp
install_cnmt_FUZZ := $(filter-out tests/%,$(install_SRC)) tests/fuzz/install_cnmt/fuzz.cpp
install_nca_FUZZ  := $(filter-out tests/%,$(install_SRC)) tests/fuzz/install_nca/fuzz.cpp
compressed_storage_FUZZ := $(filter-out tests/%,$(compressed_storage_SRC)) tests/fuzz/compressed_storage/fuzz.cpp
install_stream_FUZZ      := $(filter-out tests/%,$(install_stream_SRC)) tests/fuzz/install_stream/fuzz.cpp
install_stream_FUZZ_LIBS := -lzstd
unpack_FUZZ      := $(filter-out tests/%,$(unpack_SRC)) tests/fuzz/unpack/fuzz.cpp
unpack_FUZZ_LIBS := -lzstd
install_package_FUZZ      := $(filter-out tests/%,$(install_txn_SRC)) tests/fuzz/install_package/fuzz.cpp
install_package_FUZZ_LIBS := -lzstd
install_bktr_FUZZ       := $(filter-out tests/%,$(bktr_SRC)) tests/fuzz/install_bktr/fuzz.cpp
install_ivfc_FUZZ       := $(filter-out tests/%,$(ivfc_SRC)) tests/fuzz/install_ivfc/fuzz.cpp
install_recompress_FUZZ := $(filter-out tests/%,$(recompress_SRC)) tests/fuzz/install_recompress/fuzz.cpp
save_archive_FUZZ      := source/saves/archive.cpp $(KIT)/util/sha256.cpp tests/fuzz/save_archive/fuzz.cpp
save_archive_FUZZ_LIBS := -lz
camp_FUZZ              := $(filter-out tests/%,$(camp_SRC)) tests/fuzz/camp/fuzz.cpp
camp_FUZZ_LIBS         := -lz
open_source_FUZZ       := $(filter-out tests/%,$(open_source_SRC)) tests/fuzz/open_source/fuzz.cpp
open_source_FUZZ_LIBS  := -lz
titledb_FUZZ           := $(filter-out tests/%,$(titledb_SRC)) tests/fuzz/titledb/fuzz.cpp
ivfc_FUZZ  := source/install/ivfc.cpp $(KIT)/util/sha256.cpp tests/fuzz/ivfc/fuzz.cpp
bktr_FUZZ  := $(INSTALL_FORMATS) source/install/bktr.cpp source/install/ivfc.cpp tests/fuzz/bktr/fuzz.cpp
bktr_FUZZ_LIBS := -llz4
FUZZERS := $(sort $(patsubst %_FUZZ,%,$(filter %_FUZZ,$(.VARIABLES))))
FUZZ_PROGRAMS := $(addprefix $(FUZZOUT)/,$(FUZZERS))
FUZZ_RUNS := $(addsuffix .run,$(FUZZ_PROGRAMS))

$(FUZZOUT):
	@mkdir -p $@

# Rebuilt when the Makefile changes too (the flags above).
$(FUZZ_PROGRAMS): $(FUZZOUT)/%: $$($$*_FUZZ) $$($$*_FUZZ_CSRC) tests/fuzz/fuzz.h $(TEST_HEADERS) Makefile | $(FUZZOUT)
	$(if $($*_FUZZ_CSRC),$(FUZZ_CC) -std=gnu11 $(FUZZ_CFLAGS) $($*_FUZZ_FLAGS) -c $($*_FUZZ_CSRC) -o $@.c.o)
	$(if $(filter %.c,$(lastword $($*_FUZZ))),$(FUZZ_CC) -std=gnu11 -I$(KIT)/core,$(FUZZ_CXX) -std=c++23) \
		$(FUZZ_CFLAGS) $($*_FUZZ_FLAGS) $($*_FUZZ) $(if $($*_FUZZ_CSRC),$@.c.o) $($*_FUZZ_LIBS) -o $@

# A run: its output in <name>.log, its final figures on the terminal (tagged
# with its name), and on a failure what it found, with the input libFuzzer
# saved. The paths are absolute: the config target works in a folder of its
# own (paths::data_dir() is relative).
$(FUZZ_RUNS): $(FUZZOUT)/%.run: $(FUZZOUT)/%
	@mkdir -p $<.corpus
	@rm -f $<-crash-* $<-leak-* $<-timeout-* $<-oom-*
	@$(abspath $<) -max_total_time=$(FUZZ_SECONDS) -timeout=10 -rss_limit_mb=2048 -print_final_stats=1 \
		$(if $(wildcard tests/fuzz/$*/dict),-dict=$(abspath tests/fuzz/$*/dict)) -artifact_prefix=$(abspath $<)- $(abspath $<.corpus) $(abspath tests/fuzz/$*/corpus) > $<.log 2>&1; r=$$?; \
		if [ $$r -eq 0 ]; then grep -E '^(Done|stat::(number_of_executed_units|new_units_added|peak_rss_mb))' $<.log; \
		else grep -v 'Uses:' $<.log | tail -n 40; fi | sed 's/^/[$*] /'; \
		if [ $$r -ne 0 ]; then echo "$*: the fuzzer stopped with status $$r: $$(ls $<-* 2>/dev/null | head -n 1)" >&2; exit $$r; fi

fuzz:
	@test -f $(JSON_HPP) || { echo "Aurore is missing (nlohmann/json for the config target): run git submodule update --init"; exit 1; }
	@$(MAKE) --no-print-directory -k $(if $(findstring -j,$(MAKEFLAGS)),,-j$(JOBS)) -Otarget $(FUZZ_RUNS)

check: test
	python3 tools/check_resources.py .
	python3 tools/check_sources.py --allow-unreleased-pins .
	python3 tools/gen_compat.py . $(BUILD)/compat.json
	REPORT_QR_FIXTURE=$(BUILD)/report_qr.fixture $(BUILD)/host-tests/report_qr >/dev/null
	python3 tests/decode_report/test.py $(BUILD)/report_qr.fixture

clean:
	@echo clean ...
	@rm -rf $(BUILD) $(DESKTOP) $(CARRIED) out $(TARGET).zip $(TARGET).nro $(TARGET).nacp $(TARGET).elf
	@$(MAKE) --no-print-directory -C $(AGENT_DIR) clean 2>/dev/null || true

nxlink: all
	nxlink $(BUILD)/$(TARGET).nro
