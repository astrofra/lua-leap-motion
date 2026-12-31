cmake_minimum_required(VERSION 3.22)
project(lua-leap-motion VERSION 0.9.0 LANGUAGES CXX)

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

if(APPLE)
  # Installed binaries still need the SDK's @rpath/libLeapC.6.dylib.
  list(APPEND CMAKE_INSTALL_RPATH "$<TARGET_FILE_DIR:LeapSDK::LeapC>")
endif()

set(core_sources src/types.cpp src/tracker.cpp src/convert.cpp)
add_library(leap_core STATIC ${core_sources})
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
  add_custom_target(leap_runtime
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:leap_probe>"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:LeapSDK::LeapC>" "$<TARGET_FILE_DIR:leap_probe>"
    VERBATIM)
  add_dependencies(leap_probe leap_runtime)
endif()

install(TARGETS leap_probe RUNTIME DESTINATION . LIBRARY DESTINATION .)
install(FILES README.md CHANGELOG.md LICENSE VALIDATION.md DESTINATION .)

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

add_library(leap_binding OBJECT "${generated}/bind_Lua.cpp")
set_target_properties(leap_binding PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(leap_binding PRIVATE include "${LUA_INCLUDE_DIR}")
target_compile_features(leap_binding PRIVATE cxx_std_17)

add_library(leap MODULE $<TARGET_OBJECTS:leap_binding>)
set_target_properties(leap PROPERTIES PREFIX "")
target_link_libraries(leap PRIVATE leap_core)
if(APPLE)
  # Resolve Lua symbols from the host, which may ship its own Lua 5.4 runtime.
  target_link_options(leap PRIVATE "LINKER:-undefined,dynamic_lookup")
else()
  target_link_libraries(leap PRIVATE ${LUA_LIBRARIES})
endif()
install(TARGETS leap LIBRARY DESTINATION .)
install(DIRECTORY examples/ DESTINATION examples FILES_MATCHING PATTERN "*.lua")
if(APPLE)
  install(PROGRAMS demo.command DESTINATION .)
endif()

include(CTest)
if(WIN32)
  add_dependencies(leap leap_runtime)
  install(FILES demo.cmd DESTINATION .)
  option(LEAP_INSTALL_LUA_RUNTIME "Include the local Lua 5.4 interpreter and DLL in installs" OFF)
endif()

if(BUILD_TESTING OR LEAP_INSTALL_LUA_RUNTIME)
  find_program(LUA_EXECUTABLE NAMES lua54 lua5.4 lua HINTS "${LUA_INCLUDE_DIR}" REQUIRED)
  get_filename_component(lua_dir "${LUA_EXECUTABLE}" DIRECTORY)
endif()
if(LEAP_INSTALL_LUA_RUNTIME)
  install(PROGRAMS "${LUA_EXECUTABLE}" DESTINATION . RENAME lua.exe)
  install(FILES "${lua_dir}/lua54.dll" DESTINATION .)
  # The matching Lua header contains the copyright and permission notice.
  install(FILES "${LUA_INCLUDE_DIR}/lua.h" DESTINATION licenses)
endif()

if(BUILD_TESTING)
  add_test(NAME loader COMMAND "${LUA_EXECUTABLE}" -E "${CMAKE_CURRENT_SOURCE_DIR}/tests/loader.lua")
  set_tests_properties(loader PROPERTIES WORKING_DIRECTORY "$<TARGET_FILE_DIR:leap>" TIMEOUT 15
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:LeapSDK::LeapC>")

  # Link the same binding against scripted LeapC events. Only this test process
  # supplies its own functions, so the module never loads a substitute DLL.
  add_executable(replay tests/replay.cpp ${core_sources} $<TARGET_OBJECTS:leap_binding>)
  target_include_directories(replay PRIVATE include "${LUA_INCLUDE_DIR}"
    "$<TARGET_PROPERTY:LeapSDK::LeapC,INTERFACE_INCLUDE_DIRECTORIES>")
  target_compile_features(replay PRIVATE cxx_std_17)
  target_compile_definitions(replay PRIVATE LEAP_EXPORT=)
  target_link_libraries(replay PRIVATE Threads::Threads ${LUA_LIBRARIES})
  add_test(NAME replay COMMAND replay "${CMAKE_CURRENT_SOURCE_DIR}/tests/replay.lua")
  set_tests_properties(replay PROPERTIES TIMEOUT 15
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${lua_dir}")

  option(LEAP_TEST_LIVE "Require current tracking frames from a connected device" OFF)
  if(LEAP_TEST_LIVE)
    add_test(NAME live COMMAND "${LUA_EXECUTABLE}" -E "${CMAKE_CURRENT_SOURCE_DIR}/examples/hands.lua" 5)
    set_tests_properties(live PROPERTIES WORKING_DIRECTORY "$<TARGET_FILE_DIR:leap>" TIMEOUT 15
      ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:LeapSDK::LeapC>")
  endif()
endif()
