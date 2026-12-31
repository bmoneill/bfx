#include "unity.h"

#include "interpret.h"
#include "langs/brainfork.h"
#include "util.c"

#include <sched.h>

void setUp(void) {}
void tearDown(void) {}

void test_bfx_op_brainfork_fork(void) {
    // This program forks (setting child tape[tp] to 1, keeps parent tape[tp] at 0)
    // Output should be: 3,4
    initialize("Y+++.");
    int ret = bfx_brainfork_init(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    REDIRECT_STDOUT;
    ret = bfx_brainfork_run(&bfx);
    RESTORE_STDOUT;

    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    // Assert than output is either [3,4] or [4,3]
#ifndef WIN32
    TEST_ASSERT_GREATER_THAN_INT(2, stdout_buffer[0]);
    TEST_ASSERT_GREATER_THAN_INT(2, stdout_buffer[1]);
    TEST_ASSERT_LESS_THAN_INT(5, stdout_buffer[0]);
    TEST_ASSERT_LESS_THAN_INT(5, stdout_buffer[1]);
    TEST_ASSERT_NOT_EQUAL_INT(stdout_buffer[0], stdout_buffer[1]);
#endif
}

void test_bfx_op_brainfork_fork_WhereTapePointerIsOverflowed(void) {
    initialize(">>>>Y");
    bfx.tape_size = 5;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_brainfork_init(&bfx));
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_brainfork_run(&bfx));
    TEST_ASSERT_EQUAL_INT(4, bfx.tp);
    bfx_brainfork_free(&bfx);
}

void test_bfx_brainfork_run_WhereRunTwice(void) {
    initialize("Y");
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_brainfork_init(&bfx));
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_brainfork_run(&bfx));
    bfx.ip = 0;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_brainfork_run(&bfx));
    bfx_brainfork_free(&bfx);
    TEST_ASSERT_NULL(bfx.lang_data);
}

void test_bfx_op_brainfork_fork_WhereAChildThreadHasTooManyForks(void) {
    // Only the child enters the loop, so only child threads can reach the limit
    initialize("Y[+Y+]");
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_brainfork_init(&bfx));
    TEST_ASSERT_EQUAL_INT(BFX_OUT_OF_MEMORY_ERROR, bfx_brainfork_run(&bfx));
    bfx_brainfork_free(&bfx);
}

void test_bfx_interpret_WhereLangDataHoldsFlagsForAnotherLanguage(void) {
    initialize("Y");
    bfx.lang      = BFX_LANG_brainfork;
    bfx.lang_data = calloc(1, sizeof(int));
    bfx.flags |= BFX_FLAG_LANG_DATA_FLAGS;

    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_interpret(&bfx));
    TEST_ASSERT_FALSE(bfx.flags & BFX_FLAG_LANG_DATA_FLAGS);
    bfx_interpret_free(&bfx);
    TEST_ASSERT_NULL(bfx.lang_data);
}

void test_bfx_op_brainfork_fork_WhereForkedThreadsHaveFinished(void) {
    // Each child starts past the end of the program, so it exits at once
    initialize("Y");
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_brainfork_init(&bfx));
    BFX_BrainforkData* data = bfx.lang_data;
    for (int i = 0; i < BFX_MAX_THREADS * 2; i++) {
        TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_op_brainfork_fork(&bfx, NULL));

        // Wait for the child, so that no more than one runs at a time
        size_t running;
        do {
            sched_yield();
            pthread_mutex_lock(&data->lock);
            running = data->running;
            pthread_mutex_unlock(&data->lock);
        } while (running);
    }

    bfx.ip = bfx.program_len;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_brainfork_run(&bfx));
    bfx_brainfork_free(&bfx);
}
