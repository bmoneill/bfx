#include "bfx.h"
#include "langs/util.h"
#include "unity.h"

#include "util.c"

void setUp(void) {}
void tearDown(void) {}

void test_bfx_build_loops(void) {
    BFX         bfx     = { 0 };
    const char* program = "[-]";
    bfx.program         = (char*) program;
    bfx.program_len     = strlen(program);
    bfx.program_size    = strlen(program);

    BFX_Error ret       = bfx_build_loops(&bfx);

    TEST_ASSERT_EQUAL_INT(0, ret);
    free(bfx.loops);
    free(bfx.jumps);
}

void test_bfx_build_loops_WithUnmatchedBrackets(void) {
    BFX         bfx     = { 0 };
    const char* program = "[-";
    bfx.program         = (char*) program;
    bfx.program_len     = strlen(program);
    bfx.program_size    = strlen(program);

    BFX_Error ret       = bfx_build_loops(&bfx);

    TEST_ASSERT_EQUAL_INT(BFX_SYNTAX_ERROR, ret);
    free(bfx.loops);
    free(bfx.jumps);
}

void test_bfx_build_loops_WithMoreLoopsThanInitialSize(void) {
    BFX    bfx   = { 0 };
    size_t count = BFX_INITIAL_LOOP_SIZE * 2 + 1;
    bfx.program  = malloc(count * 2);
    for (size_t i = 0; i < count; i++) {
        bfx.program[i * 2]     = '[';
        bfx.program[i * 2 + 1] = ']';
    }
    bfx.program_len = count * 2;

    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_build_loops(&bfx));
    TEST_ASSERT_EQUAL_INT(count, bfx.loops_len);
    TEST_ASSERT_EQUAL_INT((count - 1) * 2, bfx.loops[count - 1].start.idx);
    free(bfx.program);
    free(bfx.loops);
    free(bfx.jumps);
}

void test_bfx_build_loops_ReusesLoopArray(void) {
    BFX         bfx     = { 0 };
    const char* program = "[-]";
    bfx.program         = (char*) program;
    bfx.program_len     = strlen(program);

    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_build_loops(&bfx));
    BFX_Block* loops = bfx.loops;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_build_loops(&bfx));

    TEST_ASSERT_EQUAL_PTR(loops, bfx.loops);
    TEST_ASSERT_EQUAL_INT(1, bfx.loops_len);
    free(bfx.loops);
    free(bfx.jumps);
}

void test_bfx_build_loops_WithDeeplyNestedLoops(void) {
    BFX    bfx     = { 0 };
    size_t depth   = BFX_INITIAL_LOOP_SIZE + 1;
    char*  program = malloc(depth * 2);
    TEST_ASSERT_NOT_NULL(program);
    memset(program, '[', depth);
    memset(program + depth, ']', depth);
    bfx.program     = program;
    bfx.program_len = depth * 2;

    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_build_loops(&bfx));
    TEST_ASSERT_EQUAL_INT(depth, bfx.loops_len);
    TEST_ASSERT_EQUAL_INT(depth * 2 - 1, bfx_find_loop(&bfx)->end.idx);
    free(program);
    free(bfx.loops);
    free(bfx.jumps);
}

void test_bfx_find_loop(void) {
    BFX         bfx     = { 0 };
    const char* program = "+[-]";
    bfx.program         = (char*) program;
    bfx.program_len     = strlen(program);

    TEST_ASSERT_NULL(bfx_find_loop(&bfx)); // Loops are not built yet
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_build_loops(&bfx));
    TEST_ASSERT_NULL(bfx_find_loop(&bfx)); // Not a bracket
    bfx.ip = 1;
    TEST_ASSERT_EQUAL_INT(3, bfx_find_loop(&bfx)->end.idx);
    bfx.ip = 3;
    TEST_ASSERT_EQUAL_INT(1, bfx_find_loop(&bfx)->start.idx);
    bfx.ip = 4;
    TEST_ASSERT_NULL(bfx_find_loop(&bfx)); // Past the end of the program
    free(bfx.loops);
    free(bfx.jumps);
}

static int       op_count;

static BFX_Error count_op(BFX* bfx, BFX_FileIndex* index) {
    op_count++;
    return BFX_SUCCESS;
}

void test_bfx_parse_ops_WithNonASCIIBytes(void) {
    BFX_Error (*ops[128])(BFX*, BFX_FileIndex*) = { ['+'] = count_op };
    BFX         bfx                             = { 0 };
    const char* program                         = "\x80+\xc3\xa9+\xff";
    bfx.program                                 = (char*) program;
    bfx.program_len                             = strlen(program);
    op_count                                    = 0;

    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_parse_ops(&bfx, ops));
    TEST_ASSERT_EQUAL_INT(2, op_count);
}

static int       op_line;
static int       op_line_idx;

static BFX_Error record_op(BFX* bfx, BFX_FileIndex* index) {
    op_line     = index->line;
    op_line_idx = index->line_idx;
    return BFX_SUCCESS;
}

static BFX_Error jump_op(BFX* bfx, BFX_FileIndex* index) {
    bfx->ip = 5;
    return BFX_SUCCESS;
}

void test_bfx_parse_ops_WhereAnOpJumps(void) {
    BFX_Error (*ops[128])(BFX*, BFX_FileIndex*) = { ['j'] = jump_op, ['x'] = record_op };
    BFX         bfx                             = { 0 };
    const char* program                         = "j\n\n\n ..x";
    bfx.program                                 = (char*) program;
    bfx.program_len                             = strlen(program);

    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_parse_ops(&bfx, ops));
    TEST_ASSERT_EQUAL_INT(4, op_line);
    TEST_ASSERT_EQUAL_INT(4, op_line_idx);
}

void test_bfx_parse_ops_WhereExecutionStartsPartWayThrough(void) {
    BFX_Error (*ops[128])(BFX*, BFX_FileIndex*) = { ['x'] = record_op };
    BFX         bfx                             = { 0 };
    const char* program                         = "..\n..x";
    bfx.program                                 = (char*) program;
    bfx.program_len                             = strlen(program);
    bfx.ip                                      = 4;

    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_parse_ops(&bfx, ops));
    TEST_ASSERT_EQUAL_INT(2, op_line);
    TEST_ASSERT_EQUAL_INT(3, op_line_idx);
}
