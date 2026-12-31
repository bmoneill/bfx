#include "unity.h"

#include "bfx.h"
#include "util.c"

#include <fcntl.h>

BFX  bfx;

void setUp(void) {
    memset(&bfx, 0, sizeof(BFX));
    memset(stdout_buffer, 0, sizeof(stdout_buffer));
}
void tearDown(void) {}

#ifndef WIN32
static BFX_Error run_repl(const char* input) {
    clearerr(stdin); // A previous test may have reached EOF
    WRITE_TO_STDIN(input);
    REDIRECT_STDOUT;
    BFX_Error ret = bfx_run_repl(&bfx);
    RESTORE_STDOUT;
    return ret;
}

/* Runs the REPL and checks both its result and what it prints to stderr */
static void check_repl_error(BFX_Language lang, const char* input, BFX_Error ret, const char* err) {
    char  buffer[256] = { 0 };
    FILE* file        = tmpfile();
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_init(&bfx));
    bfx.lang = lang;

    // RESTORE_STDOUT leaves descriptor 1 closed if there is no terminal, and the next redirection
    // takes it back, so keep these away from the standard descriptors
    int capture      = fcntl(fileno(file), F_DUPFD, 10);
    int saved_stderr = fcntl(STDERR_FILENO, F_DUPFD, 10);
    fclose(file);

    dup2(capture, STDERR_FILENO);
    BFX_Error actual = run_repl(input);
    fflush(stderr);
    dup2(saved_stderr, STDERR_FILENO);
    close(saved_stderr);

    lseek(capture, 0, SEEK_SET);
    ssize_t len = read(capture, buffer, sizeof(buffer) - 1);
    close(capture);

    TEST_ASSERT_EQUAL_INT(ret, actual);
    TEST_ASSERT_GREATER_OR_EQUAL_INT(0, len);
    TEST_ASSERT_EQUAL_STRING(err, buffer);
}
#endif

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

void test_bfx_run_repl_WhereLoopSpansLines(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_init(&bfx));
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, run_repl("++++++++[\n>++++++++<-\n]>+.\n"));
    TEST_ASSERT_EQUAL_STRING("> > > A> ", stdout_buffer);
#endif
}

void test_bfx_run_repl_WhereLineHasUnmatchedBracket(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_init(&bfx));
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, run_repl("+]\n++++++++[>++++++++<-]>+.\n"));
    TEST_ASSERT_EQUAL_STRING("> > A> ", stdout_buffer);
#endif
}

void test_bfx_run_repl_WhereInterpreterFails(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_init(&bfx));
    bfx.lang = BFX_LANG_UNKNOWN;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, run_repl("+\n+\n"));
    TEST_ASSERT_EQUAL_STRING("> > > ", stdout_buffer);
#endif
}

void test_bfx_run_repl_WhereInputEndsInsideLoop(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_init(&bfx));
    TEST_ASSERT_EQUAL_INT(BFX_SYNTAX_ERROR, run_repl("+[\n"));
#endif
}

void test_bfx_run_repl_WhereProgramExactlyFillsBuffer(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_init(&bfx));
    bfx.input_max = 9;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, run_repl("+++++++\n."));
    TEST_ASSERT_EQUAL_STRING("> > \a> ", stdout_buffer);
#endif
}

void test_bfx_run_repl_WherePBrainProcedureSpansLines(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_init(&bfx));
    bfx.lang = BFX_LANG_pbrain;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, run_repl("+++++++(\n.):\n"));
    TEST_ASSERT_EQUAL_STRING("> > \a> ", stdout_buffer);
#endif
}

void test_bfx_run_repl_WhereGrinStringHasBracket(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_init(&bfx));
    bfx.lang = BFX_LANG_grin;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, run_repl("([)\n"));
    TEST_ASSERT_EQUAL_STRING("> [\n> ", stdout_buffer);
#endif
}

void test_bfx_run_repl_WhereUnmatchedBracketFollowsGrinString(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    check_repl_error(BFX_LANG_grin,
                     "}(x)]\n",
                     BFX_SUCCESS,
                     "libbfx: Error (1,5): Unmatched closing bracket ']'.\n");
#endif
}

void test_bfx_run_repl_WhereUnmatchedBracketFollowsGrinStringWithBracket(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    check_repl_error(BFX_LANG_grin,
                     "[([)]]\n",
                     BFX_SUCCESS,
                     "libbfx: Error (1,6): Unmatched closing bracket ']'.\n");
#endif
}

void test_bfx_run_repl_WhereInputEndsInsideLoopWithGrinString(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    check_repl_error(BFX_LANG_grin,
                     "}[(])\n",
                     BFX_SYNTAX_ERROR,
                     "libbfx: Error (2,0): Unmatched opening bracket '['.\n");
#endif
}

void test_bfx_run_repl_WhereInputEndsInsidePBrainProcedure(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    check_repl_error(BFX_LANG_pbrain, "+\n(+\n", BFX_SYNTAX_ERROR, "libbfx: Error: Expected ')'\n");
#endif
}

void test_bfx_run_repl_WhereLineIsLongerThanInputMax(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_init(&bfx));
    bfx.lang      = BFX_LANG_grin;
    bfx.input_max = 8;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, run_repl("(a long string with }: in it)\n"));
    TEST_ASSERT_EQUAL_STRING("> a long string with }: in it\n> ", stdout_buffer);
#endif
}

void test_bfx_run_repl_WhereGrinStringIsUnterminatedInsideLoop(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_init(&bfx));
    bfx.lang = BFX_LANG_grin;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, run_repl("[(x\n]\n(ok)\n"));
    TEST_ASSERT_EQUAL_STRING("> > > ok\n> ", stdout_buffer);
#endif
}

void test_bfx_run_file_WhereCalledTwice(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdio");
#else
    FILE* f = fopen("twice.p", "w");
    TEST_ASSERT_NOT_NULL(f);
    // Defines procedure 0, which prints an 'A', and calls it
    fputs("(>++++++++[>++++++++<-]>+.[-]<<):", f);
    fclose(f);

    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_init(&bfx));
    bfx.lang = BFX_LANG_pbrain;
    REDIRECT_STDOUT;
    BFX_Error first  = bfx_run_file("twice.p", &bfx);
    BFX_Error second = bfx_run_file("twice.p", &bfx);
    RESTORE_STDOUT;

    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, first);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, second);
    TEST_ASSERT_EQUAL_STRING("AA", stdout_buffer);
    bfx_free(&bfx);
    remove("twice.p");
#endif
}
