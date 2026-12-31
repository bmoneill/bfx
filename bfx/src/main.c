/**
 * @file main.c
 * @brief brainfuck interpreter entry point
 * @author Ben O'Neill <ben@oneill.sh>
 *
 * @copyright Copyright (c) 2022-2026 Ben O'Neill <ben@oneill.sh>.
 * This work is released under the terms of the MIT License. See
 * LICENSE.
 */

#include "bfx.h"
#include "compile.h"
#include "interpret.h"
#include "langs/grin.h"

#include <ctype.h>
#include <errno.h>
#include <getopt.h>
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BRAINFORK_S "brainfork"
#define BRAINFUCK_S "brainfuck"
#define GRIN_S      "grin"
#define PBRAIN_S    "pbrain"
#define WEAVE_S     "weave"

#define EOF_BEHAVIOR_ZERO_S      "zero"
#define EOF_BEHAVIOR_DECREMENT_S "decrement"
#define EOF_BEHAVIOR_UNCHANGED_S "unchanged"

#define STDIN_CHUNK_SIZE 4096

static int          get_eof_behavior(const char*);
static BFX_Language get_language(const char*);
static int          load_stdin(BFX*);
static int          parse_int(const char*, int, int*);
static int          flush_stdout(void);
static void         print_help(const char*);
static void         print_usage(FILE*, const char*);
static void         print_version(const char*);

/**
 * @brief Long forms of the command-line options.
 */
static const struct option long_options[] = {
    { "help", no_argument, NULL, 'h' },
    { NULL, 0, NULL, 0 },
};

/**
 * @brief Entry point.
 */
int main(int argc, char* argv[]) {
    BFX   bfx;
    char* path        = NULL;
    char* output_path = NULL;
    bool  compile     = false;
    int   precision   = -1;
    int   tape_size   = BFX_DEFAULT_TAPE_SIZE;

    memset(&bfx, 0, sizeof(bfx));
    bfx.flags        = 0;
    bfx.receiving    = true;
    bfx.input_max    = BFX_DEFAULT_INPUT_MAX;
    bfx.tape_size    = BFX_DEFAULT_TAPE_SIZE;
    bfx.eof_behavior = BFX_DEFAULT_EOF_BEHAVIOR;
    bfx.lang         = BFX_LANG_brainfuck;

    int opt;
    while ((opt = getopt_long(argc, argv, "cDe:hil:o:P:rt:v", long_options, NULL)) != -1) {
        switch (opt) {
        case 'c':
            compile = true;
            break;
        case 'D':
            bfx.flags |= BFX_FLAG_DEGREES;
            break;
        case 'e':
            if ((bfx.eof_behavior = get_eof_behavior(optarg)) == -1) {
                print_usage(stderr, argv[0]);
                return EXIT_FAILURE;
            }
            break;
        case 'h':
            print_help(argv[0]);
            return flush_stdout() ? EXIT_FAILURE : EXIT_SUCCESS;
        case 'i':
            bfx.flags |= BFX_FLAG_SEPARATE_INPUT_AND_SOURCE;
            break;
        case 'l':
            bfx.lang = get_language(optarg);
            break;
        case 'o':
            output_path = optarg;
            break;
        case 'P':
            if (parse_int(optarg, 0, &precision)) {
                fprintf(stderr, "Error: Invalid precision '%s'.\n", optarg);
                print_usage(stderr, argv[0]);
                return EXIT_FAILURE;
            }
            break;
        case 'r':
            bfx.flags |= BFX_FLAG_REPL;
            break;
        case 't':
            if (parse_int(optarg, 1, &tape_size)) {
                fprintf(stderr, "Error: Invalid tape size '%s'.\n", optarg);
                print_usage(stderr, argv[0]);
                return EXIT_FAILURE;
            }
            bfx.tape_size = tape_size;
            break;
        case 'v':
            print_version(argv[0]);
            return EXIT_SUCCESS;
        default:
            print_usage(stderr, argv[0]);
            return EXIT_FAILURE;
        }
    }

    if (optind < argc) {
        path = argv[optind];
    }

    /**** Error checking *****/
    if (bfx.lang == BFX_LANG_UNKNOWN) {
        fprintf(stderr, "Error: Unknown language specified.\n");
        print_usage(stderr, argv[0]);
        return EXIT_FAILURE;
    }

    if (bfx.lang == BFX_LANG_weave && bfx.flags & BFX_FLAG_REPL) {
        fprintf(stderr, "Error: Weave language does not support REPL mode.\n");
        return EXIT_FAILURE;
    }

    if (bfx.lang == BFX_LANG_grin && bfx.flags & BFX_FLAG_SEPARATE_INPUT_AND_SOURCE) {
        fprintf(stderr, "Error: Grin language does not support separate input and source mode.\n");
        return EXIT_FAILURE;
    }

    if (!compile && bfx.flags & BFX_FLAG_REPL && path) {
        fprintf(stderr, "Error: REPL mode does not accept a path.\n");
        print_usage(stderr, argv[0]);
        return EXIT_FAILURE;
    }

    // The REPL reads its lines from standard input, so there is nothing to separate
    if (!compile && bfx.flags & BFX_FLAG_REPL && bfx.flags & BFX_FLAG_SEPARATE_INPUT_AND_SOURCE) {
        fprintf(stderr, "Error: REPL mode does not support separate input and source mode.\n");
        return EXIT_FAILURE;
    }

    // Only Grin reads a precision from lang_data; other languages use it for their own state.
    if (bfx.lang == BFX_LANG_grin && precision >= 0) {
        if (!(bfx.lang_data = malloc(sizeof(int)))) {
            fprintf(stderr, "Error: Cannot allocate memory for precision.\n");
            return EXIT_FAILURE;
        }
        ((int*) bfx.lang_data)[0] = precision;
        bfx.flags |= BFX_FLAG_LANG_DATA_FLAGS;
    }

    /*** Run ****/
    if (compile) {
        return bfx_compile(path, output_path, &bfx) ? EXIT_FAILURE : EXIT_SUCCESS;
    }

    if (bfx.lang != BFX_LANG_grin) {
        if (!(bfx.tape = calloc(bfx.tape_size, sizeof(uint8_t)))) {
            fprintf(stderr, "Error: Cannot allocate memory for the tape.\n");
            return EXIT_FAILURE;
        }
    }

    BFX_Error ret;
    if (bfx.flags & BFX_FLAG_REPL) {
        ret = bfx_run_repl(&bfx);
    } else if (path) {
        ret = bfx_run_file(path, &bfx);
    } else if (load_stdin(&bfx)) {
        ret = BFX_RUNTIME_ERROR;
    } else {
        ret = bfx_interpret(&bfx);
    }

    bfx_free(&bfx);
    if (flush_stdout()) {
        return EXIT_FAILURE;
    }
    return ret ? EXIT_FAILURE : EXIT_SUCCESS;
}

