/**
 * @file bfx.c
 * @brief Main logic for the brainfuck-like language interpreter/compiler.
 */

#include "bfx.h"

#include "interpret.h"

#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief Initial size of the program buffer when loading a file.
 */
#define BFX_INITIAL_FILE_SIZE 4096

static int bfx_load_file(BFX*, const char*);

/**
 * @brief Initializes a BFX instance with default settings.
 *
 * The instance is zeroed, set to interpret BFX_DEFAULT_LANG with the default maximum input size
 * and EOF behavior, marked as receiving input, and given a zeroed tape of BFX_DEFAULT_TAPE_SIZE
 * cells. Any setting may be changed afterwards. To change the tape size, free `tape`, allocate a
 * new one and update `tape_size`. Release the instance with bfx_free().
 *
 * @param bfx Pointer to the BFX instance. Memory it already refers to is not freed.
 * @return BFX_SUCCESS, BFX_RUNTIME_ERROR if bfx is NULL,
 *         or BFX_OUT_OF_MEMORY_ERROR if the tape cannot be allocated.
 */
BFX_Error bfx_init(BFX* bfx) {
    if (!bfx) {
        return BFX_RUNTIME_ERROR;
    }

    memset(bfx, 0, sizeof(BFX));
    bfx->receiving    = true;
    bfx->tape_size    = BFX_DEFAULT_TAPE_SIZE;
    bfx->input_max    = BFX_DEFAULT_INPUT_MAX;
    bfx->eof_behavior = BFX_DEFAULT_EOF_BEHAVIOR;
    bfx->lang         = BFX_DEFAULT_LANG;

    if (!(bfx->tape = calloc(bfx->tape_size, sizeof(uint8_t)))) {
        BFX_ERROR("Cannot allocate memory for the tape.");
        return BFX_OUT_OF_MEMORY_ERROR;
    }

    return BFX_SUCCESS;
}

/**
 * @brief Frees the memory allocated for the BFX instance.
 *
 * This function frees the memory allocated for the BFX instance, including the program buffer,
 * tape buffer, and loop buffer. It does not free the BFX instance itself.
 *
 * @param bfx Pointer to the BFX instance.
 */
void bfx_free(BFX* bfx) {
    if (bfx) {
        if (bfx->program) {
            free(bfx->program);
            bfx->program = NULL;
        }
        if (bfx->tape) {
            free(bfx->tape);
            bfx->tape = NULL;
        }
        if (bfx->loops) {
            free(bfx->loops);
            bfx->loops = NULL;
        }
    }
}

/**
 * @brief Runs the program loaded from a file.
 *
 * This function builds the loop structure for the BFX instance,
 * then iterates through the program instructions, interpreting each one
 * until the end of the program is reached.
 * @return BFX_Error The error code indicating the result of the operation.
 */
BFX_Error bfx_run_file(const char* path, BFX* bfx) {
    if (!bfx || !path || bfx_load_file(bfx, path)) {
        return BFX_RUNTIME_ERROR;
    }
    return bfx_interpret(bfx);
}

/**
 * @brief Runs the BFX interpreter in REPL (Read-Eval-Print Loop) mode.
 *
 * This function continuously reads input from the user, appends it to the program,
 * and interprets the instructions until the user terminates the program.
 */
BFX_Error bfx_run_repl(BFX* bfx) {
    char* input;
    bfx->program_size = bfx->input_max;
    int ret           = BFX_SUCCESS;

    if (!(bfx->program = (char*) malloc(bfx->program_size + 1))
        || !(input = (char*) malloc(bfx->program_size + 1))) {
        BFX_ERROR("Cannot allocate memory for program storage.");
        return BFX_RUNTIME_ERROR;
    }

    while (1) {
        printf("> ");
        if (!fgets(input, bfx->input_max, stdin)) {
            break;
        }

        size_t prog_len_old = bfx->program_len;
        bfx->program_len += strlen(input);
        if (bfx->program_len > bfx->program_size) {
            bfx->program_size *= 2;
            if (!(bfx->program = realloc(bfx->program, bfx->program_size))) {
                BFX_ERROR("Cannot reallocate memory for program storage.");
                return BFX_RUNTIME_ERROR;
            }
        }

        snprintf(bfx->program + prog_len_old, bfx->program_size - prog_len_old, "%s", input);

        ret = bfx_interpret(bfx);
        if (ret) {
            break;
        }
    }

    free(input);
    input = NULL;
    bfx_free(bfx);
    return ret;
}

/**
 * @brief Loads source code from a file.
 *
 * This function opens the specified file, reads its contents into a dynamically allocated buffer,
 * and stores the program length. The file is read in chunks, so pipes are supported. If the file
 * cannot be opened or read, or memory allocation fails, it prints an error message and returns a
 * non-zero value to indicate failure.
 *
 * @param bfx Pointer to the BFX instance.
 * @param path The path to the source file.
 *
 * @return Returns 0 on success, or 1 if an error occurs (e.g., file not found, memory allocation failure).
 *
 * @note The program is expected to be in plain text format, with compatible instructions.
 *       The function allocates memory for the program and reads the entire file into this buffer.
 *       The caller is responsible for freeing the allocated memory.
 */
static int bfx_load_file(BFX* bfx, const char* path) {
    FILE* f;
    if (!(f = fopen(path, "r"))) {
        fprintf(stderr, "Error: Cannot open file %s for reading.\n", path);
        return 1;
    }

    char*  program = NULL;
    size_t size    = 0;
    size_t len     = 0;
    do {
        if (len == size) {
            // Instructions are indexed with an int
            if (size >= INT_MAX / 2) {
                fprintf(stderr, "Error: File %s is too large.\n", path);
                free(program);
                fclose(f);
                return 1;
            }

            size             = size ? size * 2 : BFX_INITIAL_FILE_SIZE;
            char* new_buffer = realloc(program, size + 1);
            if (!new_buffer) {
                fprintf(stderr, "Error: Cannot allocate memory for program storage.\n");
                free(program);
                fclose(f);
                return 1;
            }
            program = new_buffer;
        }
        len += fread(program + len, 1, size - len, f);
    } while (!feof(f) && !ferror(f));

    if (ferror(f)) {
        fprintf(stderr, "Error: Cannot read file %s: %s.\n", path, strerror(errno));
        free(program);
        fclose(f);
        return 1;
    }
    fclose(f);

    program[len]      = '\0';
    bfx->program      = program;
    bfx->program_len  = len;
    bfx->program_size = len;

    if (bfx->flags & BFX_FLAG_SEPARATE_INPUT_AND_SOURCE) {
        for (size_t i = 0; i < bfx->program_len; i++) {
            if (bfx->program[i] == '!') {
                bfx->input_start = i + 1;
                bfx->input_ptr   = bfx->input_start;
                bfx->input_len   = bfx->program_len;
                bfx->program[i]  = '\0';
                bfx->program_len = i;
            }
        }
    }

    return 0;
}
