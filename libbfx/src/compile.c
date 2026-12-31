/**
 * @file compile.c
 *
 * This file contains the implementation of the Brainfuck-like language compiler.
 */

#ifdef __APPLE__
#define _DARWIN_C_SOURCE // mkstemps() is hidden by _XOPEN_SOURCE otherwise
#endif

#include "compile.h"
#include "bfx.h"
#include "langs/grin.h"
#include "langs/util.h"
#include "langs/weave.h"

#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef WIN32
#include <fcntl.h>
#include <io.h>
#include <process.h>
#include <sys/stat.h>
#else
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#define BFX_SET_PROPERTY_INT(property, value) fprintf(output, "bfx.%s = %d;", property, value)

#ifdef WIN32
#define BFX_SET_PROPERTY_SIZE_T(property, value) fprintf(output, "bfx.%s = %lld;", property, value)
#else
#define BFX_SET_PROPERTY_SIZE_T(property, value) fprintf(output, "bfx.%s = %ld;", property, value)
#endif

#define BFX_SET_PROPERTY_UINT16_T(property, value) fprintf(output, "bfx.%s = %d;", property, value)

static BFX_Error bfx_read_source(FILE*, char**, size_t*);
static BFX_Error bfx_check_program(const BFX*, char*, size_t);
static FILE*     bfx_open_tmp_file(char**);
static void      bfx_write_program(FILE*, const BFX*, char*, size_t);
static void      bfx_write_string(FILE*, const char*, size_t);
static BFX_Error bfx_run_compiler(const char*, const char*);
static int       bfx_spawn(char**);

/**
 * @brief Compile Brainfuck code from input_path to output_path.
 *
 * This function takes a Brainfuck source code file specified by input_path,
 * compiles it into a C program, compiles the C program, and writes the resulting code to the file
 * specified by output_path.
 * If input_path is NULL, the function will read from stdin. If output_path is NULL, the function
 * will write to ./a.out.
 *
 * The C compiler is taken from the CC environment variable if it is set. CFLAGS, if set, replaces
 * BFX_DEFAULT_COMPILE_FLAGS, and LDFLAGS is passed before BFX_COMPILER_LDFLAGS.
 *
 * @param input_path Path to the input Brainfuck source code file.
 * @param output_path Path to the output binary.
 * @param bfx BFX configuration to use for compilation.
 * @return BFX_Error The error code indicating the result of the operation.
 */
BFX_Error bfx_compile(const char* input_path, const char* output_path, BFX* bfx) {
    FILE*     input = stdin;
    FILE*     output;
    char*     program  = NULL;
    char*     tmp_path = NULL;
    size_t    len      = 0;
    BFX_Error ret;

    if (!bfx) {
        return BFX_RUNTIME_ERROR;
    }

    /**** Load program ****/
    if (input_path && !(input = fopen(input_path, "r"))) {
        BFX_ERROR("Failed to open input file");
        return BFX_RUNTIME_ERROR;
    }
    if (!output_path) {
        output_path = "./a.out";
    }

    ret = bfx_read_source(input, &program, &len);
    if (input != stdin) {
        fclose(input);
    }
    if (ret) {
        return ret;
    }

    // Without this, a program with unmatched brackets compiles and only fails when run
    if ((ret = bfx_check_program(bfx, program, len))) {
        free(program);
        return ret;
    }

    /*** Actual compilation ***/
    if (!(output = bfx_open_tmp_file(&tmp_path))) {
        BFX_ERROR("Failed to create temporary file");
        free(program);
        return BFX_RUNTIME_ERROR;
    }

    bfx_write_program(output, bfx, program, len);
    free(program);

    bool write_failed = ferror(output);
    if (fclose(output) || write_failed) {
        BFX_ERROR("Failed to write temporary file");
        ret = BFX_RUNTIME_ERROR;
    } else {
        ret = bfx_run_compiler(tmp_path, output_path);
    }

    remove(tmp_path);
    free(tmp_path);
    return ret;
}

