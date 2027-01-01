#include <gtest/gtest.h>

#include <MilkdropPreset/EquationCompiler.hpp>

namespace EquationCompiler = libprojectM::MilkdropPreset::EquationCompiler;

namespace {

auto Evaluate(const char* code) -> double
{
    auto* const memory = projectm_eval_memory_buffer_create();
    auto* const context = projectm_eval_context_create(memory, nullptr);
    auto* const result = projectm_eval_context_register_variable(context, "a");
    auto* const compiled = EquationCompiler::Compile(context, code);
    EXPECT_NE(compiled, nullptr) << code;
    EquationCompiler::ResetLoopLimit();
    projectm_eval_code_execute(compiled);
    double const value = *result;
    projectm_eval_code_destroy(compiled);
    projectm_eval_context_destroy(context);
    projectm_eval_memory_buffer_destroy(memory);
    return value;
}

} // namespace

TEST(EquationCompiler, Loops)
{
    EXPECT_DOUBLE_EQ(Evaluate("loop(42, a = a + 1);"), 42.0);
    EXPECT_DOUBLE_EQ(Evaluate("loop(2.9, a = a + 1); loop(-1, a = a + 1); loop(0.5, a = a + 1);"), 2.0);
    EXPECT_DOUBLE_EQ(Evaluate("loop(100, loop(100, a = a + 1));"), 10000.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = 5; while(a = a - 1);"), 0.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = 1 + loop(3, 7);"), 8.0);
    EXPECT_DOUBLE_EQ(Evaluate("if(1, loop(3, a = a + 1; a = a + 1), 0);"), 6.0);
    EXPECT_DOUBLE_EQ(Evaluate("loop(2000000, a = a + 1);"), 1048576.0);
}

TEST(EquationCompiler, NestedLoopsEnd)
{
    EXPECT_TRUE(Evaluate("loop(1000000, loop(1000000, a = a + 1));") <= 10000000.0);
    EXPECT_TRUE(Evaluate("while(while(a = a + 1));") <= 10000001.0);
}

TEST(EquationCompiler, Modulo)
{
    EXPECT_DOUBLE_EQ(Evaluate("a = 7.9 % 4;"), 3.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = -7; a = a % 4;"), 3.0);
    EXPECT_DOUBLE_EQ(Evaluate("b = 7; a = -b % 4;"), -3.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = -7.9; a %= 4;"), 3.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = 7; b = -4.9; a = a % b;"), 3.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = -0.5; a = a % 3;"), 0.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = 100000 * 30000; a = a % 7;"), 2.0); // Counts as 2^31.
    EXPECT_DOUBLE_EQ(Evaluate("a = 17; a %= 5;"), 2.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = 17 % 0.5;"), 0.0);

    // The smallest number and -1 stopped the program, already when compiling constants.
    EXPECT_DOUBLE_EQ(Evaluate("a = 1e300 % -1;"), 0.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = -1e300; b = -1; a = a % b;"), 0.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = 1e300; a %= -1;"), 0.0);
}

TEST(EquationCompiler, If)
{
    EXPECT_DOUBLE_EQ(Evaluate("a = if(1, 5, 6);"), 5.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = if(0, 5, 6);"), 6.0);
    EXPECT_DOUBLE_EQ(Evaluate("b = -1; a = if(b, 5, 6);"), 5.0);
    EXPECT_DOUBLE_EQ(Evaluate("b = 0.000011; a = if(b, 5, 6);"), 5.0);
    EXPECT_DOUBLE_EQ(Evaluate("b = 0.000009; a = if(b, 5, 6);"), 6.0);
    EXPECT_DOUBLE_EQ(Evaluate("b = -0.000009; a = b ? 5 : 6;"), 6.0);

    // Only one side is calculated, and the result can be assigned to.
    EXPECT_DOUBLE_EQ(Evaluate("if(1, 0, a = 5);"), 0.0);
    EXPECT_DOUBLE_EQ(Evaluate("if(1, a, b) = 9;"), 9.0);
}

TEST(EquationCompiler, Division)
{
    EXPECT_DOUBLE_EQ(Evaluate("a = 7 / 2;"), 3.5);
    EXPECT_DOUBLE_EQ(Evaluate("a = 9; a /= 4;"), 2.25);

    // The expression library returned zero for these.
    EXPECT_DOUBLE_EQ(Evaluate("b = 0.000003; a = 0.000006 / b;"), 2.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = -0.000006; a /= 0.000003;"), -2.0);
    EXPECT_NEAR(Evaluate("b = 0.0000001; a = pow(b, 1.81) / pow(b, 1.8);"), 0.8511, 0.0001);

    EXPECT_DOUBLE_EQ(Evaluate("a = 5; b = 0; a = a / b;"), 0.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = 5; a /= 0;"), 0.0);
    EXPECT_DOUBLE_EQ(Evaluate("b = 1e-300; a = 1e300 / b;"), 0.0);
}

TEST(EquationCompiler, MemoryFunctions)
{
    EXPECT_DOUBLE_EQ(Evaluate("memset(10, 5, 3); memcpy(20, 11, 2); a = megabuf(20) + megabuf(21) + megabuf(22);"), 10.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = memset(10, 5, 3);"), 10.0);
    // This took about an hour.
    EXPECT_DOUBLE_EQ(Evaluate("loop(1000000, memset(0, 1, 8388608)); loop(1000000, memcpy(0, 1, 8388607)); a = 1;"), 1.0);
}
