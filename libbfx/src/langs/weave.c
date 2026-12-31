/**
 * @file langs/weave.c
 *
 * This file contains functions related to interpreting the Weave language.
 */

#include "weave.h"

#include "brainfuck.h"
#include "util.h"

#include <pthread.h>
#include <string.h>

/**
 * @brief Weave language data structure.
 */
typedef struct {
    BFX*   threads; //!< Pointer to the array of threads
    size_t threadCount; //!< Number of threads
} BFX_WeaveData;

/**
 * @brief Weave thread wrapper structure.
 *
 * Used in bfx_weave_create() for pthread_create().
 */
typedef struct {
    BFX* bfx; //!< Pointer to the main BFX interpreter structure
    BFX_Error (*ops[128])(BFX*, BFX_FileIndex*); //!< Pointer to the array of operations
} BFX_WeaveWrapper;

static void*     bfx_weave_create(void*);
static BFX_Error bfx_weave_inc_t(BFX*, BFX_FileIndex*);
static BFX_Error bfx_weave_dec_t(BFX*, BFX_FileIndex*);

/**
 * @brief Initialize the Weave interpreter
 * @param bfx Pointer to the already-allocated interpreter struct
 */
BFX_Error bfx_weave_init(BFX* bfx) {
    int    threadCount = 0;
    size_t threadLengths[BFX_MAX_THREADS];

    // Release the threads of any previous run
    bfx_weave_free(bfx);

    threadLengths[0] = 0;
    for (size_t i = 0; i < bfx->program_len; i++) {
        if (bfx->program[i] == ';' && i < bfx->program_len - 1) {
            if (threadCount >= BFX_MAX_THREADS - 1) {
                BFX_ERROR("Too many threads.");
                return BFX_OUT_OF_MEMORY_ERROR;
            }
            threadCount++;
            threadLengths[threadCount] = 0;
        } else {
            threadLengths[threadCount]++;
        }
    }

    // Input that followed '!' in the source (see BFX_FLAG_SEPARATE_INPUT_AND_SOURCE)
    size_t         inputLen = bfx->input_len > bfx->input_ptr ? bfx->input_len - bfx->input_ptr : 0;

    int            progIdx  = 0;
    BFX_WeaveData* weaveData = malloc(sizeof(BFX_WeaveData));
    BFX*           threads   = calloc(threadCount + 1, sizeof(BFX));
    if (!weaveData || !threads) {
        BFX_ERROR("Cannot allocate memory for threads.");
        free(weaveData);
        free(threads);
        return BFX_OUT_OF_MEMORY_ERROR;
    }
    bfx->lang_data         = weaveData;
    weaveData->threads     = threads;
    weaveData->threadCount = threadCount + 1;

    for (size_t i = 0; i < weaveData->threadCount; i++) {
        BFX* threadBFX          = &weaveData->threads[i];
        threadBFX->program_len  = threadLengths[i];
        threadBFX->program_size = threadLengths[i] + 1 + inputLen;
        threadBFX->program      = malloc(threadBFX->program_size);
        threadBFX->tape         = calloc(bfx->tape_size, sizeof(uint8_t));
        threadBFX->tape_size    = bfx->tape_size;
        threadBFX->flags        = bfx->flags;
        threadBFX->receiving    = bfx->receiving;
        threadBFX->eof_behavior = bfx->eof_behavior;
        threadBFX->input_start  = threadLengths[i] + 1;
        threadBFX->input_ptr    = threadBFX->input_start;
        threadBFX->input_len    = threadBFX->input_start + inputLen;
        if (!threadBFX->program || !threadBFX->tape) {
            BFX_ERROR("Cannot allocate memory for threads.");
            return BFX_OUT_OF_MEMORY_ERROR;
        }

        memcpy(threadBFX->program, bfx->program + progIdx, threadLengths[i]);
        threadBFX->program[threadLengths[i]] = '\0';
        if (inputLen) {
            // Each thread reads its own copy of the input, as forked brainfork threads do
            memcpy(threadBFX->program + threadBFX->input_start,
                   bfx->program + bfx->input_ptr,
                   inputLen);
        }
        progIdx += threadLengths[i] + 1;

        // Thread lang_data is a pointer to the main tape (switched with bfx_op_toggle)
        threadBFX->lang_data = bfx->tape;
        int ret              = bfx_build_loops(threadBFX);
        if (ret) {
            return ret;
        }
    }

    return BFX_SUCCESS;
}

/**
 * @brief Run the Weave interpreter
 *
 * This function initializes and runs the Weave interpreter threads.
 * It creates and joins the threads. The language-specific data is kept until
 * bfx_weave_free() is called.
 *
 * @param bfx Pointer to the interpreter struct
 */
