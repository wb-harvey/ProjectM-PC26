#include "SpectrumTexture.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace libprojectM {
namespace MilkdropPreset {

void SpectrumTexture::Require()
{
    if (m_texture)
    {
        return;
    }

    m_texture = std::make_shared<Renderer::Texture>("fft", static_cast<int>(m_values.size()), 1,
                                                    GL_R16F, GL_RED, GL_FLOAT, false);
    m_sampler = std::make_shared<Renderer::Sampler>(GL_CLAMP_TO_EDGE, GL_LINEAR);

    // The new texture has undefined contents.
    m_texture->Bind(0);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, m_texture->Width(), 1, GL_RED, GL_FLOAT, m_values.data());
    m_texture->Unbind(0);
}

void SpectrumTexture::Update(const Audio::FrameAudioData& audioData, float attack, float decay)
{
    if (!m_texture)
    {
        return;
    }

    Smooth(audioData.spectrumLeft, attack, decay, m_values);

    m_texture->Bind(0);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, m_texture->Width(), 1, GL_RED, GL_FLOAT, m_values.data());
    m_texture->Unbind(0);
}

void SpectrumTexture::Smooth(const Spectrum& spectrum, float attack, float decay, Spectrum& values)
{
    constexpr int neighbors{3};
    auto const count = static_cast<int>(spectrum.size());

    float const loudest = std::max(0.001f, *std::max_element(spectrum.begin(), spectrum.end()));
    float const rise = 0.5f + 0.5f * attack;
    float const fall = 0.9f + 0.1f * decay;

    for (int bar = 0; bar < count; bar++)
    {
        // Only keep the louder part, and increase the contrast.
        float value = spectrum[bar] / loudest;
        value = value < 0.2f ? 0.0f : value * value;

        // Each bar pulls up the ones next to it.
        for (int other = std::max(0, bar - neighbors); other <= std::min(count - 1, bar + neighbors); other++)
        {
            if (other != bar)
            {
                value = std::max(value, (1.0f - 0.25f * static_cast<float>(std::abs(other - bar))) * values[other]);
            }
        }

        values[bar] = value > values[bar] ? values[bar] + (value - values[bar]) * rise : values[bar] * fall;
    }
}

auto SpectrumTexture::Texture() const -> std::shared_ptr<Renderer::Texture>
{
    return m_texture;
}

auto SpectrumTexture::Sampler() const -> std::shared_ptr<Renderer::Sampler>
{
    return m_sampler;
}

} // namespace MilkdropPreset
} // namespace libprojectM
