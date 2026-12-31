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
        if (pthread_cond_init(&data->all_finished, NULL)) {
            BFX_ERROR("Cannot initialize thread data.");
            pthread_mutex_destroy(&data->lock);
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
 * This function runs the program and then waits for every thread it forked,
 * including threads forked by other child threads.
 *
 * @param bfx Pointer to the interpreter struct
 * @return The error code of the parent thread, or else of the first child thread to fail
 */
BFX_Error bfx_brainfork_run(BFX* bfx) {
    BFX_Error          ret  = bfx_parse_ops(bfx, bfx_brainfork_ops);

    BFX_BrainforkData* data = bfx->lang_data;

    pthread_mutex_lock(&data->lock);
    while (data->running) {
        pthread_cond_wait(&data->all_finished, &data->lock);
    }

    // Each thread joins the one that finished before it, so this waits for all of them
    if (data->has_finished) {
        pthread_join(data->finished, NULL);
        data->has_finished = false;
    }

    if (!ret) {
        ret = data->error;
    }

    // Reset the error so the next run (e.g. the next REPL line) starts fresh
    data->error = BFX_SUCCESS;
    pthread_mutex_unlock(&data->lock);
    return ret;
}

/**
 * @brief Run the Brainfork interpreter in a child thread
 * @param arg Pointer to the interpreter struct
 */
void* bfx_brainfork_run_child(void* arg) {
    BFX*               bfx  = (BFX*) arg;
    BFX_Error          ret  = bfx_parse_ops(bfx, bfx_brainfork_ops);
    BFX_BrainforkData* data = bfx->lang_data;
    free(bfx->tape);
    free(bfx);

    pthread_mutex_lock(&data->lock);
    if (ret && !data->error) {
        data->error = ret;
    }
    bool      join     = data->has_finished;
    pthread_t previous = data->finished;
    data->finished     = pthread_self();
    data->has_finished = true;
    if (--data->running == 0) {
        pthread_cond_signal(&data->all_finished);
    }
    pthread_mutex_unlock(&data->lock);

    if (join) {
        pthread_join(previous, NULL);
    }
    return NULL;
}

/**
 * @brief Release the Brainfork language data
 * @param bfx Pointer to the interpreter struct
 */
void bfx_brainfork_free(BFX* bfx) {
    BFX_BrainforkData* data = bfx->lang_data;
    if (data) {
        pthread_cond_destroy(&data->all_finished);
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
    pthread_t thread;
    pthread_mutex_lock(&data->lock);
    if (data->error) {
        // Another fork or thread has failed, so stop the program from forking further
        ret = data->error;
    } else if (data->running >= BFX_MAX_THREADS) {
        BFX_ERROR("Maximum thread count reached");
        ret = BFX_OUT_OF_MEMORY_ERROR;
    } else if (pthread_create(&thread, NULL, bfx_brainfork_run_child, childBFX)) {
        BFX_ERROR("Cannot create thread.");
        ret = BFX_RUNTIME_ERROR;
    } else {
        data->running++;
    }
    if (ret && !data->error) {
        data->error = ret;
    }
    pthread_mutex_unlock(&data->lock);

    if (ret) {
        free(tape);
        free(childBFX);
    }
    return ret;
}
