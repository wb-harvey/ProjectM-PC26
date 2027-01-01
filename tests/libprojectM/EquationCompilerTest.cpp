#include <gtest/gtest.h>

#include <MilkdropPreset/EquationCompiler.hpp>

#include <cmath>
#include <limits>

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
}

TEST(EquationCompiler, DivisionByZero)
{
    // The result stays infinite or NaN until it is stored with "=".
    EXPECT_DOUBLE_EQ(Evaluate("a = 7; a = 1.5 - 0.2 / b;"), 0.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = 3 + 0 / b;"), 0.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = min(1 / b, 7);"), 7.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = max(-1 / b, -7);"), -7.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = if(1 / b, 1, 2);"), 1.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = if(0 / b, 1, 2);"), 2.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = 1 / (1 / b) + 3;"), 3.0);
    EXPECT_DOUBLE_EQ(Evaluate("c = 5; c /= b; a = min(c, 7);"), 7.0);
    EXPECT_DOUBLE_EQ(Evaluate("c = 5; c /= b; c = c + 1; a = c + 2;"), 2.0);
    EXPECT_DOUBLE_EQ(Evaluate("megabuf(5) = 1 / b; a = megabuf(5) + 1;"), 1.0);

    EXPECT_DOUBLE_EQ(Evaluate("a = 1 + pow(b, -1);"), 0.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = min(pow(b, -1), 7);"), 7.0);
    EXPECT_DOUBLE_EQ(Evaluate("c = -2; a = 1 + pow(c, 0.5);"), 0.0);
    EXPECT_NEAR(Evaluate("c = 0.000001; a = pow(c, -1);"), 1000000.0, 0.001);
}

TEST(EquationCompiler, FunctionsOutOfRange)
{
    EXPECT_NEAR(Evaluate("a = log(10);"), 2.302585093, 1e-9);
    EXPECT_NEAR(Evaluate("a = log10(1000);"), 3.0, 1e-9);
    EXPECT_NEAR(Evaluate("a = asin(1);"), 1.570796327, 1e-9);
    EXPECT_NEAR(Evaluate("a = acos(-1);"), 3.141592654, 1e-9);

    // The expression library returned zero, so all of these were 7. The result stays infinite or NaN until it is stored
    // with "=".
    EXPECT_DOUBLE_EQ(Evaluate("a = 7 + log(b);"), 0.0);
    EXPECT_DOUBLE_EQ(Evaluate("b = -1; a = 7 + log(b);"), 0.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = 7 + log10(b);"), 0.0);
    EXPECT_DOUBLE_EQ(Evaluate("b = -1; a = 7 + log10(b);"), 0.0);
    EXPECT_DOUBLE_EQ(Evaluate("b = 2; a = 7 + asin(b);"), 0.0);
    EXPECT_DOUBLE_EQ(Evaluate("b = -2; a = 7 + acos(b);"), 0.0);

    EXPECT_DOUBLE_EQ(Evaluate("a = max(log(b), -7);"), -7.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = max(log10(b), -7);"), -7.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = 3 + 1 / log(b);"), 3.0);
}

TEST(EquationCompiler, LargeNumbers)
{
    // Too large results are not infinite, so they are stored.
    constexpr double largest = std::numeric_limits<double>::max();
    EXPECT_DOUBLE_EQ(Evaluate("b = 1000; a = exp(b);"), largest);
    EXPECT_DOUBLE_EQ(Evaluate("b = 10; a = pow(b, 400);"), largest);
    EXPECT_DOUBLE_EQ(Evaluate("b = -1e200; a = sqr(b);"), largest);
    EXPECT_DOUBLE_EQ(Evaluate("b = -10; a = b ^ 401;"), -largest);
    EXPECT_DOUBLE_EQ(Evaluate("a = 1; loop(2000, a = a * 2);"), largest);
    EXPECT_DOUBLE_EQ(Evaluate("a = 1; loop(2000, a *= 2); a = a;"), largest);
    EXPECT_DOUBLE_EQ(Evaluate("a = 1; loop(2000, a = a + a);"), largest);
    EXPECT_DOUBLE_EQ(Evaluate("a = -1; loop(2000, b = a; a += b); a = a;"), -largest);
    EXPECT_DOUBLE_EQ(Evaluate("a = -1; loop(2000, a = a - (0 - a));"), -largest);
    EXPECT_DOUBLE_EQ(Evaluate("a = 1; loop(2000, a = a / 0.5);"), largest);
}

