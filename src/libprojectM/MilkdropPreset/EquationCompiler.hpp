/**
 * @file EquationCompiler.hpp
 * @brief Compiles equations and limits the time their loops can take.
 */
#pragma once

#include <projectm-eval.h>

namespace libprojectM {
namespace MilkdropPreset {
namespace EquationCompiler {

/**
 * @brief Compiles equations. Works like projectm_eval_code_compile(), but the loops in the code share a limit.
 *
 * The expression library only limits each single loop to about a million iterations. A loop inside of another one could
 * run for days. memset() and memcpy() count as well, one iteration for 32 elements, and do nothing if none are left.
 * The operator % can be used with any number.
 *
 * @param context The expression context.
 * @param code The code to compile.
 * @return The compiled code, or nullptr if it has a syntax error.
 */
auto Compile(projectm_eval_context* context, const char* code) -> projectm_eval_code*;

/**
 * @brief Allows a new number of loop iterations in the current thread. Has to be called before each frame.
 *
 * Every iteration of any loop() or while(), and every memset() and memcpy() executed after this call counts. If none are left, loops end early.
 */
void ResetLoopLimit();

} // namespace EquationCompiler
} // namespace MilkdropPreset
} // namespace libprojectM
