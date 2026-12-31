#include "unity.h"

#include <limits.h>

#include "interpret.h"
#include "langs/grin.h"
#include "langs/util.h"
#include "util.c"

#define GRIN_DATA ((BFX_GrinData*) bfx.lang_data)

BFX_GrinData data;
double       grin_tape[BFX_DEFAULT_TAPE_SIZE];
int          ret;

#define INITIALIZE(s)                                                                              \
    bfx.tape = NULL;                                                                               \
    initialize(s);                                                                                 \
    memset(&data, 0, sizeof(BFX_GrinData));                                                        \
    memset(grin_tape, 0, sizeof(grin_tape));                                                       \
    data.tape      = grin_tape;                                                                    \
    bfx.lang       = BFX_LANG_grin;                                                                \
    bfx.receiving  = true;                                                                         \
    bfx.lang_data  = (BFX_GrinData*) &data;                                                        \
    data.unit      = BFX_GRIN_RAD;                                                                 \
    data.precision = BFX_GRIN_DEFAULT_PRECISION;

#define EXECUTE(s)                                                                                 \
    INITIALIZE(s);                                                                                 \
    bfx_grin_run(&bfx);

void setUp(void) { memset(stdout_buffer, 0, BUFFER_LENGTH); }

void tearDown(void) {}

void test_bfx_op_grin_putchar_ascii(void) {
    INITIALIZE(".");
    GRIN_DATA->tape[0] = 'A';
    REDIRECT_STDOUT;
    ret = bfx_grin_run(&bfx);
    RESTORE_STDOUT;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
#ifndef WIN32
    TEST_ASSERT_EQUAL_STRING("A", stdout_buffer);
#endif
}

void test_bfx_op_grin_putchar_number(void) {
    INITIALIZE(":");
    GRIN_DATA->tape[0] = 42.0;
    REDIRECT_STDOUT;
    ret = bfx_grin_run(&bfx);
    RESTORE_STDOUT;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
#ifndef WIN32
    TEST_ASSERT_EQUAL_STRING("42.0000", stdout_buffer);
#endif
}

void test_bfx_op_grin_getchar_ascii(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    INITIALIZE(",");
    WRITE_TO_STDIN("A");
    ret = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL_INT('A', GRIN_DATA->tape[0]);
#endif
}

void test_bfx_op_grin_getchar_number(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    INITIALIZE(";");
    WRITE_TO_STDIN("42.5");
    ret = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL_INT(42.5, GRIN_DATA->tape[0]);
#endif
}

void test_bfx_op_grin_putchar_register_ascii(void) {
    INITIALIZE("'");
    GRIN_DATA->reg = 'A';
    REDIRECT_STDOUT;
    ret = bfx_grin_run(&bfx);
    RESTORE_STDOUT;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
#ifndef WIN32
    TEST_ASSERT_EQUAL_STRING("A", stdout_buffer);
#endif
}

void test_bfx_op_grin_putchar_register_number(void) {
    INITIALIZE("\"");
    GRIN_DATA->reg = 42.0;
    REDIRECT_STDOUT;
    ret = bfx_grin_run(&bfx);
    RESTORE_STDOUT;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
#ifndef WIN32
    TEST_ASSERT_EQUAL_STRING("42.0000", stdout_buffer);
#endif
}

