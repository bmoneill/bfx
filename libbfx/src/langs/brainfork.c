#include "brainfork.h"

#include "bfx.h"
#include "brainfuck.h"
#include "util.h"

#include <string.h>

static BFX_Error (*bfx_brainfork_ops[128])(BFX*, BFX_FileIndex*) = {
    [']'] = bfx_op_brainfuck_loop_end, ['['] = bfx_op_brainfuck_loop_start,
    ['+'] = bfx_op_brainfuck_inc_t,    ['-'] = bfx_op_brainfuck_dec_t,
    ['>'] = bfx_op_brainfuck_inc_tp,   ['<'] = bfx_op_brainfuck_dec_tp,
    [','] = bfx_op_brainfuck_getchar,  ['.'] = bfx_op_brainfuck_putchar,
    ['Y'] = bfx_op_brainfork_fork,
};

/**
 * @brief Initialize the Brainfork interpreter
 * @param bfx Pointer to the already-allocated interpreter struct
 */
BFX_Error bfx_brainfork_init(BFX* bfx) {
    if (!bfx->lang_data) {
        BFX_BrainforkData* data = calloc(1, sizeof(BFX_BrainforkData));
        if (!data || pthread_mutex_init(&data->lock, NULL)) {
            BFX_ERROR("Cannot initialize thread data.");
            free(data);
            return BFX_OUT_OF_MEMORY_ERROR;
        }
        bfx->lang_data = data;
    }
    return bfx_build_loops(bfx);
}

/**
 * @brief Run the Brainfork interpreter
 *
 * This function runs the program and then joins every thread it forked,
 * including threads forked by other child threads.
 *
 * @param bfx Pointer to the interpreter struct
 * @return The error code of the parent thread, or else of the first child thread to fail
 */
BFX_Error bfx_brainfork_run(BFX* bfx) {
    BFX_Error          ret  = bfx_parse_ops(bfx, bfx_brainfork_ops);

    BFX_BrainforkData* data = bfx->lang_data;

    // Children may fork while they are being joined, so the count is re-read under the lock
    pthread_mutex_lock(&data->lock);
    for (size_t i = 0; i < data->thread_count; i++) {
        pthread_t thread = data->threads[i];
        pthread_mutex_unlock(&data->lock);
        pthread_join(thread, NULL);
        pthread_mutex_lock(&data->lock);
    }

    if (!ret) {
        ret = data->error;
    }

    // Reset the bookkeeping so the next run (e.g. the next REPL line) starts fresh
    data->thread_count = 0;
    data->error        = BFX_SUCCESS;
    pthread_mutex_unlock(&data->lock);
    return ret;
}

/**
 * @brief Run the Brainfork interpreter in a child thread
 * @param arg Pointer to the interpreter struct
 */
void* bfx_brainfork_run_child(void* arg) {
    BFX*      bfx = (BFX*) arg;
    BFX_Error ret = bfx_parse_ops(bfx, bfx_brainfork_ops);
    if (ret) {
        BFX_BrainforkData* data = bfx->lang_data;
        pthread_mutex_lock(&data->lock);
        if (!data->error) {
            data->error = ret;
        }
        pthread_mutex_unlock(&data->lock);
    }
    free(bfx->tape);
    free(bfx);
    return NULL;
}

/**
 * @brief Release the Brainfork language data
 * @param bfx Pointer to the interpreter struct
 */
void bfx_brainfork_free(BFX* bfx) {
    BFX_BrainforkData* data = bfx->lang_data;
    if (data) {
        pthread_mutex_destroy(&data->lock);
        free(data);
        bfx->lang_data = NULL;
    }
}

/**
 * @brief Fork (brainfork)
 */
BFX_Error bfx_op_brainfork_fork(BFX* bfx, BFX_FileIndex* index) {
    BFX_BrainforkData* data     = bfx->lang_data;
    BFX*               childBFX = malloc(sizeof(BFX));
    uint8_t*           tape     = malloc(bfx->tape_size);
    if (!childBFX || !tape) {
        free(childBFX);
        free(tape);
        return BFX_OUT_OF_MEMORY_ERROR;
    }

    memcpy(childBFX, bfx, sizeof(BFX));
    childBFX->tape = tape;
    memcpy(childBFX->tape, bfx->tape, bfx->tape_size);

    bfx->tape[bfx->tp] = 0;
    bfx_op_brainfuck_inc_tp(childBFX, index);
    childBFX->tape[childBFX->tp] = 1;
    childBFX->ip++;

    BFX_Error ret = BFX_SUCCESS;
    pthread_mutex_lock(&data->lock);
    if (data->thread_count >= BFX_MAX_THREADS) {
        BFX_ERROR("Maximum thread count reached");
        ret = BFX_OUT_OF_MEMORY_ERROR;
    } else if (pthread_create(&data->threads[data->thread_count],
                              NULL,
                              bfx_brainfork_run_child,
                              childBFX)) {
        BFX_ERROR("Cannot create thread.");
        ret = BFX_RUNTIME_ERROR;
    } else {
        data->thread_count++;
    }
    pthread_mutex_unlock(&data->lock);

    if (ret) {
        free(tape);
        free(childBFX);
    }
    return ret;
}