static BFX_Language get_language(const char* s) {
    const char* langs[6] = {
        [BFX_LANG_brainfork] = BRAINFORK_S, [BFX_LANG_brainfuck] = BRAINFUCK_S,
        [BFX_LANG_grin] = GRIN_S,           [BFX_LANG_pbrain] = PBRAIN_S,
        [BFX_LANG_weave] = WEAVE_S,
    };

    for (int i = 1; i < 6; i++) {
        if (!strcmp(s, langs[i])) {
            return i;
        }
    }
    return BFX_LANG_UNKNOWN;
}

static int get_eof_behavior(const char* s) {
    const char* eof_behavior[3] = {
        [BFX_EOF_BEHAVIOR_ZERO]      = EOF_BEHAVIOR_ZERO_S,
        [BFX_EOF_BEHAVIOR_DECREMENT] = EOF_BEHAVIOR_DECREMENT_S,
        [BFX_EOF_BEHAVIOR_UNCHANGED] = EOF_BEHAVIOR_UNCHANGED_S,
    };

    for (int i = 0; i < 3; i++) {
        if (!strcmp(s, eof_behavior[i])) {
            return i;
        }
    }
    return -1;
}

/**
 * @brief Loads source code from standard input.
 *
 * Standard input may be a pipe or terminal, so it is read in chunks into a growing buffer until
 * EOF. In separate input and source mode, everything after the first '!' is used as input.
 *
 * @param bfx Pointer to the BFX instance.
 *
 * @return Returns 0 on success, or 1 if an error occurs.
 */
