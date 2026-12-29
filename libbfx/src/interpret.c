/**
 * @file interpret.c
 *
 * This file contains the implementation of the Brainfuck-like language interpreter.
 */

#include "interpret.h"
#include "bfx.h"
#include "langs/brainfork.h"
#include "langs/brainfuck.h"
#include "langs/grin.h"
#include "langs/pbrain.h"
#include "langs/weave.h"

#define BFX_LANG(s)                                                                                \
    case BFX_LANG_##s:                                                                             \
        ret = bfx_##s##_init(bfx);                                                                 \
        if (ret) {                                                                                 \
            return ret;                                                                            \
        }                                                                                          \
        return bfx_##s##_run(bfx);

BFX_Error bfx_interpret(BFX* bfx) {
    int ret;

    // Flags passed in lang_data (e.g. precision) are only understood by Grin
    if (bfx->lang != BFX_LANG_grin && bfx->flags & BFX_FLAG_LANG_DATA_FLAGS) {
        bfx_interpret_free(bfx);
    }

    switch (bfx->lang) {
        BFX_LANG(brainfuck)
        BFX_LANG(brainfork)
        BFX_LANG(grin)
        BFX_LANG(pbrain)
        BFX_LANG(weave)
    case BFX_LANG_UNKNOWN:
        BFX_ERROR("Unknown language");
        return BFX_RUNTIME_ERROR;
    }

    return BFX_RUNTIME_ERROR;
}

/**
 * @brief Releases the language-specific data of the BFX instance.
 *
 * Handles both the data each interpreter allocates in lang_data and the flags
 * passed in by the caller (BFX_FLAG_LANG_DATA_FLAGS). lang_data is set to NULL.
 *
 * @param bfx Pointer to the BFX instance.
 */
void bfx_interpret_free(BFX* bfx) {
    if (bfx->flags & BFX_FLAG_LANG_DATA_FLAGS) {
        free(bfx->lang_data);
        bfx->lang_data = NULL;
        bfx->flags &= ~BFX_FLAG_LANG_DATA_FLAGS;
        return;
    }

    switch (bfx->lang) {
    case BFX_LANG_brainfork:
        bfx_brainfork_free(bfx);
        break;
    case BFX_LANG_grin:
        bfx_grin_free(bfx);
        break;
    case BFX_LANG_pbrain:
        bfx_pbrain_free(bfx);
        break;
    case BFX_LANG_weave:
        bfx_weave_free(bfx);
        break;
    case BFX_LANG_brainfuck:
    case BFX_LANG_UNKNOWN:
        break;
    }
}