TEST(EquationCompiler, SinglePrecision)
{
    // Results have 24 bits, and the rest is cut off. Compared exactly, without the tolerance of EXPECT_DOUBLE_EQ.
    double const step = std::ldexp(1.0, -23); // Between 1 and the next larger number.
    double const below = 1.0 - step / 2;      // The next smaller number.
    EXPECT_EQ(Evaluate("a = 1 / 3;"), 11184810.0 / 33554432.0);
    EXPECT_EQ(Evaluate("a = -1 / 3;"), -11184810.0 / 33554432.0);
    EXPECT_EQ(Evaluate("a = 2; a /= -3;"), -11184810.0 / 16777216.0);
    EXPECT_EQ(Evaluate("a = sqrt(2);"), 11863283.0 / 8388608.0);
    EXPECT_EQ(Evaluate("a = sqrt(-9);"), 3.0);
    EXPECT_EQ(Evaluate("a = sqr(1 + 1 / 8388608);"), 1.0 + 2 * step);
    EXPECT_EQ(Evaluate("a = 16777216; a = a + 1;"), 16777216.0);
    EXPECT_EQ(Evaluate("a = 16777216; a += 3;"), 16777218.0);

    // The exact result is a little smaller than the 53-bit one, which is a 24-bit number.
    EXPECT_EQ(Evaluate("a = 1 - pow(2, -60);"), below);
    EXPECT_EQ(Evaluate("a = pow(2, -60) - 1;"), -below);
    EXPECT_EQ(Evaluate("a = -1; a += pow(2, -60);"), -below);
    EXPECT_EQ(Evaluate("a = 1 + pow(2, -60);"), 1.0);
    EXPECT_EQ(Evaluate("b = 0.99999999999999989; c = 1.0000000000000002; a = b * c;"), 1.0);
    EXPECT_EQ(Evaluate("b = 1.0000000000000002; c = 0.99999999999999978; a = b * c;"), below);
    EXPECT_EQ(Evaluate("b = 1.0000000000000002; c = -0.99999999999999978; a = b * c;"), -below);
    EXPECT_EQ(Evaluate("b = 0.1; a = 1 / b;"), 10.0 - 8 * step);
    EXPECT_EQ(Evaluate("b = -0.1; a = 1 / b;"), 8 * step - 10.0);
    EXPECT_EQ(Evaluate("b = 1.5624999999999998; a = sqrt(b);"), 1.25 - step);

    // Values which are only stored or returned by other functions keep 53 bits.
    EXPECT_EQ(Evaluate("a = 0.1;"), 0.1);
    EXPECT_EQ(Evaluate("b = 0.1; a = max(b, 0);"), 0.1);
    EXPECT_EQ(Evaluate("b = 0.1; a = -b;"), -0.1);

    // The rounding adds up.
    EXPECT_LT(Evaluate("loop(100000, a = a + 0.0001);"), 9.999);
}

TEST(EquationCompiler, MemoryFunctions)
{
    EXPECT_DOUBLE_EQ(Evaluate("memset(10, 5, 3); memcpy(20, 11, 2); a = megabuf(20) + megabuf(21) + megabuf(22);"), 10.0);
    EXPECT_DOUBLE_EQ(Evaluate("a = memset(10, 5, 3);"), 10.0);
    // This took about an hour.
    EXPECT_DOUBLE_EQ(Evaluate("loop(1000000, memset(0, 1, 8388608)); loop(1000000, memcpy(0, 1, 8388607)); a = 1;"), 1.0);
}
