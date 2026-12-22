# OpenToonz GDExtension for Godot 4 (standalone, not in the main build).
#
#   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
#   cmake --build build
# godot-cpp 4.2 is fetched automatically unless ./godot-cpp exists or
# GODOT_CPP_DIR points to a checkout. Output goes to
# ../addons/opentoonz/bin/ with the name opentoonz.gdextension expects.
# SConstruct in this folder is the equivalent SCons build.

cmake_minimum_required(VERSION 3.16)
project(opentoonz_gdextension CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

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

add_library(opentoonz SHARED
  src/register_types.cpp
  src/xsheet_data.cpp
  src/opentoonz_xsheet.cpp
  src/opentoonz_player.cpp
  src/opentoonz_canvas.cpp
)
target_include_directories(opentoonz PRIVATE src)
target_link_libraries(opentoonz PRIVATE godot::cpp)

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
  set(OT_TARGET "template_debug")
else()
  set(OT_TARGET "template_release")
endif()
if(WIN32)
  set(OT_PLATFORM "windows")
  set(OT_ARCH "x86_64")
elseif(APPLE)
  set(OT_PLATFORM "macos")
  if(CMAKE_OSX_ARCHITECTURES MATCHES ";")
    set(OT_ARCH "universal")
  elseif(CMAKE_OSX_ARCHITECTURES)
    set(OT_ARCH "${CMAKE_OSX_ARCHITECTURES}")
  else()
    set(OT_ARCH "universal")
  endif()
else()
  set(OT_PLATFORM "linux")
  set(OT_ARCH "x86_64")
endif()
set(OT_BIN "${CMAKE_CURRENT_SOURCE_DIR}/../addons/opentoonz/bin")
set_target_properties(opentoonz PROPERTIES
  PREFIX "lib"
  OUTPUT_NAME "opentoonz.${OT_PLATFORM}.${OT_TARGET}.${OT_ARCH}"
  LIBRARY_OUTPUT_DIRECTORY "${OT_BIN}"
  RUNTIME_OUTPUT_DIRECTORY "${OT_BIN}"
  ARCHIVE_OUTPUT_DIRECTORY "${OT_BIN}"
)
foreach(config Debug Release RelWithDebInfo MinSizeRel)
  string(TOUPPER "${config}" config_upper)
  set_target_properties(opentoonz PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY_${config_upper} "${OT_BIN}"
    RUNTIME_OUTPUT_DIRECTORY_${config_upper} "${OT_BIN}"
    ARCHIVE_OUTPUT_DIRECTORY_${config_upper} "${OT_BIN}"
  )
endforeach()
