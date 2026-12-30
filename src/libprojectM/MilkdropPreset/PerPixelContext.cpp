#include "PerPixelContext.hpp"

#include "EquationCompiler.hpp"
#include "MilkdropPresetExceptions.hpp"
#include "PerFrameContext.hpp"

#include <Logging.hpp>

#define REG_VAR(var) \
    var = projectm_eval_context_register_variable(perPixelCodeContext, #var);

namespace libprojectM {
namespace MilkdropPreset {

PerPixelContext::PerPixelContext(projectm_eval_mem_buffer gmegabuf, PRJM_EVAL_F (*globalRegisters)[100])
    : perPixelCodeContext(projectm_eval_context_create(gmegabuf, globalRegisters))
{
}

PerPixelContext::~PerPixelContext()
{
    if (perPixelCodeHandle != nullptr)
    {
        projectm_eval_code_destroy(perPixelCodeHandle);
    }

    if (perPixelCodeContext != nullptr)
    {
        projectm_eval_context_destroy(perPixelCodeContext);
    }
}

void PerPixelContext::RegisterBuiltinVariables()
{
    projectm_eval_context_reset_variables(perPixelCodeContext);

    audioVariables.Register(perPixelCodeContext);

    REG_VAR(zoom);
    REG_VAR(zoomexp);
    REG_VAR(rot);
    REG_VAR(warp);
    REG_VAR(cx);
    REG_VAR(cy);
    REG_VAR(dx);
    REG_VAR(dy);
    REG_VAR(sx);
    REG_VAR(sy);
    REG_VAR(time);
    REG_VAR(fps);
    REG_VAR(bass);
    REG_VAR(mid);
    REG_VAR(treb);
    REG_VAR(bass_att);
    REG_VAR(mid_att);
    REG_VAR(treb_att);
    REG_VAR(frame);
    REG_VAR(x);
    REG_VAR(y);
    REG_VAR(rad);
    REG_VAR(ang);
    for (int q = 0; q < QVarCount; q++)
    {
        std::string qvar = "q" + std::to_string(q + 1);
        q_vars[q] = projectm_eval_context_register_variable(perPixelCodeContext, qvar.c_str());
    }
    REG_VAR(progress);
    REG_VAR(meshx);
    REG_VAR(meshy);
    REG_VAR(pixelsx);
    REG_VAR(pixelsy);
    REG_VAR(aspectx);
    REG_VAR(aspecty);
    REG_VAR(pm_mouse_x);
    REG_VAR(pm_mouse_y);
    REG_VAR(pm_mouse_z);
    REG_VAR(pm_mouse_w);
}

void PerPixelContext::LoadStateReadOnlyVariables(PresetState& state, PerFrameContext& perFrameState)
{
    *time = static_cast<PRJM_EVAL_F>(*perFrameState.time);
    *fps = static_cast<PRJM_EVAL_F>(*perFrameState.fps);
    *frame = static_cast<PRJM_EVAL_F>(*perFrameState.frame);
    *progress = static_cast<PRJM_EVAL_F>(*perFrameState.progress);
    *bass = static_cast<PRJM_EVAL_F>(*perFrameState.bass);
    *mid = static_cast<PRJM_EVAL_F>(*perFrameState.mid);
    *treb = static_cast<PRJM_EVAL_F>(*perFrameState.treb);
    *bass_att = static_cast<PRJM_EVAL_F>(*perFrameState.bass_att);
    *mid_att = static_cast<PRJM_EVAL_F>(*perFrameState.mid_att);
    *treb_att = static_cast<PRJM_EVAL_F>(*perFrameState.treb_att);
    audioVariables.Load(state.audioData.extra, state.ownAudioNames);
    *meshx = static_cast<PRJM_EVAL_F>(state.renderContext.perPixelMeshX);
    *meshy = static_cast<PRJM_EVAL_F>(state.renderContext.perPixelMeshY);
    *pixelsx = static_cast<PRJM_EVAL_F>(state.renderContext.viewportSizeX);
    *pixelsy = static_cast<PRJM_EVAL_F>(state.renderContext.viewportSizeY);
    *aspectx = static_cast<PRJM_EVAL_F>(state.renderContext.aspectX);
    *aspecty = static_cast<PRJM_EVAL_F>(state.renderContext.aspectY);
    *pm_mouse_x = static_cast<PRJM_EVAL_F>(state.renderContext.mouseX);
    *pm_mouse_y = static_cast<PRJM_EVAL_F>(state.renderContext.mouseY);
    *pm_mouse_z = state.renderContext.mouseDown ? 1.0 : 0.0;
    *pm_mouse_w = state.renderContext.mouseReleased ? 1.0 : 0.0;
}

void PerPixelContext::LoadPerFrameQVariables(PresetState& state, PerFrameContext& perFrameState)
{
    for (int q = 0; q < QVarCount; q++)
    {
        state.frameQVariables[q] = *perFrameState.q_vars[q];
        *q_vars[q] = *perFrameState.q_vars[q];
    }
}

void PerPixelContext::CompilePerPixelCode(const EquationCode& perPixelCode)
{
    if (perPixelCode.Empty())
    {
        return;
    }

    perPixelCodeHandle = EquationCompiler::Compile(perPixelCodeContext, perPixelCode.Code().c_str());
    if (perPixelCodeHandle == nullptr)
    {
        std::string error;
        int line;
        int col;
        auto* errmsg = projectm_eval_get_error(perPixelCodeContext, &line, &col);
        if (errmsg)
        {
            error = "[PerPixelContext] Could not compile per-pixel code: ";
            error += errmsg;
            error += perPixelCode.FormatPresetLocation(line, col);
        }
        else
        {
            error = "[PerPixelContext] Could not compile per-pixel code.";
        }
        LOG_DEBUG("[PerPixelContext] Failed per-pixel code:\n" + perPixelCode.Code());
        // Like Milkdrop, only this code block is disabled, the preset is still used.
        LOG_WARN(error);
        return;
    }
}

void PerPixelContext::ExecutePerPixelCode()
{
    if (perPixelCodeHandle != nullptr)
    {
        projectm_eval_code_execute(perPixelCodeHandle);
    }
}

} // namespace MilkdropPreset
} // namespace libprojectM