static int load_stdin(BFX* bfx) {
    char*  program = NULL;
    size_t size    = 0;
    size_t len     = 0;
    size_t n;

    do {
        // Keep room for at least one chunk and the NUL terminator
        if (size - len <= STDIN_CHUNK_SIZE) {
            size      = size * 2 + STDIN_CHUNK_SIZE + 1;
            char* tmp = realloc(program, size);
            if (!tmp) {
                fprintf(stderr, "Error: Cannot allocate memory for program storage.\n");
                free(program);
                return 1;
            }
            program = tmp;
        }
        n = fread(program + len, 1, STDIN_CHUNK_SIZE, stdin);
        len += n;

        // Instructions are indexed with an int
        if (len > INT_MAX / 2) {
            fprintf(stderr, "Error: Source is too large.\n");
            free(program);
            return 1;
        }
    } while (n > 0);

    if (ferror(stdin)) {
        fprintf(stderr, "Error: Cannot read standard input.\n");
        free(program);
        return 1;
    }

    program[len]      = '\0';
    bfx->program      = program;
    bfx->program_len  = len;
    bfx->program_size = len;

    if (bfx->flags & BFX_FLAG_SEPARATE_INPUT_AND_SOURCE) {
        char* separator = memchr(program, '!', len);
        if (separator) {
            *separator       = '\0';
            bfx->program_len = separator - program;
            bfx->input_start = bfx->program_len + 1;
            bfx->input_ptr   = bfx->input_start;
            bfx->input_len   = len;
        }
    }

    return 0;
}

/**
 * @brief Flushes standard output and reports whether any of it could not be written.
 *
 * @return Returns 0 on success, or 1 if writing failed, for example because the disk is full.
 */
static int flush_stdout(void) {
    // Flushed first, so that the error indicator covers the buffered output too
    if (fflush(stdout) || ferror(stdout)) {
        fprintf(stderr, "Error: Cannot write to standard output.\n");
        return 1;
    }
    return 0;
}

/**
 * @brief Parses a decimal integer option argument.
 *
 * @param s The string to parse.
 * @param min The smallest accepted value, which must not be negative.
 * @param value Where to store the parsed value.
 *
 * @return Returns 0 on success, or 1 if s is not an integer between min and INT_MAX.
 */
static int parse_int(const char* s, int min, int* value) {
    // strtoul accepts leading whitespace and signs, so require a digit first
    if (!isdigit((unsigned char) s[0])) {
        return 1;
    }

    char* end;
    errno                = 0;
    unsigned long parsed = strtoul(s, &end, 10);
    if (errno || *end != '\0' || parsed < (unsigned long) min || parsed > INT_MAX) {
        return 1;
    }

    *value = (int) parsed;
    return 0;
}

/**
 * @brief Prints the usage message and a description of each option.
 *
 * @param argv0 The name of the program as it was invoked.
 */
static void print_help(const char* argv0) {
    print_usage(stdout, argv0);
    printf("\n"
           "If file is not specified, source code is read from standard input.\n"
           "\n"
           "Options:\n"
           "  -c               Compile the program to a native binary.\n"
           "  -D               Default to degrees instead of radians (Grin).\n"
           "  -e eof_behavior  Behavior on EOF: zero (default), decrement, or unchanged.\n"
           "  -h, --help       Print this help message.\n"
           "  -i               Separate code from input using '!' (not supported by Grin).\n"
           "  -l language      brainfork, brainfuck (default), grin, pbrain, or weave.\n"
           "  -o output_file   Output file for -c (default: ./a.out).\n"
           "  -P precision     Number of decimal places to print (Grin, default: %d).\n"
           "  -r               Run in interactive REPL mode (not supported by Weave).\n"
           "  -t tape_size     Size of the tape (default: %d).\n"
           "  -v               Print version information.\n",
           BFX_GRIN_DEFAULT_PRECISION,
           BFX_DEFAULT_TAPE_SIZE);
}

/**
 * @brief Prints the usage message for the program.
 *
 * @param stream The stream to print to.
 * @param argv0 The name of the program as it was invoked.
 */
static void print_usage(FILE* stream, const char* argv0) {
    fprintf(stream,
            "Usage: %s [-cDhirv] [-e eof_behavior] [-l language] [-o output_file] [-P "
            "precision] [-t tape_size] [file]\n",
            argv0);
}

static void print_version(const char* argv0) { fprintf(stderr, "%s %s\n", argv0, BFX_VERSION); }
