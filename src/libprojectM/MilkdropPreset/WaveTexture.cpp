#include "WaveTexture.hpp"

#include <array>

namespace libprojectM {
namespace MilkdropPreset {

void WaveTexture::Require()
{
    if (m_texture)
    {
        return;
    }

    m_texture = std::make_shared<Renderer::Texture>("wave", GL_TEXTURE_2D, Audio::WaveformSamples, 2, 0,
                                                    GL_R16F, GL_RED, GL_FLOAT, false);
    m_sampler = std::make_shared<Renderer::Sampler>(GL_CLAMP_TO_EDGE, GL_LINEAR);

    // The new texture has undefined contents.
    Update({});
}

void WaveTexture::Update(const Audio::FrameAudioData& audioData)
{
    if (!m_texture)
    {
        return;
    }

    // Internally, the samples range from -128 to 128.
    std::array<float, Audio::WaveformSamples * 2> samples;
    for (size_t i = 0; i < Audio::WaveformSamples; i++)
    {
        samples[i] = audioData.waveformLeft[i] / 128.0f;
        samples[i + Audio::WaveformSamples] = audioData.waveformRight[i] / 128.0f;
    }

    m_texture->Bind(0);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, m_texture->Width(), 2, GL_RED, GL_FLOAT, samples.data());
    m_texture->Unbind(0);
}

auto WaveTexture::Texture() const -> std::shared_ptr<Renderer::Texture>
{
    return m_texture;
}

auto WaveTexture::Sampler() const -> std::shared_ptr<Renderer::Sampler>
{
    return m_sampler;
}

} // namespace MilkdropPreset
} // namespace libprojectM
