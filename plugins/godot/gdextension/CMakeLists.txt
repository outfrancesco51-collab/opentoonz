# OpenToonz GDExtension for Godot 4 (initial, standalone).
#
# This is intentionally NOT connected to the main OpenToonz CMake build.
# It builds only the two minimal native node classes in src/ against
# godot-cpp; it does not link tnzcore or any OpenToonz library yet.
#
# Usage (from this folder):
#   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
#   cmake --build build
# godot-cpp is fetched automatically (branch 4.2) unless a checkout
# already exists at ./godot-cpp or GODOT_CPP_DIR points to one.
# The library is written to ../bin/ with the file name expected by
# opentoonz.gdextension for the current platform/target.

cmake_minimum_required(VERSION 3.16)
project(opentoonz_gdextension CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# --- godot-cpp -------------------------------------------------------------
if(DEFINED ENV{GODOT_CPP_DIR} AND EXISTS "$ENV{GODOT_CPP_DIR}/CMakeLists.txt")
  add_subdirectory("$ENV{GODOT_CPP_DIR}" godot-cpp-build)
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/godot-cpp/CMakeLists.txt")
  add_subdirectory(godot-cpp)
else()
  include(FetchContent)
  FetchContent_Declare(godot-cpp
    GIT_REPOSITORY https://github.com/godotengine/godot-cpp.git
    GIT_TAG 4.2)
  FetchContent_MakeAvailable(godot-cpp)
endif()

# --- library ---------------------------------------------------------------
add_library(opentoonz SHARED
  src/register_types.cpp
  src/opentoonz_player.cpp
  src/opentoonz_canvas.cpp
)
target_include_directories(opentoonz PRIVATE src)
target_link_libraries(opentoonz PRIVATE godot::cpp)

# Name the output exactly as opentoonz.gdextension expects.
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
  set(OT_TARGET "template_debug")
else()
  set(OT_TARGET "template_release")
endif()
if(WIN32)
  set(OT_PLATFORM "windows")
elseif(APPLE)
  set(OT_PLATFORM "macos")
else()
  set(OT_PLATFORM "linux")
endif()
set_target_properties(opentoonz PROPERTIES
  OUTPUT_NAME "opentoonz.${OT_PLATFORM}.${OT_TARGET}.x86_64"
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../bin"
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../bin"
  ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../bin"
)
foreach(config Debug Release RelWithDebInfo MinSizeRel)
  string(TOUPPER "${config}" config_upper)
  set_target_properties(opentoonz PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY_${config_upper} "${CMAKE_CURRENT_SOURCE_DIR}/../bin"
    RUNTIME_OUTPUT_DIRECTORY_${config_upper} "${CMAKE_CURRENT_SOURCE_DIR}/../bin"
    ARCHIVE_OUTPUT_DIRECTORY_${config_upper} "${CMAKE_CURRENT_SOURCE_DIR}/../bin"
  )
endforeach()
