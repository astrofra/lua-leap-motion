cmake_minimum_required(VERSION 3.22)
project(lua-leap-motion VERSION 0.1.0 LANGUAGES CXX)

if(WIN32 AND NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "The Windows LeapC SDK requires a 64-bit build")
endif()

if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
  set(CMAKE_INSTALL_PREFIX "${PROJECT_SOURCE_DIR}/installs" CACHE PATH "Install directory" FORCE)
endif()

find_package(Threads REQUIRED)
find_package(LeapSDK 6 CONFIG REQUIRED HINTS
  "$ENV{LEAPSDK_INSTALL_LOCATION}" "$ENV{ProgramFiles}/Ultraleap/LeapSDK"
  "/Applications/Ultraleap Hand Tracking.app/Contents/LeapSDK")

add_library(leap_core STATIC src/types.cpp src/tracker.cpp src/convert.cpp)
set_target_properties(leap_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(leap_core PUBLIC include)
target_compile_features(leap_core PUBLIC cxx_std_17)
target_link_libraries(leap_core PRIVATE Threads::Threads LeapSDK::LeapC)
if(MSVC)
  target_compile_options(leap_core PRIVATE /W4 /utf-8)
endif()

add_executable(leap_probe examples/probe.cpp)
target_link_libraries(leap_probe PRIVATE leap_core)

if(WIN32)
  # For local builds only. The installed module uses the user's SDK.
  add_custom_command(TARGET leap_probe POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:LeapSDK::LeapC>" "$<TARGET_FILE_DIR:leap_probe>"
    VERBATIM)
endif()

install(TARGETS leap_probe RUNTIME DESTINATION . LIBRARY DESTINATION .)
install(FILES README.md LICENSE DESTINATION .)

option(LEAP_BUILD_LUA "Build the Lua 5.4 module" ON)
if(NOT LEAP_BUILD_LUA)
  return()
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_package(Lua 5.4 EXACT REQUIRED)
set(FABGEN_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../FABGen" CACHE PATH "Directory containing FABGen bind.py")
if(NOT EXISTS "${FABGEN_ROOT}/bind.py")
  message(FATAL_ERROR "Set FABGEN_ROOT to the FABGen checkout containing bind.py")
endif()

set(generated "${CMAKE_CURRENT_BINARY_DIR}/generated")
add_custom_command(
  OUTPUT "${generated}/bind_Lua.cpp" "${generated}/bind_Lua.h" "${generated}/fabgen.h"
  COMMAND Python3::Interpreter -B "${FABGEN_ROOT}/bind.py"
          "${CMAKE_CURRENT_SOURCE_DIR}/binding/bind_leap.py" --lua --out "${generated}" --prefix lua_leap
  DEPENDS binding/bind_leap.py "${FABGEN_ROOT}/bind.py" "${FABGEN_ROOT}/gen.py"
          "${FABGEN_ROOT}/lang/lua.py" "${FABGEN_ROOT}/lib/lua/std.py"
  VERBATIM)

add_library(leap MODULE "${generated}/bind_Lua.cpp")
set_target_properties(leap PROPERTIES PREFIX "")
target_include_directories(leap PRIVATE "${LUA_INCLUDE_DIR}")
target_link_libraries(leap PRIVATE leap_core ${LUA_LIBRARIES})
install(TARGETS leap LIBRARY DESTINATION .)
install(DIRECTORY examples/ DESTINATION examples FILES_MATCHING PATTERN "*.lua")
