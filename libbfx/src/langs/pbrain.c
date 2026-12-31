/**
 * @file langs/pbrain.c
 *
 * This file contains the implementation of the P-Brain interpreter.
 */

#include "pbrain.h"

#include "bfx.h"
#include "brainfuck.h"
#include "util.h"

/**
 * @brief Initialize the P-Brain interpreter
 *
 * @param bfx Pointer to the already-allocated interpreter struct
 */
BFX_Error bfx_pbrain_init(BFX* bfx) {
    if (!bfx->lang_data) {
        bfx->lang_data = calloc(1, sizeof(BFX_PBrainData));
        if (!bfx->lang_data) {
            BFX_ERROR("Cannot allocate memory for procedure data.");
            return BFX_OUT_OF_MEMORY_ERROR;
        }
    }
    return bfx_build_loops(bfx);
}

/**
 * @brief Run the P-Brain interpreter
 *
 * This function initializes and runs the P-Brain interpreter.
 * Procedure definitions are kept until bfx_pbrain_free() is called.
 *
 * @param bfx Pointer to the interpreter struct
 */
BFX_Error bfx_pbrain_run(BFX* bfx) {
    BFX_Error (*ops[128])(BFX*, BFX_FileIndex*) = {
        [']'] = bfx_op_brainfuck_loop_end,
        ['['] = bfx_op_brainfuck_loop_start,
        ['+'] = bfx_op_brainfuck_inc_t,
        ['-'] = bfx_op_brainfuck_dec_t,
        ['>'] = bfx_op_brainfuck_inc_tp,
        ['<'] = bfx_op_brainfuck_dec_tp,
        [','] = bfx_op_brainfuck_getchar,
        ['.'] = bfx_op_brainfuck_putchar,
        ['('] = bfx_op_pbrain_start_procedure,
        [':'] = bfx_op_pbrain_call,
        [')'] = bfx_op_pbrain_ret,
    };

    int ret = bfx_parse_ops(bfx, ops);

    // Calls do not carry over to the next run
    BFX_PBrainData* data = (BFX_PBrainData*) bfx->lang_data;
    data->stack_top      = 0;

    return ret;
}

/**
 * @brief Release the P-Brain language data
 *
 * @param bfx Pointer to the interpreter struct
 */
void bfx_pbrain_free(BFX* bfx) {
    free(bfx->lang_data);
    bfx->lang_data = NULL;
}

/**
 * @brief Begin procedure definition (pbrain).
 *
 * Defining an identifier that already has a procedure skips over the new definition.
 *
 * @param bfx Pointer to the interpreter struct
 * @param idx Pointer to the file index struct
 */
BFX_Error bfx_op_pbrain_start_procedure(BFX* bfx, BFX_FileIndex* idx) {
    size_t          i;
    BFX_PBrainData* data = (BFX_PBrainData*) bfx->lang_data;

    for (i = bfx->ip; i < bfx->program_len && bfx->program[i] != ')'; i++) {
    }
    if (i >= bfx->program_len) {
        BFX_ERROR("Expected ')'");
        return BFX_SYNTAX_ERROR;
    }

    // As in the reference interpreter, the first definition of an identifier is kept
    uint8_t identifier = bfx->tape[bfx->tp];
    size_t  n;
    for (n = 0; n < data->procedures_len; n++) {
        if (data->procedures[n].identifier == identifier) {
            break;
        }
    }

    if (n == data->procedures_len) {
        if (data->procedures_len >= BFX_PBRAIN_MAX_PROCEDURES) {
            BFX_ERROR("Too many procedures.");
            return BFX_STACK_OVERFLOW_ERROR;
        }
        data->procedures[n].identifier = identifier;
        data->procedures[n].start_idx  = bfx->ip;
        data->procedures[n].end_idx    = i;
        data->procedures_len++;
    }

    bfx->ip = i;
    return BFX_SUCCESS;
}

/**
 * @brief Call a procedure by its identifier (pbrain).
 */
BFX_Error bfx_op_pbrain_call(BFX* bfx, BFX_FileIndex* index) {
    BFX_PBrainData* data = (BFX_PBrainData*) bfx->lang_data;
    for (size_t i = 0; i < data->procedures_len; i++) {
        if (data->procedures[i].identifier == bfx->tape[bfx->tp]) {
            if (data->stack_top >= BFX_PBRAIN_STACK_SIZE) {
                BFX_ERROR("Stack overflow.");
                return BFX_STACK_OVERFLOW_ERROR;
            }
            data->stack[data->stack_top++] = bfx->ip;
            bfx->ip                        = data->procedures[i].start_idx;
            return BFX_SUCCESS;
        }
    }
    BFX_ERROR("Procedure not found.");
    return BFX_RUNTIME_ERROR;
}

/**
 * @brief Return from a procedure (pbrain).
 */
BFX_Error bfx_op_pbrain_ret(BFX* bfx, BFX_FileIndex* index) {
    BFX_PBrainData* data = (BFX_PBrainData*) bfx->lang_data;
    if (data->stack_top > 0) {
        bfx->ip = data->stack[--data->stack_top];
        return BFX_SUCCESS;
    }
    BFX_ERROR("Stack underflow.");
    return BFX_STACK_UNDERFLOW_ERROR;
}
