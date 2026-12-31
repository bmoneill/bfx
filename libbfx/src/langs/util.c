/**
 * @file langs/util.c
 * @brief Language-independent utility functions.
 */
#include "util.h"
#include "bfx.h"

#include <string.h>

/**
 * @brief Builds the loop structure for the BFX instance.
 *
 * This function scans the BFX program and constructs the necessary
 * data structures to efficiently handle loop constructs ('[' and ']').
 * It ensures that matching brackets are correctly paired, allowing for
 * proper execution flow during interpretation.
 *
 * @param bfx The BFX instance to build loops for.
 * @return BFX_SUCCESS, BFX_SYNTAX_ERROR for unmatched brackets,
 *         or BFX_OUT_OF_MEMORY_ERROR if an allocation fails.
 *
 * @note The loop array is grown as needed and reused by later calls, so `bfx->loops` must be
 *       NULL or a heap allocation of `bfx->loops_size` entries. `bfx->jumps` must be NULL or a
 *       heap allocation, and is resized to match the program.
 */
BFX_Error bfx_build_loops(BFX* bfx) {
    BFX_FileIndex* stack      = malloc(sizeof(BFX_FileIndex) * BFX_INITIAL_LOOP_SIZE);
    int            stack_top  = 0;
    int            stack_size = BFX_INITIAL_LOOP_SIZE;
    int            line       = 1;
    int            line_idx   = 0;
    bfx->loops_len            = 0;

    if (!bfx->loops) {
        bfx->loops_size = BFX_INITIAL_LOOP_SIZE;
        bfx->loops      = malloc(sizeof(BFX_Block) * bfx->loops_size);
    }

    if (!stack || !bfx->loops) {
        BFX_ERROR("Cannot allocate memory for loop storage.");
        free(stack);
        return BFX_OUT_OF_MEMORY_ERROR;
    }

    // One entry per character, so that a jump does not have to search the loop array
    int* jumps = realloc(bfx->jumps, sizeof(int) * (bfx->program_len + 1));
    if (!jumps) {
        BFX_ERROR("Cannot allocate memory for loop storage.");
        free(stack);
        return BFX_OUT_OF_MEMORY_ERROR;
    }
    bfx->jumps     = jumps;
    bfx->jumps_len = bfx->program_len;
    memset(jumps, -1, sizeof(int) * (bfx->program_len + 1)); // -1 means no block

    for (size_t i = 0; i < bfx->program_len; i++) {
        line_idx++;
        if (bfx->program[i] == '[') {
            if (stack_top >= stack_size) {
                stack_size *= 2;
                BFX_FileIndex* new_stack = realloc(stack, sizeof(BFX_FileIndex) * stack_size);
                if (!new_stack) {
                    BFX_ERROR("Cannot reallocate memory for loop storage.");
                    free(stack);
                    return BFX_OUT_OF_MEMORY_ERROR;
                }
                stack = new_stack;
            }
            stack[stack_top].idx      = i;
            stack[stack_top].line     = line;
            stack[stack_top].line_idx = line_idx;
            stack_top++;
        } else if (bfx->program[i] == ']') {
            if (stack_top <= 0) {
                fprintf(stderr,
                        "libbfx: Error (%d,%d): Unmatched closing bracket ']'.\n",
                        line,
                        line_idx);
                free(stack);
                return BFX_SYNTAX_ERROR;
            }
            if (bfx->loops_len >= bfx->loops_size) {
                size_t     new_size = bfx->loops_size ? bfx->loops_size * 2 : BFX_INITIAL_LOOP_SIZE;
                BFX_Block* new_loops = realloc(bfx->loops, sizeof(BFX_Block) * new_size);
                if (!new_loops) {
                    BFX_ERROR("Cannot reallocate memory for loop storage.");
                    free(stack);
                    return BFX_OUT_OF_MEMORY_ERROR;
                }
                bfx->loops      = new_loops;
                bfx->loops_size = new_size;
            }
            BFX_FileIndex start                     = stack[--stack_top];
            bfx->loops[bfx->loops_len].start        = start;
            bfx->loops[bfx->loops_len].end.idx      = i;
            bfx->loops[bfx->loops_len].end.line     = line;
            bfx->loops[bfx->loops_len].end.line_idx = line_idx;
            jumps[start.idx]                        = bfx->loops_len;
            jumps[i]                                = bfx->loops_len;
            bfx->loops_len++;
        } else if (bfx->program[i] == '\n') {
            line++;
            line_idx = 0;
        }
    }

    free(stack);

    if (stack_top != 0) {
        fprintf(stderr, "libbfx: Error (%d,%d): Unmatched opening bracket '['.\n", line, line_idx);
        return BFX_SYNTAX_ERROR;
    }

    return BFX_SUCCESS;
}