void test_bfx_op_grin_add(void) {
    INITIALIZE("+");
    GRIN_DATA->tape[0] = 1.0;
    GRIN_DATA->reg     = 2.0;

    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(3.0, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_sub(void) {
    INITIALIZE("-");
    GRIN_DATA->tape[0] = 2.0;
    GRIN_DATA->reg     = 1.0;

    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(1.0, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_mul(void) {
    INITIALIZE("*");
    GRIN_DATA->tape[0] = 2.0;
    GRIN_DATA->reg     = 3.0;

    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(6.0, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_div(void) {
    INITIALIZE("/");
    GRIN_DATA->tape[0] = 6.0;
    GRIN_DATA->reg     = 3.0;

    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(2.0, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_exp(void) {
    INITIALIZE("^");
    GRIN_DATA->tape[0] = 5.0;
    GRIN_DATA->reg     = 2.0;

    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(25.0, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_store(void) {
    INITIALIZE("$");
    GRIN_DATA->tape[0] = 1.0;
    GRIN_DATA->reg     = 2.0;

    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(1.0, GRIN_DATA->reg);
}

void test_bfx_op_grin_load(void) {
    INITIALIZE("\\");
    GRIN_DATA->tape[0] = 1.0;
    GRIN_DATA->reg     = 2.0;

    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(2.0, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_swap(void) {
    INITIALIZE("~");
    GRIN_DATA->tape[0] = 1.0;
    GRIN_DATA->reg     = 2.0;

    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(2.0, GRIN_DATA->tape[0]);
    TEST_ASSERT_EQUAL(1.0, GRIN_DATA->reg);
}

void test_bfx_op_grin_zero(void) {
    INITIALIZE("=");
    GRIN_DATA->tape[0] = 1.0;

    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(0.0, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_zero_ptr(void) {
    INITIALIZE("_");
    GRIN_DATA->tape[1] = 5.0;
    GRIN_DATA->reg     = 1.0;

    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(0.0, GRIN_DATA->tape[1]);
}

void test_bfx_op_grin_mod(void) {
    INITIALIZE("%");
    GRIN_DATA->tape[0] = 5.0;
    GRIN_DATA->reg     = 2.0;

    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(1.0, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_round(void) {
    INITIALIZE("r");
    GRIN_DATA->tape[0] = 6.5;

    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(7.0, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_nand(void) {
    INITIALIZE("&");
    GRIN_DATA->tape[0] = 1.0;
    GRIN_DATA->reg     = 2.0;

    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(~(1 & 2), GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_or(void) {
    INITIALIZE("|");
    GRIN_DATA->tape[0] = 1.0;
    GRIN_DATA->reg     = 2.0;

    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(1 | 2, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_not(void) {
    INITIALIZE("!");
    GRIN_DATA->tape[0] = 1.0;

    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(~1, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_negate(void) {
    INITIALIZE("@");
    GRIN_DATA->tape[0] = 1.0;

    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(-1.0, GRIN_DATA->tape[0]);

    bfx.ip = 0;
    ret    = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(1.0, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_simplify(void) {
    INITIALIZE("?");

    GRIN_DATA->tape[0] = 10.5;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(1.0, GRIN_DATA->tape[0]);

    bfx.ip             = 0;
    GRIN_DATA->tape[0] = -10.5;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(-1.0, GRIN_DATA->tape[0]);

    bfx.ip             = 0;
    GRIN_DATA->tape[0] = -0.5;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(0.0, GRIN_DATA->tape[0]);

    bfx.ip             = 0;
    GRIN_DATA->tape[0] = 0.5;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(0.0, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_inc_t(void) {
    INITIALIZE("}");
    GRIN_DATA->tape[0] = 1.0;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(2.0, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_dec_t(void) {
    INITIALIZE("{");
    GRIN_DATA->tape[0] = 1.0;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(0.0, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_loops(void) {
    INITIALIZE("}}}[>}<{]")
    bfx_build_loops(&bfx);
    ret = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(0.0, GRIN_DATA->tape[0]);
    TEST_ASSERT_EQUAL(3.0, GRIN_DATA->tape[1]);
}

void test_bfx_op_grin_print(void) {
    INITIALIZE("(HELLO WORLD)");
    REDIRECT_STDOUT;
    ret = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    RESTORE_STDOUT;
#ifndef WIN32
    TEST_ASSERT_EQUAL_STRING("HELLO WORLD\n", stdout_buffer);
#endif
}

void test_bfx_op_grin_newline(void) {
    INITIALIZE(")");
    REDIRECT_STDOUT;
    ret = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    RESTORE_STDOUT;
#ifndef WIN32
    TEST_ASSERT_EQUAL_STRING("\n", stdout_buffer);
#endif
}

void test_bfx_op_grin_sin(void) {
    INITIALIZE("s");
    GRIN_DATA->tape[0] = 0.5;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(sin(0.5), GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_cos(void) {
    INITIALIZE("c");
    GRIN_DATA->tape[0] = 0.5;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(cos(0.5), GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_tan(void) {
    INITIALIZE("t");
    GRIN_DATA->tape[0] = 0.5;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(tan(0.5), GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_arcsin(void) {
    INITIALIZE("S");
    GRIN_DATA->tape[0] = 0.5;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(asin(0.5), GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_arccos(void) {
    INITIALIZE("C");
    GRIN_DATA->tape[0] = 0.5;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(acos(0.5), GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_arctan(void) {
    INITIALIZE("T");
    GRIN_DATA->tape[0] = 0.5;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(atan(0.5), GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_inv(void) {
    INITIALIZE("1");
    GRIN_DATA->tape[0] = 20.0;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(1 / 20.0, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_mod2(void) {
    INITIALIZE("2");
    GRIN_DATA->tape[0] = 20.0;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(fmod(20.0, 2), GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_e(void) {
    INITIALIZE("e");
    GRIN_DATA->tape[0] = 20.0;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(M_E, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_pi(void) {
    INITIALIZE("p");
    GRIN_DATA->tape[0] = 20.0;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(M_PI, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_ln(void) {
    INITIALIZE("l");
    GRIN_DATA->tape[0] = 20.0;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(log(20.0), GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_mean(void) {
    INITIALIZE("m");
    GRIN_DATA->tape[0] = 20.0;
    GRIN_DATA->reg     = 10.0;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL((20.0 + 10.0) / 2, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_sqrt(void) {
    INITIALIZE("q");
    GRIN_DATA->tape[0] = 20.0;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(sqrt(20.0), GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_log(void) {
    INITIALIZE("L");
    GRIN_DATA->tape[0] = 20.0;
    ret                = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(log10(20.0), GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_jump(void) {
    INITIALIZE("j");
    GRIN_DATA->reg = 20.0;
    ret            = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(20 + 1, bfx.ip);
}

void test_bfx_op_grin_toggle_deg_rad(void) {
    INITIALIZE("D");
    ret = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(BFX_GRIN_DEG, GRIN_DATA->unit);

    bfx.ip = 0;
    ret    = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(BFX_GRIN_RAD, GRIN_DATA->unit);
}

void test_bfx_op_grin_exit(void) {
    INITIALIZE("`{");
    ret = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(0.0, GRIN_DATA->tape[0]);

    bfx.ip = 0;
    ret    = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL(BFX_GRIN_RAD, GRIN_DATA->unit);
}

#define EXECUTE_DEGREES(s, value)                                                                  \
    INITIALIZE(s);                                                                                 \
    data.unit          = BFX_GRIN_DEG;                                                             \
    GRIN_DATA->tape[0] = value;                                                                    \
    ret                = bfx_grin_run(&bfx);                                                       \
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);

void test_bfx_op_grin_trig_WhereUnitIsDegrees(void) {
    {
        EXECUTE_DEGREES("s", 90.0);
        TEST_ASSERT_FLOAT_WITHIN(0.001, 1.0, GRIN_DATA->tape[0]);
    }
    {
        EXECUTE_DEGREES("c", 180.0);
        TEST_ASSERT_FLOAT_WITHIN(0.001, -1.0, GRIN_DATA->tape[0]);
    }
    {
        EXECUTE_DEGREES("t", 45.0);
        TEST_ASSERT_FLOAT_WITHIN(0.001, 1.0, GRIN_DATA->tape[0]);
    }
}

void test_bfx_op_grin_inverse_trig_WhereUnitIsDegrees(void) {
    {
        EXECUTE_DEGREES("S", 1.0);
        TEST_ASSERT_FLOAT_WITHIN(0.001, 90.0, GRIN_DATA->tape[0]);
    }
    {
        EXECUTE_DEGREES("C", 0.0);
        TEST_ASSERT_FLOAT_WITHIN(0.001, 90.0, GRIN_DATA->tape[0]);
    }
    {
        EXECUTE_DEGREES("T", 1.0);
        TEST_ASSERT_FLOAT_WITHIN(0.001, 45.0, GRIN_DATA->tape[0]);
    }
}

void test_bfx_op_grin_mod2_WhereUnitIsDegrees(void) {
    EXECUTE_DEGREES("2", 5.0);
    TEST_ASSERT_FLOAT_WITHIN(0.001, 1.0, GRIN_DATA->tape[0]);
}

void test_bfx_op_grin_getchar_number_WhereInputIsTooLong(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    char number[101] = { 0 };
    memset(number, '1', 100);

    INITIALIZE(";");
    WRITE_TO_STDIN(number);
    clearerr(stdin);
    ret = bfx_grin_run(&bfx);
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    // The first 63 digits are kept
    TEST_ASSERT_TRUE(GRIN_DATA->tape[0] > 1e62 && GRIN_DATA->tape[0] < 2e62);
#endif
}

void test_bfx_op_grin_zero_ptr_WhereRegisterIsOutOfRange(void) {
    INITIALIZE("_");
    GRIN_DATA->reg = 1e12;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_grin_run(&bfx));

    bfx.ip         = 0;
    GRIN_DATA->reg = -5.0;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_grin_run(&bfx));
}

void test_bfx_op_grin_jump_WhereRegisterIsHuge(void) {
    INITIALIZE("j{");
    GRIN_DATA->reg = 1e300;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_grin_run(&bfx));
    TEST_ASSERT_EQUAL(0.0, GRIN_DATA->tape[0]);
}

void test_bfx_grin_init_WhereTapeSizeIsAboveDefault(void) {
    initialize("}");
    bfx.tape      = NULL;
    bfx.lang      = BFX_LANG_grin;
    bfx.tape_size = BFX_DEFAULT_TAPE_SIZE + 10000;
    bfx.tp        = bfx.tape_size - 1;

    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_interpret(&bfx));
    TEST_ASSERT_EQUAL(1.0, GRIN_DATA->tape[bfx.tape_size - 1]);

    bfx_interpret_free(&bfx);
    TEST_ASSERT_NULL(bfx.lang_data);
}

void test_bfx_interpret_free_WhereLangDataHoldsFlags(void) {
    initialize("");
    bfx.lang      = BFX_LANG_grin;
    bfx.lang_data = calloc(1, sizeof(int));
    bfx.flags |= BFX_FLAG_LANG_DATA_FLAGS;

    bfx_interpret_free(&bfx);
    TEST_ASSERT_NULL(bfx.lang_data);
    TEST_ASSERT_FALSE(bfx.flags & BFX_FLAG_LANG_DATA_FLAGS);
}

void test_bfx_grin_init_WhereBracketIsUnmatched(void) {
    initialize("}[");
    bfx.tape = NULL;
    bfx.lang = BFX_LANG_grin;

    TEST_ASSERT_EQUAL_INT(BFX_SYNTAX_ERROR, bfx_interpret(&bfx));
    bfx_interpret_free(&bfx);
}

void test_bfx_grin_init_WhereBracketIsInPrintString(void) {
    initialize("([)}[{](])");
    bfx.tape             = NULL;
    bfx.lang             = BFX_LANG_grin;
    const char* original = bfx.program;

    REDIRECT_STDOUT;
    ret = bfx_interpret(&bfx);
    RESTORE_STDOUT;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL_INT(1, bfx.loops_len);
    TEST_ASSERT_EQUAL_PTR(original, bfx.program);
    bfx_interpret_free(&bfx);
}

void test_bfx_op_grin_getchar_ascii_WhereInputHasEnded(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    const int behaviors[]
        = { BFX_EOF_BEHAVIOR_ZERO, BFX_EOF_BEHAVIOR_DECREMENT, BFX_EOF_BEHAVIOR_UNCHANGED };
    const int expected[] = { 0, 4, 5 };
    for (int i = 0; i < 3; i++) {
        INITIALIZE(",");
        bfx.eof_behavior   = behaviors[i];
        GRIN_DATA->tape[0] = 5;
        WRITE_TO_STDIN("");
        TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_grin_run(&bfx));
        TEST_ASSERT_EQUAL_INT(expected[i], GRIN_DATA->tape[0]);
    }
#endif
}

void test_bfx_op_grin_getchar_number_WhereInputIsNegative(void) {
#ifdef WIN32
    TEST_IGNORE_MESSAGE(
        "Test not supported on Windows due to lack of support for redirecting stdin");
#else
    INITIALIZE(";>;>;");
    GRIN_DATA->tape[2] = 7;
    WRITE_TO_STDIN("-2.5\n3-\n-\n");
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, bfx_grin_run(&bfx));
    TEST_ASSERT_TRUE(GRIN_DATA->tape[0] == -2.5);
    TEST_ASSERT_TRUE(GRIN_DATA->tape[1] == 3);
#endif
}

void test_bfx_op_grin_integer_ops_WhereValuesDoNotFitInAnInt(void) {
    // Infinity, NaN and a huge value, built at run time from 1/0, sqrt(-1) and multiplication
    INITIALIZE("=1!>}@q|>}}}}}}}}}}$*********************************!.'");
    REDIRECT_STDOUT;
    ret = bfx_grin_run(&bfx);
    RESTORE_STDOUT;
    TEST_ASSERT_EQUAL_INT(BFX_SUCCESS, ret);
    TEST_ASSERT_EQUAL_INT(INT_MIN, GRIN_DATA->tape[0]);
    TEST_ASSERT_EQUAL_INT(0, GRIN_DATA->tape[1]);
    TEST_ASSERT_EQUAL_INT(INT_MIN, GRIN_DATA->tape[2]);
}
