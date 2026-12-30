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

    m_texture = std::make_shared<Renderer::Texture>("fft", GL_TEXTURE_2D, static_cast<int>(m_values.size()), 2, 0,
                                                    GL_R16F, GL_RED, GL_FLOAT, false);
    m_sampler = std::make_shared<Renderer::Sampler>(GL_CLAMP_TO_EDGE, GL_LINEAR);

    // The new texture has undefined contents.
    Upload();
}

void SpectrumTexture::Update(const Audio::FrameAudioData& audioData, float attack, float decay, float peakSpeed, float peakHold, float secondsSinceLastFrame)
{
    if (!m_texture)
    {
        return;
    }

    Smooth(audioData.spectrumNormalized, attack, decay, secondsSinceLastFrame, m_values);
    HoldPeaks(m_values, peakSpeed, peakHold, secondsSinceLastFrame, m_peaks, m_peakAges);
    Upload();
}

void SpectrumTexture::Upload() const
{
    m_texture->Bind(0);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, m_texture->Width(), 1, GL_RED, GL_FLOAT, m_values.data());
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 1, m_texture->Width(), 1, GL_RED, GL_FLOAT, m_peaks.data());
    m_texture->Unbind(0);
}

void SpectrumTexture::Smooth(const Spectrum& spectrum, float attack, float decay, float secondsSinceLastFrame, Spectrum& values)
{
    // The speeds match MilkDrop 3.40 with the usual attack of 0.5 and decay of 0.7.
    float const rise = 1.0f - std::pow(0.5f - 0.5f * std::min(std::max(attack, 0.0f), 1.0f), 60.0f * secondsSinceLastFrame);
    float const fall = std::exp(-18.8f * (1.0f - std::min(std::max(decay, 0.0f), 1.0f)) * secondsSinceLastFrame);

    for (size_t bar = 0; bar < values.size(); bar++)
    {
        values[bar] = spectrum[bar] > values[bar]
                          ? values[bar] + (spectrum[bar] - values[bar]) * rise
                          : std::max(spectrum[bar], values[bar] * fall);
    }
}

void SpectrumTexture::HoldPeaks(const Spectrum& values, float peakSpeed, float peakHold, float secondsSinceLastFrame, Spectrum& peaks, Spectrum& ages)
{
    // With the usual speed of 0.5, a peak has lost nearly all of its height after a second.
    float const fall = std::exp(-6.7f * std::min(std::max(peakSpeed, 0.0f), 1.0f) * secondsSinceLastFrame);

    for (size_t bar = 0; bar < values.size(); bar++)
    {
        ages[bar] += secondsSinceLastFrame;
        if (values[bar] >= peaks[bar])
        {
            peaks[bar] = values[bar];
            ages[bar] = 0.0f;
        }
        else if (ages[bar] > peakHold)
        {
            peaks[bar] = std::max(values[bar], peaks[bar] * fall);
        }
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
