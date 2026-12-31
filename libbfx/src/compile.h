/**
 * @file compile.h
 *
 * This file contains the public definitions for the Brainfuck-like language compiler.
 */

#ifndef BFX_COMPILE_H
#define BFX_COMPILE_H

#include "bfx.h"

#ifndef BFX_DEFAULT_COMPILER
/**
 * @brief Default compiler to use when compiling generated C code.
 */
#define BFX_DEFAULT_COMPILER "gcc"
#endif

#ifndef BFX_DEFAULT_COMPILE_FLAGS
/**
 * @brief Default compile flags to use when compiling generated C code.
 *
 * macOS does not support fully static binaries, so -static is left out there. -ffast-math is not
 * used, since it changes how floating point values compare (Grin).
 */
#ifdef __APPLE__
#define BFX_DEFAULT_COMPILE_FLAGS "-O3"
#else
#define BFX_DEFAULT_COMPILE_FLAGS "-O3 -s -static"
#endif
#endif

#ifndef BFX_COMPILER_LDFLAGS
/**
 * @brief Default linker flags to use when compiling generated C code.
 *
 * libbfx is linked statically so that compiled programs run without it. On macOS -lbfx is replaced
 * by the path of libbfx.a.
 */
#ifdef __APPLE__
#define BFX_COMPILER_LDFLAGS "-lbfx -lm -lpthread"
#else
#define BFX_COMPILER_LDFLAGS "-l:libbfx.a -lm -lpthread"
#endif
#endif

#ifndef BFX_COMPILE_HEAD
/**
 * @brief Head of the compiled program
 */
#define BFX_COMPILE_HEAD "#include <bfx/interpret.h>\nint main(void) {BFX bfx = {0};"
#endif

#ifndef BFX_TMP_FILE_TEMPLATE
/**
 * @brief Name template for the temporary file used for compilation, created in $TMPDIR or /tmp
 *
 * Not used on Windows, where the file is created in %TEMP%.
 */
#define BFX_TMP_FILE_TEMPLATE "bfx-XXXXXX.c"
#endif

BFX_Error bfx_compile(const char*, const char*, BFX*);

#endif
