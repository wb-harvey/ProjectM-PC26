#pragma once

#include "Constants.hpp"
#include "ThickLine.hpp"
#include "WaveformMode.hpp"

#include "Waveforms/WaveformMath.hpp"

#include <Renderer/RenderItem.hpp>

#include <array>
#include <memory>
#include <vector>

namespace libprojectM {
namespace MilkdropPreset {

class PresetState;
class PerFrameContext;

class Waveform : public Renderer::RenderItem
{
public:
    explicit Waveform(PresetState& presetState);

    void Draw(const PerFrameContext& presetPerFrameContext);

    /**
     * @brief Renders the waveform while it is morphed from another wave mode. Used in double presets.
     * @param presetPerFrameContext The per-frame context variables, already mixed from both presets.
     * @param oldMode The wave mode of the first preset.
     * @param mix The visible part of the current mode, 0 to 1.
     */
    void DrawMorphed(const PerFrameContext& presetPerFrameContext, int oldMode, float mix);

    void InitVertexAttrib() override;

private:
    using VertexLists = std::array<Waveforms::WaveformMath::VertexList, 2>;

    /**
     * @brief Returns the wave mode for a value used in a preset.
     * @param mode The value, which can be larger than the number of modes.
     * @return The wave mode.
     */
    static auto ToMode(int mode) -> WaveformMode;

    /**
     * @brief Calculates the opacity of the wave.
     * @param presetPerFrameContext The per-frame context variables.
     * @param mode The wave mode, some of them change the opacity.
     * @return The opacity, 0 to 1.
     */
    auto Opacity(const PerFrameContext& presetPerFrameContext, WaveformMode mode) const -> float;

    /**
     * @brief Changes the opacity depending on the current volume.
     * @param opacity The opacity calculated so far.
     * @return The new opacity. Can be outside of 0..1.
     */
    auto ModulateOpacityByVolume(float opacity) const -> float;

    /**
     * @brief Returns the color, brightened if the preset wants this.
     * @param presetPerFrameContext The per-frame context variables.
     * @param opacity The opacity.
     */
    static auto Color(const PerFrameContext& presetPerFrameContext, float opacity) -> std::array<float, 4>;

    /**
     * @brief Draws the finished vertices.
     * @param presetPerFrameContext The per-frame context variables.
     * @param smoothedVertices The vertices of both lines.
     * @param isLoop true to connect the last with the first point.
     * @param opacity The opacity.
     */
    void DrawVertices(const PerFrameContext& presetPerFrameContext, VertexLists& smoothedVertices, bool isLoop, float opacity);

    PresetState& m_presetState; //!< The preset state.

    ThickLine m_thickLine; //!< Draws smooth lines with any width.

    WaveformMode m_mode{WaveformMode::Circle}; //!< Line drawing mode.

    std::unique_ptr<Waveforms::WaveformMath> m_waveformMath; //!< The waveform vertex math implementation.

    WaveformMode m_oldMode{WaveformMode::Circle};               //!< The mode to morph from, in double presets.
    std::unique_ptr<Waveforms::WaveformMath> m_oldWaveformMath; //!< The vertex math of the mode to morph from.

    int m_samples{};         //!< Number of samples in the current waveform. Depends on the mode.

    std::vector<Point> m_wave1Vertices;
    std::vector<Point> m_wave2Vertices;
};

} // namespace MilkdropPreset
} // namespace libprojectM
