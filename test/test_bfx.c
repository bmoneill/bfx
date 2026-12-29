#include "unity.h"

#include "bfx.h"
#include "util.c"

BFX  bfx;

void setUp(void) {
    memset(&bfx, 0, sizeof(BFX));
    memset(stdout_buffer, 0, sizeof(stdout_buffer));
}
void tearDown(void) {}

void test_bfx_init(void) {
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_init(&bfx));

    TEST_ASSERT_TRUE(bfx.receiving);
    TEST_ASSERT_NOT_NULL(bfx.tape);
    TEST_ASSERT_EQUAL_INT(BFX_DEFAULT_TAPE_SIZE, bfx.tape_size);
    TEST_ASSERT_EQUAL_INT(BFX_DEFAULT_INPUT_MAX, bfx.input_max);
    TEST_ASSERT_EQUAL_INT(BFX_DEFAULT_EOF_BEHAVIOR, bfx.eof_behavior);
    TEST_ASSERT_EQUAL_INT(BFX_LANG_brainfuck, bfx.lang);
    TEST_ASSERT_NULL(bfx.program);
    TEST_ASSERT_NULL(bfx.loops);
    TEST_ASSERT_NULL(bfx.lang_data);

    bfx_free(&bfx);
    TEST_ASSERT_NULL(bfx.tape);
}

void test_bfx_init_WhereBFXIsNULL(void) {
    TEST_ASSERT_EQUAL_INT(BFX_RUNTIME_ERROR, bfx_init(NULL));
}

void test_bfx_free_WhereBFXIsNULL(void) {
    bfx_free(NULL); // No crash
}

void test_bfx_free_WhereBFXIsNotNULL(void) {
    bfx.program = malloc(1);
    bfx.tape    = malloc(1);
    bfx.loops   = malloc(1);
    bfx_free(&bfx);

    TEST_ASSERT_NULL(bfx.program);
    TEST_ASSERT_NULL(bfx.tape);
    TEST_ASSERT_NULL(bfx.loops);
}

void test_bfx_run_file_WherePathIsNULL_WhereBFXIsValid(void) {
    TEST_ASSERT_EQUAL_INT(BFX_RUNTIME_ERROR, bfx_run_file(NULL, &bfx));
}

void test_bfx_run_file_WherePathIsNULL_WhereBFXIsNULL(void) {
    TEST_ASSERT_EQUAL_INT(BFX_RUNTIME_ERROR, bfx_run_file(NULL, NULL));
}

void test_bfx_run_file_WherePathIsValid_WhereBFXIsNULL(void) {
    TEST_ASSERT_EQUAL_INT(BFX_RUNTIME_ERROR, bfx_run_file(get_path("brainfork/hello.f"), NULL));
}

void test_bfx_run_file_WherePathIsValid_WhereBFXIsValid(void) {
    TEST_ASSERT_EQUAL_INT(BFX_RUNTIME_ERROR, bfx_run_file(get_path("brainfork/hello.f"), &bfx));
}

void test_bfx_run_file_WherePathIsValid_WhereBFXIsValid_WithSeparatedInputAndSource(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdio");
#else
    bfx.lang      = BFX_LANG_brainfuck;
    bfx.receiving = 1;
    bfx.tape      = malloc(1);
    bfx.flags |= BFX_FLAG_SEPARATE_INPUT_AND_SOURCE;
    REDIRECT_STDOUT;
    TEST_ASSERT_EQUAL_INT(0, bfx_run_file(get_path("brainfuck/cat-separated.b"), &bfx));
    RESTORE_STDOUT;

    TEST_ASSERT_EQUAL_STRING("Hello world\n", stdout_buffer);
    free(bfx.tape);
#endif
}

void test_bfx_run_repl(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    bfx.lang      = BFX_LANG_grin;
    bfx.input_max = 50;
    bfx.receiving = 1;
    WRITE_TO_STDIN("(HELLO)`(WORLD)\n");
    REDIRECT_STDOUT;
    TEST_ASSERT_EQUAL_INT(0, bfx_run_repl(&bfx));
    RESTORE_STDOUT;
    TEST_ASSERT_EQUAL_STRING("> HELLO\n> ", stdout_buffer);
#endif
}

void test_bfx_run_file_WherePathIsDirectory(void) {
    TEST_ASSERT_EQUAL_INT(BFX_RUNTIME_ERROR, bfx_run_file(".", &bfx));
    TEST_ASSERT_NULL(bfx.program);
}

void test_bfx_run_file_WhereFileIsLargerThanInitialBuffer(void) {
    FILE* f = fopen("long.b", "w");
    TEST_ASSERT_NOT_NULL(f);
    for (int i = 0; i < 10000; i++) {
        fputc('+', f);
    }
    fclose(f);

    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_init(&bfx));
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_run_file("long.b", &bfx));
    TEST_ASSERT_EQUAL_INT(10000, bfx.program_len);
    TEST_ASSERT_EQUAL_INT(10000 % 256, bfx.tape[0]);

    bfx_free(&bfx);
    remove("long.b");
}

void test_bfx_run_file_WherePathIsPipe(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_init(&bfx));
    WRITE_TO_STDIN("++++++++[>++++++++<-]>+.");
    REDIRECT_STDOUT;
    BFX_Error ret = bfx_run_file("/dev/stdin", &bfx);
    RESTORE_STDOUT;

    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL_STRING("A", stdout_buffer);
    bfx_free(&bfx);
#endif
}