/**
 * @brief Reads a whole source file into a NUL-terminated buffer.
 *
 * @param input Stream to read from.
 * @param program Set to the allocated buffer, which the caller must free.
 * @param len Set to the number of bytes read, not including the NUL terminator.
 * @return BFX_Error The error code indicating the result of the operation.
 */
static BFX_Error bfx_read_source(FILE* input, char** program, size_t* len) {
    int    c;
    size_t i       = 0;
    size_t ceiling = 2048;
    char*  buffer  = malloc(ceiling);

    while (buffer && (c = fgetc(input)) != EOF) {
        buffer[i++] = c;

        // Instructions are indexed with an int
        if (i > INT_MAX / 2) {
            BFX_ERROR("Source is too large.");
            free(buffer);
            return BFX_RUNTIME_ERROR;
        }

        if (i >= ceiling) {
            ceiling *= 2;
            char* grown = realloc(buffer, ceiling);
            if (!grown) {
                free(buffer);
            }
            buffer = grown;
        }
    }

    if (!buffer) {
        BFX_ERROR("Cannot allocate memory for program storage.");
        return BFX_OUT_OF_MEMORY_ERROR;
    }
    if (ferror(input)) {
        BFX_ERROR("Failed to read input file");
        free(buffer);
        return BFX_RUNTIME_ERROR;
    }

    buffer[i] = '\0';
    *program  = buffer;
    *len      = i;
    return BFX_SUCCESS;
}

/**
 * @brief Checks that the brackets of a program match, as the interpreter would.
 *
 * @param bfx BFX configuration to use for compilation.
 * @param program Source of the program, including any separate input.
 * @param len Length of the source.
 * @return BFX_Error The error code indicating the result of the operation.
 */
static BFX_Error bfx_check_program(const BFX* bfx, char* program, size_t len) {
    BFX check         = { 0 };
    check.lang        = bfx->lang;
    check.tape_size   = bfx->tape_size;
    check.program     = program;
    check.program_len = len;

    if (bfx->flags & BFX_FLAG_SEPARATE_INPUT_AND_SOURCE) {
        char* separator = memchr(program, '!', len);
        if (separator) {
            check.program_len = separator - program;
        }
    }

    BFX_Error ret;
    switch (check.lang) {
    case BFX_LANG_grin:
        // Ignores brackets in print strings
        ret = bfx_grin_init(&check);
        bfx_grin_free(&check);
        break;
    case BFX_LANG_weave:
        // Each thread has its own loops
        ret = bfx_weave_init(&check);
        bfx_weave_free(&check);
        break;
    default:
        ret = bfx_build_loops(&check);
        break;
    }

    free(check.loops);
    free(check.jumps);
    return ret;
}

/**
 * @brief Creates a new, uniquely named C source file in the temporary directory.
 *
 * @param path Set to the allocated path of the file, which the caller must free.
 * @return The file opened for writing, or NULL on failure.
 */
static FILE* bfx_open_tmp_file(char** path) {
#ifdef WIN32
    const char* dir = getenv("TEMP");
#else
    const char* dir = getenv("TMPDIR");
#endif
    if (!dir || !*dir) {
#ifdef WIN32
        dir = ".";
#else
        dir = "/tmp";
#endif
    }

    // Leave room for the process ID and attempt number used on Windows
    size_t size = strlen(dir) + sizeof(BFX_TMP_FILE_TEMPLATE) + 32;
    char*  name = malloc(size);
    int    fd   = -1;
    FILE*  file = NULL;
    if (!name) {
        return NULL;
    }

#ifdef WIN32
    // MinGW has no mkstemps(), so try names until one can be created exclusively
    for (int i = 0; fd == -1 && i < 1000; i++) {
        snprintf(name, size, "%s\\bfx-%d-%d.c", dir, (int) _getpid(), i);
        fd = _open(name, _O_WRONLY | _O_CREAT | _O_EXCL, _S_IREAD | _S_IWRITE);
        if (fd == -1 && errno != EEXIST) {
            break;
        }
    }
    if (fd != -1) {
        file = _fdopen(fd, "w");
    }
#else
    snprintf(name, size, "%s/%s", dir, BFX_TMP_FILE_TEMPLATE);
    fd = mkstemps(name, 2); // 2 is the length of the ".c" suffix
    if (fd != -1) {
        file = fdopen(fd, "w");
    }
#endif

    if (!file) {
        if (fd != -1) {
#ifdef WIN32
            _close(fd);
#else
            close(fd);
#endif
            remove(name);
        }
        free(name);
        return NULL;
    }

    *path = name;
    return file;
}

