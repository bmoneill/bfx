#include "unity.h"

#include "interpret.h"
#include "langs/weave.c"
#include "util.c"

int  ret;

void setUp(void) {}
void tearDown(void) {}

void test_weave(void) {
    initialize("+.;+.;+.");

    bfx.lang = BFX_LANG_weave;
    REDIRECT_STDOUT;
    ret = bfx_interpret(&bfx);
    RESTORE_STDOUT;

    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
#ifndef WIN32
    TEST_ASSERT_EQUAL_INT(1, stdout_buffer[0]);
    TEST_ASSERT_EQUAL_INT(1, stdout_buffer[1]);
    TEST_ASSERT_EQUAL_INT(1, stdout_buffer[2]);
#endif
}

void test_bfx_op_weave_toggle(void) {
    initialize("~+.;~+.;~+.");

    bfx.lang = BFX_LANG_weave;
    REDIRECT_STDOUT;
    ret = bfx_interpret(&bfx);
    RESTORE_STDOUT;

    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL_INT(3, bfx.tape[0]);
}

void test_bfx_op_weave_toggle_WhereThreadsIncrementTheSameCell(void) {
    // Each thread counts down on its own tape while adding 200 * 200 to shared cell 2
    char thread[BUFFER_LENGTH]  = { 0 };
    char program[BUFFER_LENGTH] = { 0 };
    memset(thread, '+', 200);
    strcat(thread, "[>");
    memset(thread + strlen(thread), '+', 200);
    strcat(thread, "[~>+<~-]<-]");
    snprintf(program, sizeof(program), "%s;%s", thread, thread);

    initialize(program);
    bfx.lang = BFX_LANG_weave;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_interpret(&bfx));
    TEST_ASSERT_EQUAL_UINT8((uint8_t) (2 * 200 * 200), bfx.tape[2]);
    bfx_weave_free(&bfx);
}

void test_bfx_op_weave_exit(void) {
    initialize("++;");
    ret = bfx_op_weave_exit(&bfx, NULL);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL_INT(bfx.program_len, bfx.ip);
}

#define THREAD(i) (((BFX_WeaveData*) bfx.lang_data)->threads[i])

// Builds a program with the given number of threads
static void initialize_threads(int count) {
    char threads[BUFFER_LENGTH] = { 0 };
    memset(threads, ';', count - 1);
    strcat(threads, "+");
    initialize(threads);
    bfx.lang = BFX_LANG_weave;
}

void test_bfx_weave_init_WhereThreadCountIsAtLimit(void) {
    initialize_threads(BFX_MAX_THREADS);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_interpret(&bfx));
    bfx_weave_free(&bfx);
}

void test_bfx_weave_init_WhereThereAreTooManyThreads(void) {
    initialize_threads(BFX_MAX_THREADS + 1);
    TEST_ASSERT_EQUAL_INT(BFX_OUT_OF_MEMORY_ERROR, bfx_interpret(&bfx));
    TEST_ASSERT_NULL(bfx.lang_data);
}

void test_bfx_weave_init_WhereTapeSizeIsSet(void) {
    initialize("+>>+;+");
    bfx.lang      = BFX_LANG_weave;
    bfx.tape_size = 2;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_interpret(&bfx));
    TEST_ASSERT_EQUAL_INT(2, THREAD(0).tape_size);
    TEST_ASSERT_EQUAL_INT(2, THREAD(0).tape[0]);
    bfx_weave_free(&bfx);
}

void test_bfx_weave_free_WhereRunTwiceOnSharedTape(void) {
    initialize("~+;+");
    bfx.lang = BFX_LANG_weave;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_interpret(&bfx));
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_interpret(&bfx));
    bfx_weave_free(&bfx);
    TEST_ASSERT_NULL(bfx.lang_data);
    TEST_ASSERT_EQUAL_INT(2, bfx.tape[0]);
}

void test_bfx_weave_run_WhereThreadFails(void) {
    initialize("+;[]");
    bfx.lang = BFX_LANG_weave;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_weave_init(&bfx));

    // Hide the second thread's loop so that '[' fails at run time
    THREAD(1).loops_len = 0;
    TEST_ASSERT_EQUAL_INT(BFX_SYNTAX_ERROR, bfx_weave_run(&bfx));
    bfx_weave_free(&bfx);
}

void test_bfx_weave_run_WhereInputIsIntegrated(void) {
    initialize(",;,!A");
    bfx.lang        = BFX_LANG_weave;
    bfx.program_len = 3; // The loader ends the program at '!'
    bfx.input_start = 4;
    bfx.input_ptr   = bfx.input_start;
    bfx.input_len   = bfx.input_start + 1;
    bfx.receiving   = true;
    bfx.flags |= BFX_FLAG_SEPARATE_INPUT_AND_SOURCE;

    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_interpret(&bfx));
    TEST_ASSERT_EQUAL_INT('A', THREAD(0).tape[0]);
    TEST_ASSERT_EQUAL_INT('A', THREAD(1).tape[0]);
    bfx_weave_free(&bfx);
}

void test_bfx_weave_run_WhereInputIsExhausted(void) {
    initialize("++,");
    bfx.lang         = BFX_LANG_weave;
    bfx.receiving    = true;
    bfx.eof_behavior = BFX_EOF_BEHAVIOR_DECREMENT;
    bfx.flags |= BFX_FLAG_SEPARATE_INPUT_AND_SOURCE;

    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_interpret(&bfx));
    TEST_ASSERT_EQUAL_INT(1, THREAD(0).tape[0]);
    bfx_weave_free(&bfx);
}

void test_bfx_weave_run_WhereThreadReadsInput(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    initialize(",");
    bfx.lang      = BFX_LANG_weave;
    bfx.receiving = true;

    WRITE_TO_STDIN("A");
    clearerr(stdin);
    ret = bfx_interpret(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL_INT('A', THREAD(0).tape[0]);
    bfx_weave_free(&bfx);
#endif
}