/**
 * @brief Sets the line and column of an index to those of a position in the program.
 *
 * @param bfx The BFX instance holding the program.
 * @param index Index to update.
 * @param ip Position in the program. Positions past the end are treated as the last character.
 */
static void bfx_locate(const BFX* bfx, BFX_FileIndex* index, size_t ip) {
    index->line     = 1;
    index->line_idx = 0;
    for (size_t i = 0; i <= ip && i < bfx->program_len; i++) {
        if (bfx->program[i] == '\n') {
            index->line++;
            index->line_idx = 0;
        } else {
            index->line_idx++;
        }
    }
}

/**
 * @brief Executes operations on the BFX instance.
 *
 * @param bfx The BFX instance to run
 * @param ops Operation map
 * @return Error code
 */
BFX_Error bfx_parse_ops(BFX* bfx, BFX_Error (*ops[128])(BFX*, BFX_FileIndex*)) {
    BFX_FileIndex idx;
    idx.idx      = 0;
    idx.line_idx = 0;
    idx.line     = 1;

    // Execution may start part way through, as in the REPL or a forked thread
    if (bfx->ip > 0) {
        bfx_locate(bfx, &idx, bfx->ip - 1);
    }

    while ((size_t) bfx->ip < bfx->program_len) {
        if (bfx->program[bfx->ip] == '\n') {
            idx.line++;
            idx.line_idx = 0;
        } else {
            idx.line_idx++;
        }

        // Non-ASCII bytes are never instructions, and would index outside of the map
        unsigned char op = (unsigned char) bfx->program[bfx->ip];
        if (op < 128 && ops[op]) {
            int           ip     = bfx->ip;
            BFX_FileIndex before = idx;
            int           ret    = ops[op](bfx, &idx);
            switch (ret) {
            case BFX_SUCCESS:
                // Loops update the position themselves. Other jumps, such as procedure
                // calls and print strings, only move the instruction pointer.
                if (bfx->ip != ip && idx.line == before.line && idx.line_idx == before.line_idx) {
                    bfx_locate(bfx, &idx, bfx->ip);
                }
                break;
            case BFX_SYNTAX_ERROR:
                fprintf(stderr, "libbfx: Error (%d,%d): Syntax error.\n", idx.line, idx.line_idx);
                return ret;
            case BFX_OUT_OF_MEMORY_ERROR:
                fprintf(stderr,
                        "libbfx: Error (%d,%d): Out of memory error.\n",
                        idx.line,
                        idx.line_idx);
                return ret;
            case BFX_STACK_OVERFLOW_ERROR:
                fprintf(stderr,
                        "libbfx: Error (%d,%d): Stack overflow error.\n",
                        idx.line,
                        idx.line_idx);
                return ret;
            case BFX_STACK_UNDERFLOW_ERROR:
                fprintf(stderr,
                        "libbfx: Error (%d,%d): Stack underflow error.\n",
                        idx.line,
                        idx.line_idx);
                return ret;
            default:
                fprintf(stderr, "libbfx: Error (%d,%d): Unknown error.\n", idx.line, idx.line_idx);
                return ret;
            }
        }
        bfx->ip++;
    }
    return BFX_SUCCESS;
}