/**
 * @brief Writes the C program that runs the given source with the given configuration.
 *
 * @param output Stream to write the C program to.
 * @param bfx BFX configuration to use for compilation.
 * @param program Source of the program. Modified if it contains separate input.
 * @param len Length of the source.
 */
static void bfx_write_program(FILE* output, const BFX* bfx, char* program, size_t len) {
    size_t   program_len = len;
    size_t   input_start = 0;
    size_t   input_len   = 0;
    uint16_t flags       = bfx->flags;

    // Split the input from the source the same way bfx_run_file() does
    if (flags & BFX_FLAG_SEPARATE_INPUT_AND_SOURCE) {
        char* separator = memchr(program, '!', len);
        if (separator) {
            *separator  = '\0';
            program_len = separator - program;
            input_start = program_len + 1;
            input_len   = len;
        }
    }

    fprintf(output, "%s", BFX_COMPILE_HEAD);

    // Grin allocates its own tape
    if (bfx->lang != BFX_LANG_grin) {
#ifdef WIN32
        fprintf(output, "bfx.tape = calloc(%lld, sizeof(uint8_t));\n", bfx->tape_size);
#else
        fprintf(output, "bfx.tape = calloc(%ld, sizeof(uint8_t));\n", bfx->tape_size);
#endif
    }

    if (bfx->lang == BFX_LANG_grin && flags & BFX_FLAG_LANG_DATA_FLAGS && bfx->lang_data) {
        fprintf(output,
                "bfx.lang_data = malloc(sizeof(int)); ((int*) bfx.lang_data)[0] = %d;\n",
                ((int*) bfx->lang_data)[0]);
    } else {
        flags &= ~BFX_FLAG_LANG_DATA_FLAGS;
    }

    BFX_SET_PROPERTY_UINT16_T("flags", flags);
    fprintf(output, "bfx.receiving = true;");
    BFX_SET_PROPERTY_SIZE_T("program_len", program_len);
    BFX_SET_PROPERTY_SIZE_T("program_size", program_len);
    fprintf(output, "bfx.program = ");
    bfx_write_string(output, program, len);
    fprintf(output, ";");
    BFX_SET_PROPERTY_SIZE_T("input_start", input_start);
    BFX_SET_PROPERTY_SIZE_T("input_ptr", input_start);
    BFX_SET_PROPERTY_SIZE_T("input_len", input_len);
    BFX_SET_PROPERTY_SIZE_T("tape_size", bfx->tape_size);
    BFX_SET_PROPERTY_SIZE_T("input_max", bfx->input_max);
    BFX_SET_PROPERTY_INT("eof_behavior", bfx->eof_behavior);
    BFX_SET_PROPERTY_INT("lang", bfx->lang);
    fprintf(output, "return bfx_interpret(&bfx);}");
}

/**
 * @brief Writes a buffer as a C string literal.
 *
 * @param output Stream to write to.
 * @param s Buffer to write, which may contain any byte, including NUL.
 * @param len Length of the buffer.
 */
static void bfx_write_string(FILE* output, const char* s, size_t len) {
    fputc('"', output);
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char) s[i];
        switch (c) {
        case '"':
        case '\\':
        case '?': // Escaped to avoid forming trigraphs
            fprintf(output, "\\%c", c);
            break;
        case '\n':
            fprintf(output, "\\n");
            break;
        default:
            if (c >= ' ' && c <= '~') {
                fputc(c, output);
            } else {
                fprintf(output, "\\%03o", c);
            }
        }
    }
    fputc('"', output);
}

