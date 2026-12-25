#pragma once

#include "PerFrameContext.hpp"
#include "PresetState.hpp"

#include <Renderer/RenderItem.hpp>

namespace libprojectM {
namespace MilkdropPreset {

/**
 * @brief Classic Milkdrop 1 postprocessing effects.
 */
class Filters : public Renderer::RenderItem
{
public:
    Filters() = delete;
    explicit Filters(const PresetState& presetState);

    void InitVertexAttrib();

    /**
     * @brief Applies the filters enabled in the current frame to the current output.
     * @param perFrameContext The per-frame context to retrieve the filter flags from, as the preset can change them.
     */
    void Draw(const PerFrameContext& perFrameContext);

private:
    void UpdateMesh();

    /**
     * @brief Brightens the image.
     */
    void Brighten();

    /**
     * @brief Darkens the image.
     */
    void Darken();

    /**
     * @brief Applies a solarize effect.
     */
    void Solarize();

    /**
     * @brief Inverts the image colors.
     */
    void Invert();

    const PresetState& m_presetState; //!< The global preset state.

    int m_viewportWidth{}; //!< Last known viewport width
    int m_viewportHeight{}; //!< Last known viewport height
};

} // namespace MilkdropPreset
} // namespace libprojectM
