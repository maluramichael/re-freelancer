# The version of a build: the given value, else the tag of HEAD without "v", else dev-<commit>, else 0.0.0.
# -DFREELANCER_VERSION=x.y.z wins (release, CI). "+" marks uncommitted changes. From git alone: cmake -P cmake/Version.cmake
# Taken at configure time, so the build scripts have to configure on every run.
# Template: re-playbook/templates/cmake/Version.cmake.

# Sets <out> from git, for the repo above the folder of this file.
function(re_git_version out)
  set(version "0.0.0")
  get_filename_component(root "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/.." ABSOLUTE)
  find_package(Git QUIET)
  if(Git_FOUND AND EXISTS "${root}/.git")
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${root}" rev-parse HEAD
      RESULT_VARIABLE failed OUTPUT_VARIABLE commit OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${root}" describe --tags --exact-match --match "v*"
      OUTPUT_VARIABLE tag OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    # Only what goes into the programs: a log file or a changed document does not make another game.
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${root}" status --porcelain --
      CMakeLists.txt cmake app engine launcher pilot setup
      OUTPUT_VARIABLE changes ERROR_QUIET)
    if(NOT failed)
      string(SUBSTRING "${commit}" 0 7 commit)
      set(version "dev-${commit}")
      if(tag)
        string(SUBSTRING "${tag}" 1 -1 version)
      endif()
      if(changes)
        string(APPEND version "+")
      endif()
    endif()
  endif()
  set(${out} "${version}" PARENT_SCOPE)
endfunction()

# re_version(<game>): <GAME>_VERSION for the caller and ${CMAKE_BINARY_DIR}/generated/<game>_version.h with the define.
function(re_version name)
  string(TOUPPER "${name}" upper)
  set(${upper}_VERSION "" CACHE STRING "Version of the game, empty: from git")
  set(version "${${upper}_VERSION}")
  # 0.1.0-dev: the old default, still in the cache of older build folders.
  if(version STREQUAL "" OR version STREQUAL "0.1.0-dev")
    re_git_version(version)
  endif()
  # A header and no compile definition: a new commit or the first uncommitted change then rebuilds only the files that
  # show the version, not all of their targets (106 files for a one-line change before).
  file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/generated/${name}_version.h"
    CONTENT "#pragma once\n#define ${upper}_VERSION \"@version@\"\n" @ONLY)
  include_directories("${CMAKE_BINARY_DIR}/generated")
  set(${upper}_VERSION "${version}" PARENT_SCOPE)
endfunction()

if(CMAKE_SCRIPT_MODE_FILE STREQUAL CMAKE_CURRENT_LIST_FILE)
  re_git_version(version)
  execute_process(COMMAND "${CMAKE_COMMAND}" -E echo "${version}")
endif()
