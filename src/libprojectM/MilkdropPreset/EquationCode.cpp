#include "EquationCode.hpp"

extern "C" {
#include <projectm-eval/CompilerTypes.h>
#include <projectm-eval/TreeFunctions.h>
}

#include <cmath>
#include <cstdint>

namespace libprojectM {
namespace MilkdropPreset {
namespace EquationCode {

namespace {

constexpr int MaxLoopIterations{1048576};           //!< Limit for a single loop, same as in the expression library.
constexpr uint32_t MaxIterationsPerFrame{10000000}; //!< Limit for all loops together. No preset can use that many smoothly.
constexpr PRJM_EVAL_F CloseFactor{0.00001f};        //!< Smaller values count as zero, same as in the expression library.

thread_local uint32_t iterationsLeft{MaxIterationsPerFrame};

auto UseIteration() -> bool
{
    if (iterationsLeft == 0)
    {
        return false;
    }
    iterationsLeft--;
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
    for (int i = 0; i < count && UseIteration(); i++)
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
    } while (std::fabs(*value) > CloseFactor && --count > 0 && UseIteration());

    *result = value;
}

void ReplaceLoops(prjm_eval_exptreenode* node)
{
    if (node == nullptr)
    {
        return;
    }

    if (node->func == prjm_eval_func_execute_loop)
    {
        node->func = ExecuteLoop;
    }
    else if (node->func == prjm_eval_func_execute_while)
    {
        node->func = ExecuteWhile;
    }

    if (node->args != nullptr)
    {
        for (auto** argument = node->args; *argument != nullptr; argument++)
        {
            ReplaceLoops(*argument);
        }
    }
    for (auto* item = node->list; item != nullptr; item = item->next)
    {
        ReplaceLoops(item->expr);
    }
}

} // namespace

auto Compile(projectm_eval_context* context, const char* code) -> projectm_eval_code*
{
    auto* const compiledCode = projectm_eval_code_compile(context, code);
    if (compiledCode != nullptr)
    {
        ReplaceLoops(reinterpret_cast<prjm_eval_program_t*>(compiledCode)->program);
    }
    return compiledCode;
}

void ResetLoopLimit()
{
    iterationsLeft = MaxIterationsPerFrame;
}

} // namespace EquationCode
} // namespace MilkdropPreset
} // namespace libprojectM
