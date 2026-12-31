/**
 * @file bfx.c
 * @brief Main logic for the brainfuck-like language interpreter/compiler.
 */

#include "bfx.h"

#include "interpret.h"
#include "langs/grin.h"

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

static int bfx_check_blocks(const BFX*, size_t, bool);
static int bfx_load_file(BFX*, const char*);
static int bfx_read_line(BFX*);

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
 * tape buffer, loop buffer, and language-specific data. It does not free the BFX instance itself.
 *
 * @param bfx Pointer to the BFX instance.
 */
void bfx_free(BFX* bfx) {
    if (bfx) {
        bfx_interpret_free(bfx);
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
        free(bfx->jumps);
        bfx->jumps = NULL;
    }
}

/**
 * @brief Runs the program loaded from a file.
 *
 * It may be called again on the same instance. The new program replaces the old one and its
 * pbrain procedures, while the tape and tape pointer carry over.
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
    size_t block_start = 0; // Start of the input that has not been interpreted yet
    bfx->program_size  = bfx->input_max ? bfx->input_max : BFX_DEFAULT_INPUT_MAX;
    bfx->program_len   = 0;
    bfx->ip            = 0;
    int ret            = BFX_SUCCESS;

    // Grin print strings end with their line here, which the interpreter also needs to know
    bfx->flags |= BFX_FLAG_REPL;

    if (!(bfx->program = (char*) malloc(bfx->program_size))) {
        BFX_ERROR("Cannot allocate memory for program storage.");
        return BFX_RUNTIME_ERROR;
    }

    while (1) {
        printf("> ");
        int status = bfx_read_line(bfx);
        if (status < 0) {
            bfx_free(bfx);
            return BFX_RUNTIME_ERROR;
        }
        if (!status) {
            break;
        }

        int blocks = bfx_check_blocks(bfx, block_start, false);
        if (blocks > 0) {
            continue;
        }

        if (blocks < 0) {
            // Remove the bad input before any of it runs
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
        bfx_check_blocks(bfx, block_start, true);
        ret = BFX_SYNTAX_ERROR;
    }

    bfx_free(bfx);
    return ret;
}

/**
 * @brief Appends one line of standard input to the program, growing it as needed.
 *
 * Lines of any length are read whole, so that a long line is never run in parts.
 *
 * @param bfx Pointer to the BFX instance.
 * @return 1 if anything was read, 0 at the end of input, or -1 if memory allocation fails.
 */
static int bfx_read_line(BFX* bfx) {
    size_t start = bfx->program_len;
    int    c;

    do {
        if ((c = getchar()) == EOF) {
            break;
        }

        // Keep room for the NUL terminator
        if (bfx->program_len + 1 >= bfx->program_size) {
            char* new_program = realloc(bfx->program, bfx->program_size * 2 + 1);
            if (!new_program) {
                BFX_ERROR("Cannot reallocate memory for program storage.");
                return -1;
            }
            bfx->program      = new_program;
            bfx->program_size = bfx->program_size * 2 + 1;
        }
        bfx->program[bfx->program_len++] = (char) c;
    } while (c != '\n');

    bfx->program[bfx->program_len] = '\0';
    return bfx->program_len > start;
}

/**
 * @brief Checks whether the loops and pbrain procedures in part of a program are closed.
 *
 * An unmatched ']' is reported, as is an unclosed block if there is no more input to close it.
 *
 * @param bfx Pointer to the BFX instance.
 * @param start Index of the program to start checking from.
 * @param at_end Whether the input has ended.
 *
 * @return Returns 1 if more input is needed to close a block, -1 if there is an unmatched ']'
 *         (which further input cannot fix), or 0 otherwise.
 */
static int bfx_check_blocks(const BFX* bfx, size_t start, bool at_end) {
    size_t depth        = 0;
    bool   in_procedure = false;
    bool   in_string    = false;
    int    line         = 1;
    int    line_idx     = 0;

    for (size_t i = 0; i < bfx->program_len; i++) {
        char c = bfx->program[i];
        line_idx++;
        if (c == '\n') {
            line++;
            line_idx = 0;
        }

        if (i < start) {
            continue; // Already checked, only needed for the line number
        }

        if (in_string) {
            // Brackets in a Grin print string are not loops
            in_string = bfx_grin_string_continues(bfx, c);
        } else if (c == '[') {
            depth++;
        } else if (c == ']') {
            if (depth == 0) {
                fprintf(stderr,
                        "libbfx: Error (%d,%d): Unmatched closing bracket ']'.\n",
                        line,
                        line_idx);
                return -1;
            }
            depth--;
        } else if (c == '(') {
            in_string    = bfx->lang == BFX_LANG_grin;
            in_procedure = bfx->lang == BFX_LANG_pbrain;
        } else if (c == ')') {
            in_procedure = false;
        }
    }

    if (at_end && depth > 0) {
        fprintf(stderr, "libbfx: Error (%d,%d): Unmatched opening bracket '['.\n", line, line_idx);
    } else if (at_end && in_procedure) {
        BFX_ERROR("Expected ')'");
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

    // Replace any program loaded earlier. The tape and tape pointer carry over.
    if (bfx->program) {
        free(bfx->program);
        bfx->ip          = 0;
        bfx->input_start = 0;
        bfx->input_ptr   = 0;
        bfx->input_len   = 0;
        bfx->receiving   = true;

        // pbrain procedures point into the old program
        if (bfx->lang == BFX_LANG_pbrain && !(bfx->flags & BFX_FLAG_LANG_DATA_FLAGS)) {
            bfx_interpret_free(bfx);
        }
    }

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
