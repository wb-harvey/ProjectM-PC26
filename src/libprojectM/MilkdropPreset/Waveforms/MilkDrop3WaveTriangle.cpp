#include "Waveforms/MilkDrop3WaveTriangle.hpp"

#include "PerFrameContext.hpp"

#include <cmath>

namespace libprojectM {
namespace MilkdropPreset {
namespace Waveforms {

bool MilkDrop3WaveTriangle::IsLoop()
{
    return true;
}

void MilkDrop3WaveTriangle::GenerateVertices(const PresetState& presetState,
                                             const PerFrameContext&)
{
    constexpr float fullCircle{6.28f};
    constexpr float corners{3.0f};

    m_samples = Audio::WaveformSamples / 2;
    m_wave1Vertices.resize(m_samples + 1);

    float const rotation = -0.2f * presetState.renderContext.time;

    for (int sample = 0; sample < m_samples; sample++)
    {
        float const progress = static_cast<float>(sample) / static_cast<float>(m_samples);
        float const angle = progress * fullCircle;
        float const sideCenter = (std::floor(progress * corners) + 0.5f) / corners * fullCircle;

        // Distance of a straight side at this angle, which the music only moves a little.
        float const sideCosine = cosf(angle - sideCenter);
        float const radius = (sideCosine * m_pcmDataR[sample] + 0.7f + m_mysteryWaveParam) / (2.0f * sideCosine);

        m_wave1Vertices[sample] = Renderer::Point(radius * cosf(angle + rotation) * m_aspectY + m_waveX,
                                                  radius * sinf(angle + rotation) * m_aspectX + m_waveY);
    }
}

} // namespace Waveforms
} // namespace MilkdropPreset
} // namespace libprojectM
