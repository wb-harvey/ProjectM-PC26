#include "WaveformPerPointContext.hpp"

#include "EquationCompiler.hpp"

#include "CustomWaveform.hpp"
#include "PerFrameContext.hpp"

#include <Logging.hpp>

#define REG_VAR(var) \
    var = projectm_eval_context_register_variable(perPointCodeContext, #var);

namespace libprojectM {
namespace MilkdropPreset {

WaveformPerPointContext::WaveformPerPointContext(projectm_eval_mem_buffer gmegabuf, PRJM_EVAL_F (*globalRegisters)[100])
    : perPointCodeContext(projectm_eval_context_create(gmegabuf, globalRegisters))
{
}

WaveformPerPointContext::~WaveformPerPointContext()
{
    if (perPointCodeHandle != nullptr)
    {
        projectm_eval_code_destroy(perPointCodeHandle);
    }

    if (perPointCodeContext != nullptr)
    {
        projectm_eval_context_destroy(perPointCodeContext);
    }
}

void WaveformPerPointContext::RegisterBuiltinVariables()
{
    projectm_eval_context_reset_variables(perPointCodeContext);

    audioVariables.Register(perPointCodeContext);

    REG_VAR(time);
    REG_VAR(fps);
    REG_VAR(frame);
    REG_VAR(progress);

    for (int q = 0; q < QVarCount; q++)
    {
        std::string const qvar = "q" + std::to_string(q + 1);
        q_vars[q] = projectm_eval_context_register_variable(perPointCodeContext, qvar.c_str());
    }

    for (int t = 0; t < TVarCount; t++)
    {
        std::string const tvar = "t" + std::to_string(t + 1);
        t_vars[t] = projectm_eval_context_register_variable(perPointCodeContext, tvar.c_str());
    }

    REG_VAR(bass);
    REG_VAR(mid);
    REG_VAR(treb);
    REG_VAR(bass_att);
    REG_VAR(mid_att);
    REG_VAR(treb_att);
    REG_VAR(sample);
    REG_VAR(value1);
    REG_VAR(value2);
    REG_VAR(x);
    REG_VAR(y);
    REG_VAR(r);
    REG_VAR(g);
    REG_VAR(b);
    REG_VAR(a);
    REG_VAR(thickness);
}

void WaveformPerPointContext::LoadReadOnlyStateVariables(const PresetState& state, const PerFrameContext& presetPerFrameContext)
{
    *time = *presetPerFrameContext.time;
    *frame = *presetPerFrameContext.frame;
    *fps = *presetPerFrameContext.fps;
    *progress = *presetPerFrameContext.progress;
    *bass = *presetPerFrameContext.bass;
    *mid = *presetPerFrameContext.mid;
    *treb = *presetPerFrameContext.treb;
    *bass_att = *presetPerFrameContext.bass_att;
    *mid_att = *presetPerFrameContext.mid_att;
    *treb_att = *presetPerFrameContext.treb_att;
    audioVariables.Load(state.audioData.extra, state.ownAudioNames);
}

void WaveformPerPointContext::CompilePerPointCode(const EquationCode& perPointCode,
                                                  const CustomWaveform& waveform)
{
    if (perPointCode.Empty())
    {
        return;
    }

    perPointCodeHandle = EquationCompiler::Compile(perPointCodeContext, perPointCode.Code().c_str());
    if (perPointCodeHandle == nullptr)
    {
        std::string error;
        int line;
        int col;
        auto* errmsg = projectm_eval_get_error(perPointCodeContext, &line, &col);
        if (errmsg)
        {
            error = "[WaveformPerPointContext] Could not compile custom wave ";
            error += std::to_string(waveform.m_index);
            error += " per-point code: ";
            error += errmsg;
            error += perPointCode.FormatPresetLocation(line, col);
        }
        else
        {
            error = "[WaveformPerPointContext] Could not compile custom wave " + std::to_string(waveform.m_index) + " per-point code.";
        }
        LOG_DEBUG("[WaveformPerPointContext] Failed custom wave " + std::to_string(waveform.m_index) + " per-point code:\n" + perPointCode.Code());
        // Like Milkdrop, only this code block is disabled, the preset is still used.
        LOG_WARN(error);
        return;
    }
}

void WaveformPerPointContext::ExecutePerPointCode()
{
    if (perPointCodeHandle != nullptr)
    {
        projectm_eval_code_execute(perPointCodeHandle);
    }
}

} // namespace MilkdropPreset
} // namespace libprojectM
