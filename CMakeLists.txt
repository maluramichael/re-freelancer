# Own engine for Freelancer, Windows XP, macOS (Apple Silicon, native) and Linux. Build: uv run --no-project python -I
# tools/build.py (Windows), sh tools/build-mac.sh (macOS, docs/macos.md), sh tools/build-linux.sh (Linux, docs/linux.md).
# Windows: Visual Studio 2022, toolset v141_xp (C++17, Windows SDK 7.1A, XP SP3 as minimum), layout like re-gruntz.
cmake_minimum_required(VERSION 3.20)
project(freelancer LANGUAGES CXX)

# RE_CHECK: check builds of tools/check.py (Ninja, v143), see cmake/ReCheck.cmake.
if(WIN32 AND NOT RE_CHECK AND (NOT CMAKE_GENERATOR_TOOLSET STREQUAL "v141_xp" OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4))
  message(FATAL_ERROR "Configure with -A Win32 -T v141_xp only (tools/build.py)")
endif()

# Version of the setup and its Apps entry; tools/build.py --version sets it.
set(FREELANCER_VERSION "0.1.0-dev" CACHE STRING "Version number of re-freelancer")
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(WIN32)
  # Static runtime: XP has no matching VC runtime preinstalled.
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  # /W4 /WX follow below, after anvil: they apply to our own code only.
  add_compile_options(/utf-8 /EHsc /Zc:threadSafeInit- /Zc:__cplusplus)
  add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0501 WINVER=0x0501 _CRT_SECURE_NO_WARNINGS)
  include(cmake/ReCheck.cmake)
else()
  add_compile_options(-ffp-contract=off)  # same float results as MSVC x86
  if(APPLE)  # render/metal_renderer.mm, with the flags of the C++ files: tools/check.sh turns AddressSanitizer on there
    set(CMAKE_OBJCXX_FLAGS "${CMAKE_CXX_FLAGS}" CACHE STRING "Flags of Objective-C++" FORCE)
    enable_language(OBJCXX)
    set(CMAKE_OBJCXX_STANDARD 17)
    set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
    set(CMAKE_OBJCXX_EXTENSIONS OFF)
  endif()
endif()

# Shared code of the rebuilds: anvil (https://github.com/maluramichael/anvil), always on a fixed tag.
# Raise it with: uv run --no-project python -I tools/anvil_bump.py --to latest --cmd "uv run --no-project python -I tools/build.py"
include(FetchContent)
FetchContent_Declare(anvil GIT_REPOSITORY https://github.com/maluramichael/anvil.git GIT_TAG v0.12.0)
set(ANVIL_BUILD_TESTS OFF)
if(NOT WIN32)
  set(ANVIL_SDL ON)
endif()
FetchContent_MakeAvailable(anvil)

if(WIN32)
  add_compile_options(/W4 /WX)
else()
  # Fields left out of an initializer list take their defaults, as MSVC accepts at /W4.
  add_compile_options(-Wall -Wextra -Werror -Wno-missing-field-initializers)
endif()

# Errors of MSVC that clang reports only on request.
include(cmake/ReWarnings.cmake)

add_subdirectory(engine)
add_subdirectory(pilot)
add_subdirectory(app)
add_subdirectory(launcher)
add_subdirectory(tests)
if(WIN32)
  add_subdirectory(setup)
endif()
