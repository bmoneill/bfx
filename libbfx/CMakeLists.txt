project("libbfx" C)

set(LIBRARY_NAME "bfx")
set(LIBRARY_VERSION_MAJOR 0)
set(LIBRARY_VERSION_STRING 0.0)

# C standard
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -std=c99 -pedantic -D_DEFAULT_SOURCE -D_BSD_SOURCE -D_XOPEN_SOURCE=700 -D_FILE_OFFSET_BITS=64")

# Optimization. -ffast-math is left out so that Grin programs behave the same
# whether they are interpreted or compiled.
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O3")

# Warnings
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wall -Wextra -Wpedantic -Werror")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wno-unused-parameter -Wno-unused-function -Wno-unused-variable -Wno-missing-field-initializers")

include(GNUInstallDirs)

set(LIBRARY_BASE_PATH "./src")

INCLUDE_DIRECTORIES (
 "${LIBRARY_BASE_PATH}"
)

set(LIBRARY_PUBLIC_SRC
 "${LIBRARY_BASE_PATH}/bfx.c"
 "${LIBRARY_BASE_PATH}/compile.c"
 "${LIBRARY_BASE_PATH}/interpret.c"
)
set(LIBRARY_PUBLIC_SRC ${LIBRARY_PUBLIC_SRC}
 "${LIBRARY_BASE_PATH}/langs/brainfork.c"
 "${LIBRARY_BASE_PATH}/langs/brainfuck.c"
 "${LIBRARY_BASE_PATH}/langs/grin.c"
 "${LIBRARY_BASE_PATH}/langs/pbrain.c"
 "${LIBRARY_BASE_PATH}/langs/util.c"
 "${LIBRARY_BASE_PATH}/langs/weave.c"
)

set(LIBRARY_PUBLIC_HEADERS
 "${LIBRARY_BASE_PATH}/bfx.h"
 "${LIBRARY_BASE_PATH}/compile.h"
 "${LIBRARY_BASE_PATH}/interpret.h"
 "${LIBRARY_BASE_PATH}/langs/brainfork.h"
 "${LIBRARY_BASE_PATH}/langs/brainfuck.h"
 "${LIBRARY_BASE_PATH}/langs/grin.h"
 "${LIBRARY_BASE_PATH}/langs/pbrain.h"
 "${LIBRARY_BASE_PATH}/langs/util.h"
 "${LIBRARY_BASE_PATH}/langs/weave.h"
)

add_library (
 ${LIBRARY_NAME} SHARED ${LIBRARY_PUBLIC_SRC}
)

add_library(${LIBRARY_NAME}_static STATIC ${LIBRARY_PUBLIC_SRC})

target_link_libraries(${LIBRARY_NAME} PRIVATE m)

target_link_libraries(${LIBRARY_NAME}_static PRIVATE m)

set_target_properties(
 ${LIBRARY_NAME} PROPERTIES
 VERSION		${LIBRARY_VERSION_STRING}
 SOVERSION	    ${LIBRARY_VERSION_MAJOR}
)

set_target_properties(
 ${LIBRARY_NAME}_static PROPERTIES
 VERSION		${LIBRARY_VERSION_STRING}
 SOVERSION	    ${LIBRARY_VERSION_MAJOR}
)


# Compiler definitions
ADD_DEFINITIONS("-g")
if(TEST)
    # Copy of the library with coverage and sanitizer flags, only used by the tests
    add_library(${LIBRARY_NAME}_instrumented STATIC ${LIBRARY_PUBLIC_SRC})
    target_link_libraries(${LIBRARY_NAME}_instrumented PUBLIC m bfx_instrumentation)
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -DTEST")
endif()

# Library installation directives
INSTALL (
 TARGETS ${LIBRARY_NAME}
 LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
 ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
 RUNTIME DESTINATION bin
)
set_target_properties(${LIBRARY_NAME}_static PROPERTIES OUTPUT_NAME ${LIBRARY_NAME})
INSTALL (
 TARGETS ${LIBRARY_NAME}_static
 ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

foreach(header IN LISTS LIBRARY_PUBLIC_HEADERS)
    get_filename_component(header_name ${header} NAME)
    install(FILES ${header} DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/bfx RENAME ${header_name})
endforeach()

# pkg-config file. The prefix is relative to the .pc file, so that it stays
# correct with cmake --install --prefix.
file(RELATIVE_PATH BFX_PC_PREFIX
    "${CMAKE_INSTALL_FULL_LIBDIR}/pkgconfig"
    "${CMAKE_INSTALL_PREFIX}")
string(REGEX REPLACE "/$" "" BFX_PC_PREFIX "${BFX_PC_PREFIX}")
cmake_path(APPEND BFX_PC_LIBDIR "\${prefix}" "${CMAKE_INSTALL_LIBDIR}")
cmake_path(APPEND BFX_PC_INCLUDEDIR "\${prefix}" "${CMAKE_INSTALL_INCLUDEDIR}")
configure_file(libbfx.pc.in libbfx.pc @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/libbfx.pc DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
