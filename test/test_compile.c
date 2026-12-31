#include "unity.h"

#include "compile.h"
#include "util.c"

#ifdef __APPLE__
#include <sys/stat.h>
#endif

#ifdef WIN32
#define SET_ENV(name, value) _putenv(name "=" value)
#define UNSET_ENV(name)      _putenv(name "=")
#define RUN_PREFIX           ".\\"
#else
#define SET_ENV(name, value) setenv(name, value, 1)
#define UNSET_ENV(name)      unsetenv(name)
#define RUN_PREFIX           "./"
#endif

#define BINARY      "compile_test.exe"
#define RUN_BINARY  RUN_PREFIX BINARY
#define SOURCE_FILE "compile_test.src"
#define INPUT_FILE  "compile_test.in"
#define OUTPUT_FILE "compile_test.out"

void setUp(void) {
    memset(&bfx, 0, sizeof(BFX));
    bfx.input_max = BFX_DEFAULT_INPUT_MAX;
    bfx.tape_size = BFX_DEFAULT_TAPE_SIZE;
    bfx.lang      = BFX_LANG_brainfuck;

    // Compile against the headers and library in the build tree
    SET_ENV("CPATH", BFX_TEST_INCLUDE_DIR);
    SET_ENV("LIBRARY_PATH", BFX_TEST_LIBRARY_DIR);
    UNSET_ENV("LDFLAGS");
#ifdef BFX_TEST_SANITIZE_FLAG
    // libbfx.a was built with sanitizers, so the programs need their runtimes
    SET_ENV("CFLAGS", BFX_TEST_SANITIZE_FLAG);
    SET_ENV("ASAN_OPTIONS", "detect_leaks=0");
#else
    UNSET_ENV("CFLAGS");
#endif
    UNSET_ENV("CC");
    remove(BINARY);
}

void tearDown(void) {
    remove(BINARY);
    remove(SOURCE_FILE);
    remove(INPUT_FILE);
    remove(OUTPUT_FILE);
}

static void write_file(const char* path, const char* contents) {
    FILE* f = fopen(path, "w");
    TEST_ASSERT_NOT_NULL(f);
    fputs(contents, f);
    fclose(f);
}

/* Compiles the program, runs it with the given standard input and checks its output */
static void compile_and_run(const char* path, const char* input, const char* expected) {
    TEST_ASSERT_NOT_NULL(path);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_compile(path, BINARY, &bfx));
    TEST_ASSERT_EQUAL_INT(0, access(BINARY, F_OK));

    write_file(INPUT_FILE, input);
    TEST_ASSERT_EQUAL_INT(0, system(RUN_BINARY " < " INPUT_FILE " > " OUTPUT_FILE));

    FILE* f = fopen(OUTPUT_FILE, "r");
    TEST_ASSERT_NOT_NULL(f);
    memset(stdout_buffer, 0, BUFFER_LENGTH);
    fread(stdout_buffer, 1, BUFFER_LENGTH - 1, f);
    fclose(f);

    TEST_ASSERT_EQUAL_STRING(expected, stdout_buffer);
}

static void compile_source_and_run(const char* source, const char* input, const char* expected) {
    write_file(SOURCE_FILE, source);
    compile_and_run(SOURCE_FILE, input, expected);
}

void test_bfx_compile_brainfuck(void) {
    compile_and_run(get_path("brainfuck/hello.b"), "", "HELLO WORLD\n");
}

void test_bfx_compile_brainfuck_stdin(void) {
    compile_and_run(get_path("brainfuck/cat.b"), "Hello world\n", "Hello world\n");
}

void test_bfx_compile_brainfuck_separate_input(void) {
    bfx.flags |= BFX_FLAG_SEPARATE_INPUT_AND_SOURCE;
    compile_and_run(get_path("brainfuck/cat-separated.b"), "", "Hello world\n");
}

void test_bfx_compile_brainfuck_separate_input_special_characters(void) {
    bfx.flags |= BFX_FLAG_SEPARATE_INPUT_AND_SOURCE;
    compile_source_and_run(",[.,]!\"quoted\" \\n ?\?/ !\n\tend",
                           "",
                           "\"quoted\" \\n ?\?/ !\n\tend");
}

void test_bfx_compile_brainfork(void) {
    // Only the child enters the loop, and prints 'A'
    bfx.lang = BFX_LANG_brainfork;
    compile_source_and_run("Y[++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++.>]",
                           "",
                           "A");
}

void test_bfx_compile_pbrain(void) {
    bfx.lang = BFX_LANG_pbrain;
    compile_and_run(get_path("pbrain/hello.pb"), "", "HELLO WORLD\n");
}

void test_bfx_compile_grin(void) {
    bfx.lang = BFX_LANG_grin;
    compile_and_run(get_path("grin/hello.g"), "", "Hello, world!\n");
}

void test_bfx_compile_grin_multiline_string(void) {
    bfx.lang = BFX_LANG_grin;
    compile_source_and_run("(\"a\\b\"\n?\?= c)", "", "\"a\\b\"\n?\?= c\n");
}

