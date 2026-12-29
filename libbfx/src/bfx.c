/**
 * @file bfx.c
 * @brief Main logic for the brainfuck-like language interpreter/compiler.
 */

#include "bfx.h"

#include "interpret.h"
#include "langs/util.h"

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

static int bfx_check_blocks(const BFX*, size_t);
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
 * Lines are collected until all loops (and pbrain procedures) are closed. Input with mismatched
 * brackets is discarded, and an error does not end the session.
 *
 * @param bfx Pointer to the BFX instance. It is freed before returning.
 * @return BFX_SYNTAX_ERROR if the input ends inside a loop or procedure, BFX_SUCCESS if it ends
 *         otherwise, or another error code if memory allocation fails.
 */
BFX_Error bfx_run_repl(BFX* bfx) {
    char*  input;
    size_t block_start = 0; // Start of the input that has not been interpreted yet
    bfx->program_size  = bfx->input_max;
    bfx->program_len   = 0;
    bfx->ip            = 0;
    int ret            = BFX_SUCCESS;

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
        while (bfx->program_len >= bfx->program_size) {
            bfx->program_size *= 2;
            char* new_program = realloc(bfx->program, bfx->program_size);
            if (!new_program) {
                BFX_ERROR("Cannot reallocate memory for program storage.");
                free(input);
                bfx_free(bfx);
                return BFX_RUNTIME_ERROR;
            }
            bfx->program = new_program;
        }

        snprintf(bfx->program + prog_len_old, bfx->program_size - prog_len_old, "%s", input);

        int blocks = bfx_check_blocks(bfx, block_start);
        if (blocks > 0) {
            continue;
        }

        if (blocks < 0) {
            // Report the error, then remove the bad input before any of it runs
            bfx_build_loops(bfx);
            bfx->program_len = block_start;
        } else {
            // Errors are reported by the interpreter and do not end the session
            bfx_interpret(bfx);
        }
        bfx->ip     = bfx->program_len;
        block_start = bfx->program_len;
    }

    // Input ended inside a loop or procedure
    if (block_start < bfx->program_len) {
        if (!(ret = bfx_build_loops(bfx))) {
            BFX_ERROR("Expected ')'");
            ret = BFX_SYNTAX_ERROR;
        }
    }

    free(input);
    input = NULL;
    bfx_free(bfx);
    return ret;
}

/**
 * @brief Checks whether the loops and pbrain procedures in part of a program are closed.
 *
 * @param bfx Pointer to the BFX instance.
 * @param start Index of the program to start checking from.
 *
 * @return Returns 1 if more input is needed to close a block, -1 if there is an unmatched ']'
 *         (which further input cannot fix), or 0 otherwise.
 */
static int bfx_check_blocks(const BFX* bfx, size_t start) {
    size_t depth        = 0;
    bool   in_procedure = false;

    for (size_t i = start; i < bfx->program_len; i++) {
        if (bfx->program[i] == '[') {
            depth++;
        } else if (bfx->program[i] == ']') {
            if (depth == 0) {
                return -1;
            }
            depth--;
        } else if (bfx->program[i] == '(' && bfx->lang == BFX_LANG_grin) {
            // Brackets in a print string are not loops
            while (i + 1 < bfx->program_len && bfx->program[i] != ')') {
                i++;
            }
        } else if (bfx->program[i] == '(' && bfx->lang == BFX_LANG_pbrain) {
            in_procedure = true;
        } else if (bfx->program[i] == ')') {
            in_procedure = false;
        }
    }

    return depth > 0 || in_procedure;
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
