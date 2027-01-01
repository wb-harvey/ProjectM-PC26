#include "EquationCompiler.hpp"

extern "C" {
#include <projectm-eval/CompilerTypes.h>
#include <projectm-eval/MemoryBuffer.h>
#include <projectm-eval/TreeFunctions.h>
}

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

namespace libprojectM {
namespace MilkdropPreset {
namespace EquationCompiler {

namespace {

constexpr int MaxLoopIterations{1048576};           //!< Limit for a single loop, same as in the expression library.
constexpr uint32_t MaxIterationsPerFrame{10000000}; //!< Limit for all loops together. No preset can use that many smoothly.
constexpr PRJM_EVAL_F CloseFactor{0.00001f};        //!< Smaller values count as zero, same as in the expression library.

constexpr PRJM_EVAL_F MemorySize{8388608};           //!< Number of elements in megabuf and gmegabuf.
constexpr uint32_t MemoryElementsPerIteration{32};  //!< memset() and memcpy() are faster than a loop.

thread_local uint32_t iterationsLeft{MaxIterationsPerFrame};

auto UseIterations(uint32_t count) -> bool
{
    if (iterationsLeft < count)
    {
        iterationsLeft = 0;
        return false;
    }
    iterationsLeft -= count;
    return true;
}

/**
 * @brief Replaces prjm_eval_func_execute_loop().
 */
void ExecuteLoop(prjm_eval_exptreenode* node, PRJM_EVAL_F** result)
{
    node->value = 0;
    PRJM_EVAL_F* value = &node->value;
    node->args[0]->func(node->args[0], &value);

    // Also false for NaN.
    int const count = *value >= 1 ? static_cast<int>(std::fmin(*value, MaxLoopIterations)) : 0;
    for (int i = 0; i < count && UseIterations(1); i++)
    {
        node->value = 0;
        value = &node->value;
        node->args[1]->func(node->args[1], &value);
    }

    *result = value;
}

/**
 * @brief Replaces prjm_eval_func_execute_while().
 */
void ExecuteWhile(prjm_eval_exptreenode* node, PRJM_EVAL_F** result)
{
    node->value = 0;
    PRJM_EVAL_F* value = &node->value;
    int count{MaxLoopIterations};
    do
    {
        node->args[0]->func(node->args[0], &value);
    } while (std::fabs(*value) > CloseFactor && --count > 0 && UseIterations(1));

    *result = value;
}

/**
 * @brief Converts a number to a whole number without its sign, as MilkDrop does for the remainder.
 *
 * Decimals are cut off. Numbers too large for a signed 32-bit number, and NaN, become 2^31.
 */
auto Magnitude(PRJM_EVAL_F value) -> uint32_t
{
    constexpr uint32_t TooLarge{0x80000000U};
    auto const magnitude = std::fabs(value);
    return magnitude < static_cast<PRJM_EVAL_F>(TooLarge) ? static_cast<uint32_t>(magnitude) : TooLarge;
}

/**
 * @brief Replaces prjm_eval_func_if(), also used for the ?: operator.
 *
 * In the expression library, only zero is false here. In MilkDrop, all values close to zero are, as in its other
 * logical functions. NaN is false, too.
 */
void ExecuteIf(prjm_eval_exptreenode* node, PRJM_EVAL_F** result)
{
    PRJM_EVAL_F conditionValue{};
    PRJM_EVAL_F* condition = &conditionValue;
    node->args[0]->func(node->args[0], &condition);

    auto* const branch = node->args[std::fabs(*condition) >= CloseFactor ? 1 : 2];
    branch->func(branch, result);
}

/**
 * @brief Calculates the remainder of two whole numbers.
 *
 * MilkDrop ignores the signs of both numbers, so the result is never negative. The expression library keeps the sign of
 * the first one.
 */
auto Remainder(PRJM_EVAL_F value, PRJM_EVAL_F divisor) -> PRJM_EVAL_F
{
    auto const integerDivisor = Magnitude(divisor);
    return integerDivisor != 0 ? static_cast<PRJM_EVAL_F>(Magnitude(value) % integerDivisor) : 0;
}

/**
 * @brief Replaces prjm_eval_func_mod().
 */
void ExecuteModulo(prjm_eval_exptreenode* node, PRJM_EVAL_F** result)
{
    PRJM_EVAL_F values[2]{};
    PRJM_EVAL_F* value = &values[0];
    PRJM_EVAL_F* divisor = &values[1];
    node->args[0]->func(node->args[0], &value);
    node->args[1]->func(node->args[1], &divisor);

    // MilkDrop calculates "-a % b" as "-(a % b)". The expression library applies the minus first.
    auto const remainder = Remainder(*value, *divisor);
    **result = node->args[0]->func == prjm_eval_func_neg ? -remainder : remainder;
}

/**
 * @brief Replaces prjm_eval_func_mod_op().
 */
void ExecuteModuloAssignment(prjm_eval_exptreenode* node, PRJM_EVAL_F** result)
{
    PRJM_EVAL_F divisorValue{};
    PRJM_EVAL_F* divisor = &divisorValue;
    node->args[0]->func(node->args[0], result);
    node->args[1]->func(node->args[1], &divisor);

    **result = Remainder(**result, *divisor);
}

/**
 * @brief Replaces prjm_eval_func_set(), the = operator.
 *
 * MilkDrop stores zero if the value is infinite, NaN or too small for a normal number. Other operators and functions keep
 * these values.
 */
void ExecuteAssignment(prjm_eval_exptreenode* node, PRJM_EVAL_F** result)
{
    PRJM_EVAL_F assignedValue{};
    PRJM_EVAL_F* value = &assignedValue;
    node->args[0]->func(node->args[0], result);
    node->args[1]->func(node->args[1], &value);

    **result = std::isnormal(*value) ? *value : 0;
}

/**
 * @brief Cuts a result down to 24 bits, as in MilkDrop 2.
 *
 * MilkDrop 2 is a 32-bit program. Direct3D 9 switches the processor to 24-bit results there, and the expression library to
 * cutting off instead of rounding. Variables still have 53 bits, so this only applies to calculated values. Presets which
 * add up small steps, often hundreds per frame, look different with exact results.
 *
 * @param value The result, rounded to the nearest 53-bit number.
 * @param error Returns the sign of the difference between the exact result and the value. Only called if the value has no
 *              more than 24 bits, as it could have been rounded up to it.
 */
template<typename Error>
auto CutToSinglePrecision(PRJM_EVAL_F value, Error error) -> PRJM_EVAL_F
{
    static_assert(sizeof(PRJM_EVAL_F) == sizeof(uint64_t), "Equations must use double precision.");
    constexpr uint64_t LowestBit{uint64_t{1} << 29};

    if (value == 0 || !std::isfinite(value))
    {
        return value;
    }

    uint64_t bits{};
    std::memcpy(&bits, &value, sizeof(bits));
    if ((bits & (LowestBit - 1)) != 0)
    {
        bits &= ~(LowestBit - 1);
    }
    else
    {
        auto const difference = error();
        if (value > 0 ? difference < 0 : difference > 0)
        {
            bits -= LowestBit;
        }
    }
    std::memcpy(&value, &bits, sizeof(bits));
    return value;
}

auto Add(PRJM_EVAL_F left, PRJM_EVAL_F right) -> PRJM_EVAL_F
{
    auto const sum = left + right;
    return CutToSinglePrecision(sum, [=] {
        auto const rightPart = sum - left;
        return (left - (sum - rightPart)) + (right - rightPart);
    });
}

/**
 * @brief Calculates with two values.
 *
 * Results which are too large stay at the largest number, as in MilkDrop. Only values which are infinite by themselves are
 * infinite, such as 1 / 0. The difference matters for the = operator.
 */
template<typename Operation>
auto Calculate(PRJM_EVAL_F left, PRJM_EVAL_F right) -> PRJM_EVAL_F
{
    auto const value = Operation::Apply(left, right);
    if (std::isinf(value) && std::isfinite(left) && std::isfinite(right) && !Operation::DividesByZero(left, right))
    {
        return std::copysign(std::numeric_limits<PRJM_EVAL_F>::max(), value);
    }
    return value;
}

struct Operation
{
    static auto DividesByZero(PRJM_EVAL_F /*left*/, PRJM_EVAL_F /*right*/) -> bool { return false; }
};

struct Addition : Operation
{
    static auto Apply(PRJM_EVAL_F left, PRJM_EVAL_F right) -> PRJM_EVAL_F { return Add(left, right); }
};

struct Subtraction : Operation
{
    static auto Apply(PRJM_EVAL_F left, PRJM_EVAL_F right) -> PRJM_EVAL_F { return Add(left, -right); }
};

struct Multiplication : Operation
{
    static auto Apply(PRJM_EVAL_F left, PRJM_EVAL_F right) -> PRJM_EVAL_F
    {
        auto const product = left * right;
        return CutToSinglePrecision(product, [=] { return std::fma(left, right, -product); });
    }
};

/**
 * The expression library returns zero for all divisors close to zero. MilkDrop divides by them, and presets rely on it with
 * quiet spectrum values. Dividing by zero gives an infinite value or NaN for the rest of the expression, so "a = 1 - 1 / 0"
 * stores 0, not 1.
 */
struct Division
{
    static auto Apply(PRJM_EVAL_F left, PRJM_EVAL_F right) -> PRJM_EVAL_F
    {
        auto const quotient = left / right;
        return CutToSinglePrecision(quotient, [=] {
            auto const remainder = std::fma(-quotient, right, left);
            return right < 0 ? -remainder : remainder;
        });
    }
    static auto DividesByZero(PRJM_EVAL_F /*left*/, PRJM_EVAL_F right) -> bool { return right == 0; }
};

/**
 * Negative powers divide, so the same applies to them.
 */
struct Power
{
    static auto Apply(PRJM_EVAL_F left, PRJM_EVAL_F right) -> PRJM_EVAL_F { return std::pow(left, right); }
    static auto DividesByZero(PRJM_EVAL_F left, PRJM_EVAL_F /*right*/) -> bool { return left == 0; }
};

/**
 * @brief Replaces the functions for +, -, *, / and ^.
 */
template<typename Operation>
void ExecuteOperator(prjm_eval_exptreenode* node, PRJM_EVAL_F** result)
{
    PRJM_EVAL_F values[2]{};
    PRJM_EVAL_F* left = &values[0];
    PRJM_EVAL_F* right = &values[1];
    node->args[0]->func(node->args[0], &left);
    node->args[1]->func(node->args[1], &right);

    **result = Calculate<Operation>(*left, *right);
}

/**
 * @brief Replaces the functions for +=, -=, *=, /= and ^=.
 */
template<typename Operation>
void ExecuteAssignmentOperator(prjm_eval_exptreenode* node, PRJM_EVAL_F** result)
{
    PRJM_EVAL_F rightValue{};
    PRJM_EVAL_F* right = &rightValue;
    node->args[0]->func(node->args[0], result);
    node->args[1]->func(node->args[1], &right);

    **result = Calculate<Operation>(**result, *right);
}

/**
 * @brief Replaces prjm_eval_func_exp().
 */
void ExecuteExponential(prjm_eval_exptreenode* node, PRJM_EVAL_F** result)
{
    PRJM_EVAL_F exponentValue{};
    PRJM_EVAL_F* exponent = &exponentValue;
    node->args[0]->func(node->args[0], &exponent);

    auto const value = std::exp(*exponent);
    **result = std::isinf(value) && std::isfinite(*exponent) ? std::numeric_limits<PRJM_EVAL_F>::max() : value;
}

/**
 * @brief Replaces prjm_eval_func_sqr().
 */
void ExecuteSquare(prjm_eval_exptreenode* node, PRJM_EVAL_F** result)
{
    PRJM_EVAL_F baseValue{};
    PRJM_EVAL_F* base = &baseValue;
    node->args[0]->func(node->args[0], &base);

    **result = Calculate<Multiplication>(*base, *base);
}

/**
 * @brief Replaces prjm_eval_func_sqrt(). The sign is ignored, as in the expression library and in MilkDrop.
 */
void ExecuteSquareRoot(prjm_eval_exptreenode* node, PRJM_EVAL_F** result)
{
    PRJM_EVAL_F squareValue{};
    PRJM_EVAL_F* square = &squareValue;
    node->args[0]->func(node->args[0], &square);

    auto const magnitude = std::fabs(*square);
    auto const root = std::sqrt(magnitude);
    **result = CutToSinglePrecision(root, [=] { return std::fma(-root, root, magnitude); });
}

/**
 * @brief Replaces the functions for log(), log10(), asin() and acos().
 *
 * The expression library returns zero for values outside of their range, such as log(0) or asin(2). In MilkDrop, the result
 * is infinite or NaN for the rest of the expression, so "a = 1 + log(0)" stores 0, not 1.
 */
template<PRJM_EVAL_F (*Function)(PRJM_EVAL_F)>
void ExecuteFunction(prjm_eval_exptreenode* node, PRJM_EVAL_F** result)
{
    PRJM_EVAL_F argumentValue{};
    PRJM_EVAL_F* argument = &argumentValue;
    node->args[0]->func(node->args[0], &argument);

    **result = Function(*argument);
}

/**
 * @brief Evaluates the arguments of memset() and memcpy(), and counts the elements as loop iterations.
 * @return false if there are no iterations left.
 */
auto EvaluateMemoryArguments(prjm_eval_exptreenode* node, PRJM_EVAL_F** first, PRJM_EVAL_F** second, PRJM_EVAL_F** count) -> bool
{
    node->args[0]->func(node->args[0], first);
    node->args[1]->func(node->args[1], second);
    node->args[2]->func(node->args[2], count);

    // Also zero for NaN.
    auto const elements = **count >= 1 ? std::fmin(**count, MemorySize) : 0;
    return UseIterations(1 + static_cast<uint32_t>(elements) / MemoryElementsPerIteration);
}

/**
 * @brief Replaces prjm_eval_func_memset().
 */
void ExecuteMemset(prjm_eval_exptreenode* node, PRJM_EVAL_F** result)
{
    PRJM_EVAL_F values[2]{};
    node->value = 0;
    PRJM_EVAL_F* destination = &node->value;
    PRJM_EVAL_F* value = &values[0];
    PRJM_EVAL_F* count = &values[1];

    *result = EvaluateMemoryArguments(node, &destination, &value, &count)
                  ? prjm_eval_memory_set(node->memory_buffer, destination, value, count)
                  : destination;
}

/**
 * @brief Replaces prjm_eval_func_memcpy().
 */
void ExecuteMemcpy(prjm_eval_exptreenode* node, PRJM_EVAL_F** result)
{
    PRJM_EVAL_F values[2]{};
    node->value = 0;
    PRJM_EVAL_F* destination = &node->value;
    PRJM_EVAL_F* source = &values[0];
    PRJM_EVAL_F* count = &values[1];

    *result = EvaluateMemoryArguments(node, &destination, &source, &count)
                  ? prjm_eval_memory_copy(node->memory_buffer, destination, source, count)
                  : destination;
}

/**
 * @brief Replaces the functions in the list of the context.
 *
 * This has to be done before compiling, because the compiler already calculates constant expressions.
 */
void ReplaceFunctions(projectm_eval_context* context)
{
    for (auto* item = context->functions.first; item != nullptr; item = item->next)
    {
        auto& function = item->function->func;
        if (function == prjm_eval_func_execute_loop)
        {
            function = ExecuteLoop;
        }
        else if (function == prjm_eval_func_execute_while)
        {
            function = ExecuteWhile;
        }
        else if (function == prjm_eval_func_if)
        {
            function = ExecuteIf;
        }
        else if (function == prjm_eval_func_mod)
        {
            function = ExecuteModulo;
        }
        else if (function == prjm_eval_func_mod_op)
        {
            function = ExecuteModuloAssignment;
        }
        else if (function == prjm_eval_func_set)
        {
            function = ExecuteAssignment;
        }
        else if (function == prjm_eval_func_add)
        {
            function = ExecuteOperator<Addition>;
        }
        else if (function == prjm_eval_func_add_op)
        {
            function = ExecuteAssignmentOperator<Addition>;
        }
        else if (function == prjm_eval_func_sub)
        {
            function = ExecuteOperator<Subtraction>;
        }
        else if (function == prjm_eval_func_sub_op)
        {
            function = ExecuteAssignmentOperator<Subtraction>;
        }
        else if (function == prjm_eval_func_mul)
        {
            function = ExecuteOperator<Multiplication>;
        }
        else if (function == prjm_eval_func_mul_op)
        {
            function = ExecuteAssignmentOperator<Multiplication>;
        }
        else if (function == prjm_eval_func_div)
        {
            function = ExecuteOperator<Division>;
        }
        else if (function == prjm_eval_func_div_op)
        {
            function = ExecuteAssignmentOperator<Division>;
        }
        else if (function == prjm_eval_func_pow)
        {
            function = ExecuteOperator<Power>;
        }
        else if (function == prjm_eval_func_pow_op)
        {
            function = ExecuteAssignmentOperator<Power>;
        }
        else if (function == prjm_eval_func_exp)
        {
            function = ExecuteExponential;
        }
        else if (function == prjm_eval_func_sqr)
        {
            function = ExecuteSquare;
        }
        else if (function == prjm_eval_func_sqrt)
        {
            function = ExecuteSquareRoot;
        }
        else if (function == prjm_eval_func_log)
        {
            function = ExecuteFunction<std::log>;
        }
        else if (function == prjm_eval_func_log10)
        {
            function = ExecuteFunction<std::log10>;
        }
        else if (function == prjm_eval_func_asin)
        {
            function = ExecuteFunction<std::asin>;
        }
        else if (function == prjm_eval_func_acos)
        {
            function = ExecuteFunction<std::acos>;
        }
        else if (function == prjm_eval_func_memset)
        {
            function = ExecuteMemset;
        }
        else if (function == prjm_eval_func_memcpy)
        {
            function = ExecuteMemcpy;
        }
    }
}

} // namespace

auto Compile(projectm_eval_context* context, const char* code) -> projectm_eval_code*
{
    ReplaceFunctions(context);
    ResetLoopLimit();
    return projectm_eval_code_compile(context, code);
}

void ResetLoopLimit()
{
    iterationsLeft = MaxIterationsPerFrame;
}

} // namespace EquationCompiler
} // namespace MilkdropPreset
} // namespace libprojectM
