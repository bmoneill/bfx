#include "bfx.h"
#include "langs/util.h"
#include "unity.h"

#include "util.c"

void setUp(void) {}
void tearDown(void) {}

void test_bfx_build_loops(void) {
    BFX         bfx;
    const char* program = "[-]";
    bfx.program         = (char*) program;
    bfx.program_len     = strlen(program);
    bfx.program_size    = strlen(program);

    BFX_Error ret       = bfx_build_loops(&bfx);

    TEST_ASSERT_EQUAL_INT(0, ret);
}

void test_bfx_build_loops_WithUnmatchedBrackets(void) {
    BFX         bfx;
    const char* program = "[-";
    bfx.program         = (char*) program;
    bfx.program_len     = strlen(program);
    bfx.program_size    = strlen(program);

    BFX_Error ret       = bfx_build_loops(&bfx);

    TEST_ASSERT_EQUAL_INT(BFX_SYNTAX_ERROR, ret);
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
