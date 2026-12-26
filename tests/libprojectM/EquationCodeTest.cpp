#include <gtest/gtest.h>

#include <MilkdropPreset/EquationCode.hpp>

namespace EquationCode = libprojectM::MilkdropPreset::EquationCode;

namespace {

auto Evaluate(const char* code) -> double
{
    auto* const memory = projectm_eval_memory_buffer_create();
    auto* const context = projectm_eval_context_create(memory, nullptr);
    auto* const result = projectm_eval_context_register_variable(context, "a");
    auto* const compiled = EquationCode::Compile(context, code);
    EXPECT_NE(compiled, nullptr) << code;
    EquationCode::ResetLoopLimit();
    projectm_eval_code_execute(compiled);
    double const value = *result;
    projectm_eval_code_destroy(compiled);
    projectm_eval_context_destroy(context);
    projectm_eval_memory_buffer_destroy(memory);
    return value;
}

} // namespace

TEST(EquationCode, Loops)
{
    EXPECT_DOUBLE_EQ(Evaluate("loop(42, a = a + 1);"), 42.0);
    EXPECT_DOUBLE_EQ(Evaluate("loop(2.9, a = a + 1); loop(-1, a = a + 1); loop(0.5, a = a + 1);"), 2.0);
    EXPECT_DOUBLE_EQ(Evaluate("loop(100, loop(100, a = a + 1));"), 10000.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = 5; while(a = a - 1);"), 0.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = 1 + loop(3, 7);"), 8.0);
    EXPECT_DOUBLE_EQ(Evaluate("if(1, loop(3, a = a + 1; a = a + 1), 0);"), 6.0);
    EXPECT_DOUBLE_EQ(Evaluate("loop(2000000, a = a + 1);"), 1048576.0);
}

TEST(EquationCode, NestedLoopsEnd)
{
    EXPECT_TRUE(Evaluate("loop(1000000, loop(1000000, a = a + 1));") <= 10000000.0);
    EXPECT_TRUE(Evaluate("while(while(a = a + 1));") <= 10000001.0);
}
