#include "EquationCompiler.hpp"

extern "C" {
#include <projectm-eval/CompilerTypes.h>
#include <projectm-eval/MemoryBuffer.h>
#include <projectm-eval/TreeFunctions.h>
}

#include <cmath>
#include <cstdint>
#include <type_traits>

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
 * @brief Divides two numbers.
 *
 * The expression library returns zero for all divisors close to zero. MilkDrop divides by them, and presets rely on it with
 * quiet spectrum values. Results without a valid value are zero.
 */
auto Quotient(PRJM_EVAL_F value, PRJM_EVAL_F divisor) -> PRJM_EVAL_F
{
    auto const quotient = divisor != 0 ? value / divisor : 0;
    return std::isfinite(quotient) ? quotient : 0;
}

/**
 * @brief Replaces prjm_eval_func_div().
 */
void ExecuteDivision(prjm_eval_exptreenode* node, PRJM_EVAL_F** result)
{
    PRJM_EVAL_F values[2]{};
    PRJM_EVAL_F* value = &values[0];
    PRJM_EVAL_F* divisor = &values[1];
    node->args[0]->func(node->args[0], &value);
    node->args[1]->func(node->args[1], &divisor);

    **result = Quotient(*value, *divisor);
}

/**
 * @brief Replaces prjm_eval_func_div_op().
 */
void ExecuteDivisionAssignment(prjm_eval_exptreenode* node, PRJM_EVAL_F** result)
{
    PRJM_EVAL_F divisorValue{};
    PRJM_EVAL_F* divisor = &divisorValue;
    node->args[0]->func(node->args[0], result);
    node->args[1]->func(node->args[1], &divisor);

    **result = Quotient(**result, *divisor);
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
        else if (function == prjm_eval_func_div)
        {
            function = ExecuteDivision;
        }
        else if (function == prjm_eval_func_div_op)
        {
            function = ExecuteDivisionAssignment;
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
