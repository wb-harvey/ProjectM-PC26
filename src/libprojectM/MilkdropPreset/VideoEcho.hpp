#pragma once

#include "PerFrameContext.hpp"
#include "PresetState.hpp"

#include <projectM-opengl.h>

#include <Renderer/RenderItem.hpp>

namespace libprojectM {
namespace MilkdropPreset {

/**
 * @brief Renders a video "echo" (ghost image) effect and gamma adjustments.
 */
class VideoEcho: public Renderer::RenderItem
{
public:
	VideoEcho() = delete;
    explicit VideoEcho(const PresetState& presetState);

    void InitVertexAttrib() override;

    /**
     * @brief Draws the main texture with the video echo or gamma adjustment of the current frame.
     * @param perFrameContext The per-frame context to retrieve the echo and gamma values from, as the preset can change them.
     */
    void Draw(const PerFrameContext& perFrameContext);

private:
    void DrawVideoEcho(const PerFrameContext& perFrameContext);

    void DrawGammaAdjustment(const PerFrameContext& perFrameContext);

    const PresetState& m_presetState; //!< The global preset state.

    std::array<std::array<float, 3>, 4> m_shade; // !< Random, changing color values for the four corners
    std::array<TexturedPoint, 4> m_vertices; //!< The video echo/gamma adj mesh
    Renderer::Sampler m_sampler{GL_CLAMP_TO_EDGE, GL_LINEAR};
};

} // namespace MilkdropPreset
} // namespace libprojectM
