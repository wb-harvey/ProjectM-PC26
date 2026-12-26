/**
 * @file WaveTexture.hpp
 * @brief Provides the audio waveform as a texture for the get_wave() functions of MilkDrop 3 shaders.
 */
#pragma once

#include <Audio/FrameAudioData.hpp>

#include <Renderer/Sampler.hpp>
#include <Renderer/Texture.hpp>

#include <memory>

namespace libprojectM {
namespace MilkdropPreset {

/**
 * @brief Holds the waveform of the current frame, -1 to 1. The first line is the left channel, the second one the right.
 */
class WaveTexture
{
public:
    /**
     * @brief Creates the texture. Must be called if a shader uses the waveform, otherwise it stays unused.
     */
    void Require();

    /**
     * @brief Updates the texture with the audio data of the current frame, if any shader uses it.
     * @param audioData The audio data.
     */
    void Update(const Audio::FrameAudioData& audioData);

    /**
     * @brief Returns the texture.
     * @return The texture, or nullptr if no shader requires it.
     */
    auto Texture() const -> std::shared_ptr<Renderer::Texture>;

    /**
     * @brief Returns the sampler to use with the texture.
     * @return The sampler, or nullptr if no shader requires it.
     */
    auto Sampler() const -> std::shared_ptr<Renderer::Sampler>;

private:
    std::shared_ptr<Renderer::Texture> m_texture; //!< The waveform texture.
    std::shared_ptr<Renderer::Sampler> m_sampler; //!< The sampler, with interpolation and without repeating.
};

} // namespace MilkdropPreset
} // namespace libprojectM
