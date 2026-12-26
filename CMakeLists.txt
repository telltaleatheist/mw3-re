cmake_minimum_required(VERSION 3.20)
project(battletech_launcher LANGUAGES C CXX)
if(WIN32)
  enable_language(RC)  # the version resource and icon (the kit's launcher/package.cmake)
endif()

# The BattleTech launcher on its own (docs/launcher-split.md, c2): no game code. Each game is its own program from
# its own repo, asked through the setup kit's contract (extern/re-kit); the launcher fetches and starts them.

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# A build for players (the kit's package scripts): no path of this machine in the program.
option(LAUNCHER_PACKAGE "Build the launcher for players: its art beside it, no development paths" OFF)

if(MSVC)
  add_compile_options(/W4 "$<$<COMPILE_LANGUAGE:CXX>:/EHsc>")
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# The setup kit's archive reader takes libarchive (with zlib and liblzma) when found: the release's are static, from
# the deps scripts (deps/archive); a development Mac may use Homebrew's (brew install libarchive).
find_path(LIBARCHIVE_INCLUDE archive.h
          HINTS "${CMAKE_SOURCE_DIR}/deps/archive/include" /opt/homebrew/opt/libarchive/include /usr/local/opt/libarchive/include)
find_library(LIBARCHIVE_LIB NAMES archive archive_static
             HINTS "${CMAKE_SOURCE_DIR}/deps/archive/lib" /opt/homebrew/opt/libarchive/lib /usr/local/opt/libarchive/lib)
if(LIBARCHIVE_INCLUDE AND LIBARCHIVE_LIB)
  message(STATUS "libarchive: ${LIBARCHIVE_LIB}")
else()
  set(LIBARCHIVE_INCLUDE "")
  set(LIBARCHIVE_LIB "")
  message(STATUS "libarchive not found: the kit reads folders, drives, .iso and .cue only")
endif()
# The shared setup kit (extern/re-kit, a submodule; DESIGN.md there): the contract, the child runner, the
# pickers, the data folder, hashes and archives.
set(REKIT_LIBARCHIVE_INCLUDE "${LIBARCHIVE_INCLUDE}" CACHE PATH "" FORCE)
set(REKIT_LIBARCHIVE_LIB "${LIBARCHIVE_LIB}" CACHE FILEPATH "" FORCE)
if(NOT EXISTS "${CMAKE_SOURCE_DIR}/extern/re-kit/CMakeLists.txt")
  message(FATAL_ERROR "extern/re-kit is empty: run git submodule update --init")
endif()
set(REKIT_LAUNCHER ON CACHE BOOL "" FORCE)  # the launcher's code is the kit's module (rekit_launcher, BT-94)
set(REKIT_FAMILY_THEME ${CMAKE_CURRENT_SOURCE_DIR}/extern/re-kit/assets/battletech-theme.json CACHE FILEPATH "" FORCE)
add_subdirectory(extern/re-kit EXCLUDE_FROM_ALL)
if(WIN32 AND LIBARCHIVE_LIB MATCHES "\\.(a|lib)$")
  target_link_libraries(rekit PUBLIC bcrypt)  # a static libarchive's BCryptGenRandom
endif()

enable_testing()

find_package(SDL3 CONFIG REQUIRED)
# The launcher (docs/launcher.md, The two programs): the kit's launcher module with this family's catalog and sources.
set(MW3_LAUNCHER_ASSETS "")
if(NOT LAUNCHER_PACKAGE)
  set(MW3_LAUNCHER_ASSETS ASSETS_DIR "${CMAKE_SOURCE_DIR}/assets")
endif()
set(MW3_LAUNCHER_PACKAGE "")
if(LAUNCHER_PACKAGE)
  set(MW3_LAUNCHER_PACKAGE PACKAGE)
endif()
# The version --version, the update check and the packages give: git's describe on the hub's own tags (v1.5.0 onward, the
# same line as every launcher released), and the commit count. Before v1.6.1 the nearest tag behind main is v1.2.2.
rekit_launcher_version(MW3_VERSION MW3_BUILD_NUMBER ${MW3_LAUNCHER_PACKAGE})
# The family's settings (assets/launcher/family.json: names, addresses, keys, the MW3_ variables) and its built-in
# games catalog (src/upgrades/update/games.json), built in as text.
rekit_add_launcher(mw3launcher FAMILY ${CMAKE_SOURCE_DIR}/assets/launcher/family.json
                   CATALOG ${CMAKE_SOURCE_DIR}/src/upgrades/update/games.json
                   VERSION "${MW3_VERSION}" NUMBER ${MW3_BUILD_NUMBER} ${MW3_LAUNCHER_ASSETS} ${MW3_LAUNCHER_PACKAGE}
                   SOURCES ${CMAKE_SOURCE_DIR}/src/battletech_family.cpp)
find_package(SDL3_ttf CONFIG)

# The launcher's tests: stand-ins for the games only, no game files (docs/launcher-split.md, The tests that start
# mw3 beside the launcher). SDL3_ttf in the tests everywhere: launcher_narrow_spaces_widen measures a font's glyphs,
# and the font search is tested where the launcher does not use it.
if(NOT SDL3_ttf_FOUND)
  message(FATAL_ERROR "SDL3_ttf not found: the launcher's tests (and the launcher on Linux) need it (brew install sdl3_ttf)")
endif()
add_executable(launchertests
  tests/main.cpp
  tests/test_update.cpp
  tests/test_log_start.cpp
  tests/launcher/test_launcher.cpp
  tests/launcher/test_folder_swaps.cpp
  $<TARGET_OBJECTS:mw3launcher_family>)
if(NOT (UNIX AND NOT APPLE))
  target_sources(launchertests PRIVATE ${REKIT_LAUNCHER_DIR}/src/frontend/sdl/font_search.cpp)
endif()
# The kit's test keys (tests/test_keys.h, Monocypher's signer) sign the fixtures; never a real key.
target_include_directories(launchertests PRIVATE tests extern/re-kit/tests extern/re-kit/third_party)
target_link_libraries(launchertests PRIVATE rekit_launcher SDL3_ttf::SDL3_ttf rekit_test_build)  # the kit's test build: never the real /Applications (rekit/test_build.h)
target_compile_definitions(launchertests PRIVATE MW3_TEST_TMP_ROOT="${CMAKE_BINARY_DIR}"
                                                 MW3_LAUNCHER_BIN="$<TARGET_FILE:mw3launcher>"
                                                 MW3_ASSETS_FOR_TESTS="${CMAKE_SOURCE_DIR}/assets"
                                                 MW3_TEST_FIXTURES="${CMAKE_SOURCE_DIR}/tests/fixtures")
add_dependencies(launchertests mw3launcher)
# BT-136: a stand-in program (the staged program a portable copy asks --version; a program found running by its path)
add_executable(launcher_version_stub tests/launcher/version_stub.c)
add_dependencies(launchertests launcher_version_stub)
target_compile_definitions(launchertests PRIVATE MW3_VERSION_STUB="$<TARGET_FILE:launcher_version_stub>")
add_test(NAME launchertests COMMAND launchertests)
if(REKIT_WINDOW)  # the stand-in game of tests/launcher_pages/run.py
  add_executable(launcher_stand ${REKIT_LAUNCHER_DIR}/tests/app/stand.cpp)
endif()
