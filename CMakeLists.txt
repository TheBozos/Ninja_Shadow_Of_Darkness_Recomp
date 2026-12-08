# Ninja: Shadow of Darkness (SLUS-00435) on BozoEngine's PS1 target.
#
# The lifted code is generated from the player's disc by tools/build_port.sh into NSOD_GEN_DIR (a scratch folder,
# never this repository), which then configures and builds this project:
#   NSOD_GEN_DIR      the lift's output (game_*.cpp, game_table.cpp, game_funcs.h, mod/mod_*.cpp, boot/boot_*.cpp)
#   BOZO_ENGINE_DIR   BozoEngine's source tree (a checkout of master); unset, the release cmake/bozo_engine.json pins,
#                     fetched into BozoEngine/ (cmake/bozo_engine_fetch.cmake)
#   NSOD_WINDOW       ON: the nsod program can run in BozoEngine's window (needs BOZO_APP: SDL3, OpenGL)
cmake_minimum_required(VERSION 3.20)
project(NinjaShadowOfDarkness VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(NSOD_GEN_DIR "" CACHE PATH "The lift's output (tools/build_port.sh)")
set(BOZO_ENGINE_DIR "" CACHE PATH "BozoEngine's source tree")
option(NSOD_WINDOW "Build the window (BozoEngine's BOZO_APP)" OFF)
if(NOT NSOD_GEN_DIR)
  message(FATAL_ERROR "Set NSOD_GEN_DIR (tools/build_port.sh does)")
endif()
if(NOT BOZO_ENGINE_DIR OR BOZO_ENGINE_DIR STREQUAL "${CMAKE_SOURCE_DIR}/BozoEngine")
  include("${CMAKE_SOURCE_DIR}/cmake/bozo_engine_fetch.cmake")
  set(BOZO_ENGINE_DIR "${bozo_engine_tree}")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/cmake/bozo_engine.json")
endif()
if(NOT EXISTS "${BOZO_ENGINE_DIR}/CMakeLists.txt")
  message(FATAL_ERROR "No BozoEngine at ${BOZO_ENGINE_DIR}")
endif()

set(BOZO_PS1 ON CACHE BOOL "" FORCE)
set(BOZO_APP ${NSOD_WINDOW} CACHE BOOL "" FORCE)
set(BOZO_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
add_subdirectory("${BOZO_ENGINE_DIR}" BozoEngine)

# The lifted code: big generated functions, compiled without warnings and with the guest's integer semantics.
file(GLOB nsod_lifted CONFIGURE_DEPENDS "${NSOD_GEN_DIR}/game_*.cpp" "${NSOD_GEN_DIR}/mod/mod_*.cpp"
     "${NSOD_GEN_DIR}/boot/boot_*.cpp")
add_library(nsod_lifted OBJECT ${nsod_lifted})
target_include_directories(nsod_lifted PRIVATE "${NSOD_GEN_DIR}" "${NSOD_GEN_DIR}/boot")
target_link_libraries(nsod_lifted PRIVATE bozo_ps1)
target_compile_options(nsod_lifted PRIVATE -O1 -g0 -w -fno-strict-aliasing -fwrapv)

add_executable(nsod port/nsod_main.cpp port/nsod_menu.cpp $<TARGET_OBJECTS:nsod_lifted>)
target_compile_options(nsod PRIVATE -Wall -Wextra)
if(NSOD_WINDOW)
  target_compile_definitions(nsod PRIVATE NSOD_WINDOW)
  target_link_libraries(nsod PRIVATE bozo_ps1_app)
else()
  target_link_libraries(nsod PRIVATE bozo_ps1)
endif()
if(WIN32)
  # The icon (docs/branding/make_logo.py: the Bozos clown as a masked ninja; no game art), the UTF-8 manifest and the
  # version information.
  enable_language(RC)
  set_source_files_properties(port/app/nsod.rc PROPERTIES OBJECT_DEPENDS
    "${CMAKE_SOURCE_DIR}/port/app/nsod.ico;${CMAKE_SOURCE_DIR}/port/app/nsod.manifest")
  target_sources(nsod PRIVATE port/app/nsod.rc)
endif()
if(MINGW)
  target_link_options(nsod PRIVATE -static -Wl,--stack,268435456)
endif()