void test_bfx_compile_grin_default_precision(void) {
    bfx.lang = BFX_LANG_grin;
    compile_source_and_run("}:", "", "1.0000");
}

void test_bfx_compile_grin_precision(void) {
    int* precision = malloc(sizeof(int));
    *precision     = 2;
    bfx.lang       = BFX_LANG_grin;
    bfx.lang_data  = precision;
    bfx.flags |= BFX_FLAG_LANG_DATA_FLAGS;
    compile_source_and_run("}:", "", "1.00");
    free(precision);
}

void test_bfx_compile_weave(void) {
    bfx.lang = BFX_LANG_weave;
    compile_source_and_run("+++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++.;++",
                           "",
                           "A");
}

void test_bfx_compile_WhereOutputPathHasShellCharacters(void) {
    const char* output = "compile test; $(x) & 'y'.exe";
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_compile(get_path("brainfuck/cat.b"), output, &bfx));
    TEST_ASSERT_EQUAL_INT(0, access(output, F_OK));
    remove(output);
}

void test_bfx_compile_WhereOutputPathIsLong(void) {
    // MinGW would add .exe to a name without an extension
    char output[150];
    memset(output, 'a', sizeof(output));
    strcpy(output + sizeof(output) - sizeof(".exe"), ".exe");

    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_compile(get_path("brainfuck/cat.b"), output, &bfx));
    TEST_ASSERT_EQUAL_INT(0, access(output, F_OK));
    remove(output);
}

void test_bfx_compile_WhereInputDoesNotExist(void) {
    TEST_ASSERT_EQUAL_INT(BFX_RUNTIME_ERROR, bfx_compile("does-not-exist.b", BINARY, &bfx));
    TEST_ASSERT_NOT_EQUAL_INT(0, access(BINARY, F_OK));
}

void test_bfx_compile_WhereCompilationFails(void) {
    TEST_ASSERT_EQUAL_INT(BFX_RUNTIME_ERROR,
                          bfx_compile(get_path("brainfuck/cat.b"), "does-not-exist/a.out", &bfx));
}

void test_bfx_compile_WhereCompilerDoesNotExist(void) {
    SET_ENV("CC", "bfx-no-such-compiler");
    TEST_ASSERT_EQUAL_INT(BFX_RUNTIME_ERROR,
                          bfx_compile(get_path("brainfuck/cat.b"), BINARY, &bfx));
}

void test_bfx_compile_WhereLibraryDirectoryIsSeparateArgument(void) {
    UNSET_ENV("LIBRARY_PATH");
    SET_ENV("LDFLAGS", "-L " BFX_TEST_LIBRARY_DIR);
    compile_and_run(get_path("brainfuck/hello.b"), "", "HELLO WORLD\n");
}

void test_bfx_compile_WhereOnlySharedLibraryExists(void) {
#ifndef __APPLE__
    TEST_IGNORE_MESSAGE("Only Apple's linker falls back to the shared library");
#else
    if (access("/usr/local/lib/libbfx.a", F_OK) == 0) {
        TEST_IGNORE_MESSAGE("libbfx.a is installed in /usr/local/lib");
    }

    const char* dir  = "compile_test_lib";
    const char* link = "compile_test_lib/libbfx.dylib";
    remove(link);
    rmdir(dir);
    TEST_ASSERT_EQUAL_INT(0, mkdir(dir, 0700));
    TEST_ASSERT_EQUAL_INT(0, symlink(BFX_TEST_LIBRARY_DIR "/libbfx.dylib", link));
    SET_ENV("LIBRARY_PATH", dir);

    BFX_Error ret = bfx_compile(get_path("brainfuck/cat.b"), BINARY, &bfx);
    remove(link);
    rmdir(dir);

    TEST_ASSERT_EQUAL_INT(BFX_RUNTIME_ERROR, ret);
    TEST_ASSERT_NOT_EQUAL_INT(0, access(BINARY, F_OK));
#endif
}

void test_bfx_compile_WhereBracketsAreUnmatched(void) {
    const char* sources[] = { "[", "+]", "[[]" };
    for (int i = 0; i < 3; i++) {
        write_file(SOURCE_FILE, sources[i]);
        TEST_ASSERT_EQUAL_INT(BFX_SYNTAX_ERROR, bfx_compile(SOURCE_FILE, BINARY, &bfx));
        TEST_ASSERT_NOT_EQUAL_INT(0, access(BINARY, F_OK));
    }
}

void test_bfx_compile_WhereBracketsAreUnmatchedInAWeaveThread(void) {
    bfx.lang = BFX_LANG_weave;
    write_file(SOURCE_FILE, "[;]");
    TEST_ASSERT_EQUAL_INT(BFX_SYNTAX_ERROR, bfx_compile(SOURCE_FILE, BINARY, &bfx));
}

void test_bfx_compile_WhereBracketIsInAGrinString(void) {
    bfx.lang = BFX_LANG_grin;
    compile_source_and_run("([)", "", "[\n");
}

void test_bfx_compile_WhereBracketIsInSeparateInput(void) {
    bfx.flags |= BFX_FLAG_SEPARATE_INPUT_AND_SOURCE;
    compile_source_and_run(",.![", "", "[");
}
