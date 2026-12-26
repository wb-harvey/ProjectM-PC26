/**
 * @file AudioVariables.hpp
 * @brief The beat, onset, band and voice variables of MilkDrop 3 in equations.
 */
#pragma once

#include <Audio/FrameAudioData.hpp>

#include <projectm-eval.h>

#include <array>
#include <bitset>
#include <string>

namespace libprojectM {
namespace MilkdropPreset {

/**
 * @brief Provides the read-only audio values like beat_phase to one expression context.
 */
class AudioVariables
{
public:
    /**
     * A set of variables, in the order of Audio::ExtraValue.
     */
    using Names = std::bitset<Audio::ExtraValueCount>;

    /**
     * @brief Finds the variables which are assigned in a block of code.
     *
     * Presets made before MilkDrop 3.40 can use the same names for their own values, which must not be overwritten.
     * @param code The preset code.
     * @return The assigned variables.
     */
    static auto FindAssigned(const std::string& code) -> Names;

    /**
     * @brief Registers the variables in the expression evaluator context.
     * @param context The context.
     */
    void Register(projectm_eval_context* context);

    /**
     * @brief Loads the current values.
     * @param values The values of the current frame.
     * @param ownNames Variables the preset uses for its own values, these are left alone.
     */
    void Load(const Audio::ExtraValues& values, const Names& ownNames);

private:
    std::array<PRJM_EVAL_F*, Audio::ExtraValueCount> m_variables{}; //!< The registered variables.
};

} // namespace MilkdropPreset
} // namespace libprojectM