BFX_Error bfx_weave_run(BFX* bfx) {
    BFX_Error (*ops[128])(BFX*, BFX_FileIndex*) = {
        [']'] = bfx_op_brainfuck_loop_end, ['['] = bfx_op_brainfuck_loop_start,
        ['+'] = bfx_weave_inc_t,           ['-'] = bfx_weave_dec_t,
        ['>'] = bfx_op_brainfuck_inc_tp,   ['<'] = bfx_op_brainfuck_dec_tp,
        [','] = bfx_op_brainfuck_getchar,  ['.'] = bfx_op_brainfuck_putchar,
        ['~'] = bfx_op_weave_toggle,       [';'] = bfx_op_weave_exit,
    };

    BFX_WeaveData* data    = (BFX_WeaveData*) bfx->lang_data;
    pthread_t*     threads = malloc(sizeof(pthread_t) * data->threadCount);
    if (!threads) {
        BFX_ERROR("Cannot allocate memory for threads.");
        return BFX_OUT_OF_MEMORY_ERROR;
    }

    BFX_Error ret     = BFX_SUCCESS;
    size_t    started = 0;
    for (; started < data->threadCount; started++) {
        BFX_WeaveWrapper* wrapper = malloc(sizeof(BFX_WeaveWrapper));
        if (!wrapper) {
            BFX_ERROR("Cannot allocate memory for threads.");
            ret = BFX_OUT_OF_MEMORY_ERROR;
            break;
        }
        wrapper->bfx = &data->threads[started];
        memcpy(wrapper->ops, ops, sizeof(ops));
        if (pthread_create(&threads[started], NULL, bfx_weave_create, wrapper)) {
            BFX_ERROR("Cannot create thread.");
            free(wrapper);
            ret = BFX_RUNTIME_ERROR;
            break;
        }
    }

    for (size_t i = 0; i < started; i++) {
        void* thread_ret;
        pthread_join(threads[i], &thread_ret);
        if (!ret) {
            ret = (BFX_Error) (intptr_t) thread_ret;
        }

        // Give the thread its own tape back if it finished on the shared one
        if (data->threads[i].tape == bfx->tape) {
            bfx_op_weave_toggle(&data->threads[i], NULL);
        }
    }

    free(threads);
    return ret;
}

/**
 * @brief Release the Weave language data
 *
 * @param bfx Pointer to the interpreter struct
 */
void bfx_weave_free(BFX* bfx) {
    BFX_WeaveData* data = (BFX_WeaveData*) bfx->lang_data;
    if (!data) {
        return;
    }

    for (size_t i = 0; i < data->threadCount; i++) {
        free(data->threads[i].program);
        free(data->threads[i].tape);
        free(data->threads[i].loops);
        free(data->threads[i].jumps);
    }
    free(data->threads);
    free(data);
    bfx->lang_data = NULL;
}

/**
 * @brief Thread entry point for Weave interpreter threads
 *
 * @param data Pointer to the Weave wrapper struct
 * @return The thread's error code, cast to a pointer
 */
static void* bfx_weave_create(void* data) {
    BFX_WeaveWrapper* wrapper = (BFX_WeaveWrapper*) data;
    BFX*              bfx     = wrapper->bfx;
    BFX_Error         ret     = bfx_parse_ops(bfx, wrapper->ops);
    free(wrapper);
    return (void*) (intptr_t) ret;
}

/**
 * @brief Increment tape value (weave).
 *
 * Atomic, so that no update is lost when threads share a cell of the global tape.
 */
static BFX_Error bfx_weave_inc_t(BFX* bfx, BFX_FileIndex* index) {
    __atomic_fetch_add(&bfx->tape[bfx->tp], 1, __ATOMIC_RELAXED);
    return BFX_SUCCESS;
}

/**
 * @brief Decrement tape value (weave).
 *
 * Atomic for the same reason as bfx_weave_inc_t().
 */
static BFX_Error bfx_weave_dec_t(BFX* bfx, BFX_FileIndex* index) {
    __atomic_fetch_sub(&bfx->tape[bfx->tp], 1, __ATOMIC_RELAXED);
    return BFX_SUCCESS;
}

/**
 * @brief Terminate current thread (weave).
 */
BFX_Error bfx_op_weave_exit(BFX* bfx, BFX_FileIndex* index) {
    bfx->ip = bfx->program_len;
    return 0;
}

/**
 * @brief Toggle between thread and global tape (weave).
 */
BFX_Error bfx_op_weave_toggle(BFX* bfx, BFX_FileIndex* index) {
    uint8_t* old_tape = bfx->tape;
    bfx->tape         = bfx->lang_data;
    bfx->lang_data    = old_tape;
    return 0;
}
