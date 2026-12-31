cmake_minimum_required(VERSION 3.31.6)
project("libbfx" VERSION 0.0 LANGUAGES C)
include(CTest)
include(GNUInstallDirs)

option(TEST "Build tests" OFF)
option(TOOLS "Build interpreter" ON)

# Version, with the git commit hash appended when building from a git checkout
set(BFX_VERSION_STRING "${PROJECT_VERSION}")
if(EXISTS "${PROJECT_SOURCE_DIR}/.git")
  execute_process(
      COMMAND git rev-parse --short HEAD
      WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
      OUTPUT_VARIABLE GIT_COMMIT_HASH
      OUTPUT_STRIP_TRAILING_WHITESPACE
      ERROR_QUIET
  )
  if(GIT_COMMIT_HASH)
    string(APPEND BFX_VERSION_STRING "+${GIT_COMMIT_HASH}")
  endif()
endif()
add_compile_definitions("BFX_VERSION=\"${BFX_VERSION_STRING}\"")

if(WIN32)
  add_compile_definitions("WIN32=1")
endif()

# Let installed binaries find libbfx relative to their own location
file(RELATIVE_PATH BFX_BIN_TO_LIB
    "${CMAKE_INSTALL_PREFIX}/bin"
    "${CMAKE_INSTALL_FULL_LIBDIR}")
if(NOT CMAKE_INSTALL_RPATH)
  if(APPLE)
    set(CMAKE_INSTALL_RPATH "@loader_path/${BFX_BIN_TO_LIB}")
  else()
    set(CMAKE_INSTALL_RPATH "$ORIGIN/${BFX_BIN_TO_LIB}")
  endif()
endif()

function(Enable_Sanitizers)
  include(CheckCSourceCompiles)
  set(sanitizers -fsanitize=address,undefined)
  set(CMAKE_REQUIRED_FLAGS ${sanitizers})
  set(CMAKE_REQUIRED_LINK_OPTIONS ${sanitizers})
  check_c_source_compiles("int main(void) { return 0; }" BFX_HAVE_SANITIZERS)

  # Some toolchains, such as MinGW, do not ship the sanitizer runtimes
  if(BFX_HAVE_SANITIZERS)
    target_compile_options(bfx_instrumentation INTERFACE
        ${sanitizers} -fno-sanitize-recover=all -fno-omit-frame-pointer)
    target_link_options(bfx_instrumentation INTERFACE ${sanitizers})
  else()
    message(STATUS "Sanitizers are not supported by this toolchain, testing without them")
  endif()
endfunction()

macro(Enable_Tests)
  set(TEST ON CACHE INTERNAL "")
  if(NOT WIN32)
    set(CMAKE_MODULE_PATH ${PROJECT_SOURCE_DIR}/CMakeModules)
    include(CodeCoverage)
  endif()

  # Coverage and sanitizer flags for the tests and the copy of the library they
  # link against. The libraries that get installed are not instrumented.
  add_library(bfx_instrumentation INTERFACE)
  # Atomic counters, as brainfork and weave threads run the same code. Otherwise
  # gcov can report negative counts, which gcovr rejects.
  target_compile_options(bfx_instrumentation INTERFACE --coverage -fprofile-update=atomic)
  target_link_options(bfx_instrumentation INTERFACE --coverage)
  Enable_Sanitizers()
endmacro()

function(Build_Binary)
  add_subdirectory(bfx)
  include_directories(bfx)
endfunction()

function(Build_Library)
  add_subdirectory(libbfx)
  include_directories(libbfx)
endfunction()

function(Build_Tests)
  add_subdirectory(external)
  add_subdirectory(test)
endfunction()

if(TEST)
  Enable_Tests()
endif()

Build_Library()

if(TEST)
  Build_Tests()
endif()

if(TOOLS)
  Build_Binary()
endif()