/**
 * @brief Appends the whitespace-separated words of a string to an argument vector.
 *
 * @param words String to split. It is modified, and the arguments point into it.
 * @param argv Argument vector to append to.
 * @param argc Number of arguments in the vector.
 */
static void bfx_add_args(char* words, char** argv, size_t* argc) {
    for (char* word = strtok(words, " \t\r\n"); word; word = strtok(NULL, " \t\r\n")) {
        argv[(*argc)++] = word;
    }
}

#ifdef __APPLE__
/**
 * @brief Returns the path of libbfx.a in the given directory, or NULL if it is not there.
 */
static char* bfx_static_library_in(const char* dir, size_t dir_len) {
    size_t size = dir_len + sizeof("/libbfx.a");
    char*  path = malloc(size);
    if (path) {
        snprintf(path, size, "%.*s/libbfx.a", (int) dir_len, dir);
        if (access(path, R_OK)) {
            free(path);
            path = NULL;
        }
    }
    return path;
}

/**
 * @brief Searches the linker's library directories for libbfx.a.
 *
 * Apple's linker prefers libbfx.dylib for -lbfx, which the compiled program could not load at run
 * time, and it has no option to prefer the static library. This function looks in the -L arguments,
 * LIBRARY_PATH, and /usr/local/lib.
 *
 * @param argv NULL-terminated compiler arguments.
 * @return The allocated path of the library, or NULL if it was not found.
 */
static char* bfx_find_static_library(char** argv) {
    char* path = NULL;
    for (size_t i = 0; !path && argv[i]; i++) {
        if (strncmp(argv[i], "-L", 2)) {
            continue;
        }
        // The directory is either part of the argument or the next one
        const char* dir = argv[i][2] ? argv[i] + 2 : argv[i + 1];
        if (dir) {
            path = bfx_static_library_in(dir, strlen(dir));
        }
    }

    const char* dirs = getenv("LIBRARY_PATH");
    while (!path && dirs && *dirs) {
        size_t dir_len = strcspn(dirs, ":");
        if (dir_len) {
            path = bfx_static_library_in(dirs, dir_len);
        }
        dirs += dir_len + (dirs[dir_len] == ':');
    }

    return path ? path : bfx_static_library_in("/usr/local/lib", strlen("/usr/local/lib"));
}
#endif

/**
 * @brief Compiles a C source file and links it with libbfx.
 *
 * The compiler is run directly rather than through a shell, so the paths are passed through as-is.
 *
 * @param source_path Path to the C source file.
 * @param output_path Path to the output binary.
 * @return BFX_Error The error code indicating the result of the operation.
 */
