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
 * @brief Calculates the remainder of two whole numbers.
 *
 * The smallest number divided by -1 has no valid result. The processor stops the program then, also if only the
 * remainder is needed. Values which are too large for a whole number are converted to the smallest one.
 */
auto Remainder(PRJM_EVAL_F value, PRJM_EVAL_F divisor) -> PRJM_EVAL_F
{
    using Integer = std::conditional<sizeof(PRJM_EVAL_F) == 4, int32_t, int64_t>::type;

    auto const integerDivisor = static_cast<Integer>(divisor);
    if (integerDivisor == 0 || integerDivisor == -1)
    {
        return 0;
    }
    return static_cast<PRJM_EVAL_F>(static_cast<Integer>(value) % integerDivisor);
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

    **result = Remainder(*value, *divisor);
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
