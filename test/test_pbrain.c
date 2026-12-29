#include "bfx.h"
#include "unity.h"

#include "interpret.h"
#include "langs/pbrain.h"
#include "util.c"

int  ret;

void setUp(void) { memset(stdout_buffer, 0, BUFFER_LENGTH); }

void tearDown(void) {}

void test_bfx_op_pbrain_procedures(void) {
    // Make a procedure with identifier 1 that prints a newline and call it,
    // then add 2 and print again.
    initialize("+([-]++++++++++.): ++.");
    bfx.lang = BFX_LANG_pbrain;

    REDIRECT_STDOUT;
    ret = bfx_interpret(&bfx);
    RESTORE_STDOUT;
    TEST_ASSERT_EQUAL_INT(0, ret);
#ifndef WIN32
    TEST_ASSERT_EQUAL_INT(10, stdout_buffer[0]);
    TEST_ASSERT_EQUAL_INT(12, stdout_buffer[1]);
#endif
}

void test_bfx_op_pbrain_procedures_nested(void) {
    // Make a procedure with identifier 1 that prints a newline.
    // Make a procedure with identifier 2 that calls procedure 1,
    // adds 1, and prints again. Call procedure 2.
    initialize("+([-]++++++++++.) +([-]+:+.):");
    bfx.lang = BFX_LANG_pbrain;

    REDIRECT_STDOUT;
    ret = bfx_interpret(&bfx);
    RESTORE_STDOUT;
    TEST_ASSERT_EQUAL_INT(0, ret);
#ifndef WIN32
    TEST_ASSERT_EQUAL_INT(10, stdout_buffer[0]);
    TEST_ASSERT_EQUAL_INT(11, stdout_buffer[1]);
#endif
}

void test_bfx_op_pbrain_procedures_stack_overflow(void) {
    // Two procedures that call each other recursively.
    initialize("+([-]++:)   +([-]+:)   :");
    bfx.lang = BFX_LANG_pbrain;

    int ret  = bfx_interpret(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_STACK_OVERFLOW_ERROR, ret);
}

void test_bfx_op_pbrain_procedures_stack_underflow(void) {
    initialize(")");
    bfx.lang = BFX_LANG_pbrain;

    int ret  = bfx_interpret(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_STACK_UNDERFLOW_ERROR, ret);
}

void test_bfx_op_pbrain_procedures_self_recursion(void) {
    initialize("+(:):");
    bfx.lang = BFX_LANG_pbrain;

    TEST_ASSERT_EQUAL_INT(BFX_STACK_OVERFLOW_ERROR, bfx_interpret(&bfx));
}

// Builds a chain of procedures that each call the next one, then calls the first
static void initialize_call_chain(int depth) {
    char chain[BUFFER_LENGTH] = { 0 };
    for (int i = 1; i < depth; i++) {
        strcat(chain, "+(+:)");
    }
    strcat(chain, "+()[-]+:");
    initialize(chain);
    bfx.lang = BFX_LANG_pbrain;
}

void test_bfx_op_pbrain_call_WhereStackIsFull(void) {
    initialize_call_chain(BFX_PBRAIN_STACK_SIZE);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_interpret(&bfx));
}

void test_bfx_op_pbrain_call_WhereStackIsOverflowed(void) {
    initialize_call_chain(BFX_PBRAIN_STACK_SIZE + 1);
    TEST_ASSERT_EQUAL_INT(BFX_STACK_OVERFLOW_ERROR, bfx_interpret(&bfx));
}

void test_bfx_op_pbrain_start_procedure_WhereThereAreTooManyProcedures(void) {
    char procedures[BUFFER_LENGTH] = { 0 };
    for (int i = 0; i < BFX_PBRAIN_MAX_PROCEDURES; i++) {
        strcat(procedures, "()");
    }
    initialize(procedures);
    bfx.lang = BFX_LANG_pbrain;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_interpret(&bfx));

    strcat(procedures, "()");
    initialize(procedures);
    bfx.lang = BFX_LANG_pbrain;
    TEST_ASSERT_EQUAL_INT(BFX_STACK_OVERFLOW_ERROR, bfx_interpret(&bfx));
}

void test_bfx_op_pbrain_call_WhereIdentifierIsAbove127(void) {
    initialize("---(+):");
    bfx.lang = BFX_LANG_pbrain;

    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_interpret(&bfx));
    TEST_ASSERT_EQUAL_INT(254, bfx.tape[0]);
}

void test_bfx_interpret_WhereProcedureWasDefinedInAPreviousRun(void) {
    // Like the REPL, append to the program and interpret again
    initialize("+(+)");
    bfx.lang = BFX_LANG_pbrain;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_interpret(&bfx));

    bfx.program[bfx.program_len++] = ':';
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_interpret(&bfx));
    TEST_ASSERT_EQUAL_INT(2, bfx.tape[0]);

    bfx_interpret_free(&bfx);
    TEST_ASSERT_NULL(bfx.lang_data);
}

void test_bfx_op_pbrain_call_WhereAPreviousRunOverflowed(void) {
    // Procedure 1 recurses forever and procedure 2 increments the cell
    initialize("+(:)+(+)-:");
    bfx.lang = BFX_LANG_pbrain;
    TEST_ASSERT_EQUAL_INT(BFX_STACK_OVERFLOW_ERROR, bfx_interpret(&bfx));

    // Like a REPL that carries on: skip the failed input, then call procedure 2
    bfx.ip = bfx.program_len;
    strcat(bfx.program, "+:");
    bfx.program_len += 2;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_interpret(&bfx));
    TEST_ASSERT_EQUAL_INT(3, bfx.tape[0]);
    bfx_interpret_free(&bfx);
}