static BFX_Error bfx_run_compiler(const char* source_path, const char* output_path) {
    const char* cc      = getenv("CC");
    const char* cflags  = getenv("CFLAGS");
    const char* ldflags = getenv("LDFLAGS");
    if (!cc || !*cc) {
        cc = BFX_DEFAULT_COMPILER;
    }
    if (!cflags) {
        cflags = BFX_DEFAULT_COMPILE_FLAGS;
    }
    if (!ldflags) {
        ldflags = "";
    }

    size_t size = strlen(cc) + strlen(cflags) + strlen(ldflags) + strlen(BFX_COMPILER_LDFLAGS) + 4;
    char*  head = malloc(size); // Arguments before the paths
    char*  tail = malloc(size); // Arguments after the paths
    // A word takes at least two bytes, then there are "-o", two paths and the final NULL
    char** argv = malloc((size + 4) * sizeof(char*));
    if (!head || !tail || !argv) {
        BFX_ERROR("Cannot allocate memory for compiler arguments.");
        free(head);
        free(tail);
        free(argv);
        return BFX_OUT_OF_MEMORY_ERROR;
    }
    snprintf(head, size, "%s %s", cc, cflags);
    snprintf(tail, size, "%s %s", ldflags, BFX_COMPILER_LDFLAGS);

    size_t argc = 0;
    bfx_add_args(head, argv, &argc);
    argv[argc++] = "-o";
    argv[argc++] = (char*) output_path;
    argv[argc++] = (char*) source_path;
    bfx_add_args(tail, argv, &argc);
    argv[argc]    = NULL;

    BFX_Error ret = BFX_SUCCESS;

#ifdef __APPLE__
    char* library = bfx_find_static_library(argv);
    for (size_t i = 0; i < argc; i++) {
        if (!strcmp(argv[i], "-lbfx")) {
            if (!library) {
                // Linking libbfx.dylib instead would give a program that cannot start
                BFX_ERROR("Cannot find libbfx.a. Add its directory to LIBRARY_PATH.");
                ret = BFX_RUNTIME_ERROR;
                break;
            }
            argv[i] = library;
        }
    }
#endif

    if (!ret && bfx_spawn(argv)) {
        BFX_ERROR("Failed to compile program");
        ret = BFX_RUNTIME_ERROR;
    }

#ifdef __APPLE__
    free(library);
#endif
    free(head);
    free(tail);
    free(argv);
    return ret;
}

#ifdef WIN32
/**
 * @brief Quotes an argument so that the C runtime of the child process reads it back unchanged.
 *
 * @return The allocated quoted argument, or NULL on failure.
 */
static char* bfx_quote_arg(const char* arg) {
    char*  quoted      = malloc(2 * strlen(arg) + 3);
    size_t len         = 0;
    size_t backslashes = 0;
    if (!quoted) {
        return NULL;
    }

    quoted[len++] = '"';
    for (; *arg; arg++) {
        if (*arg == '"') {
            // Backslashes before a quote are doubled, and the quote itself is escaped
            for (size_t i = 0; i <= backslashes; i++) {
                quoted[len++] = '\\';
            }
        }
        backslashes   = *arg == '\\' ? backslashes + 1 : 0;
        quoted[len++] = *arg;
    }
    for (size_t i = 0; i < backslashes; i++) {
        quoted[len++] = '\\';
    }
    quoted[len++] = '"';
    quoted[len]   = '\0';
    return quoted;
}
#endif

/**
 * @brief Runs a program, found on the PATH if necessary, and waits for it to finish.
 *
 * @param argv NULL-terminated argument vector, starting with the program name.
 * @return 0 if the program ran and exited successfully, or -1 otherwise.
 */
static int bfx_spawn(char** argv) {
#ifdef WIN32
    // _spawnvp() joins the arguments into one command line, so each must be quoted
    size_t argc = 0;
    while (argv[argc]) {
        argc++;
    }

    char** quoted = calloc(argc + 1, sizeof(char*));
    bool   ok     = quoted != NULL;
    for (size_t i = 0; ok && i < argc; i++) {
        ok = (quoted[i] = bfx_quote_arg(argv[i])) != NULL;
    }

    int ret = -1;
    if (ok) {
        intptr_t status = _spawnvp(_P_WAIT, argv[0], (const char* const*) quoted);
        if (status == -1) {
            fprintf(stderr,
                    "libbfx: Error: Cannot run compiler %s: %s\n",
                    argv[0],
                    strerror(errno));
        }
        ret = status ? -1 : 0;
    }

    for (size_t i = 0; quoted && i < argc; i++) {
        free(quoted[i]);
    }
    free(quoted);
    return ret;
#else
    pid_t pid = fork();
    if (pid == -1) {
        return -1;
    }
    if (pid == 0) {
        execvp(argv[0], argv);
        fprintf(stderr, "libbfx: Error: Cannot run compiler %s: %s\n", argv[0], strerror(errno));
        _exit(127);
    }

    int status;
    while (waitpid(pid, &status, 0) == -1) {
        if (errno != EINTR) {
            return -1;
        }
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : -1;
#endif
}
