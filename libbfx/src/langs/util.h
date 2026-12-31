/**
 * @file langs/util.h
 * @brief Language-independent utility function definitions.
 */
#ifndef BFX_LANGS_UTIL_H
#define BFX_LANGS_UTIL_H

#include "bfx.h"

#ifndef BFX_MAX_THREADS
/**
 * @brief Maximum number of threads running at once in multithreaded languages.
 */
#define BFX_MAX_THREADS 128
#endif

BFX_Error bfx_build_loops(BFX*);
BFX_Error bfx_parse_ops(BFX*, BFX_Error (*[128])(BFX*, BFX_FileIndex*));

/**
 * @brief Finds the loop with a bracket at the instruction pointer.
 *
 * Inline because it runs on every jump.
 *
 * @param bfx The BFX instance, after bfx_build_loops().
 * @return The loop, or NULL if there is no matched bracket at the instruction pointer.
 */
static inline const BFX_Block* bfx_find_loop(const BFX* bfx) {
    if (!bfx->jumps || (size_t) bfx->ip >= bfx->jumps_len) {
        return NULL;
    }
    int loop = bfx->jumps[bfx->ip];
    return loop < 0 || (size_t) loop >= bfx->loops_len ? NULL : &bfx->loops[loop];
}

#endif
