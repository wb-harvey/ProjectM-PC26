/**
 * @file SpectrumTexture.hpp
 * @brief Provides the audio spectrum as a texture for the get_fft() functions of MilkDrop 3 shaders.
 */
#pragma once

#include <Audio/FrameAudioData.hpp>

#include <Renderer/Sampler.hpp>
#include <Renderer/Texture.hpp>

#include <array>
#include <memory>

namespace libprojectM {
namespace MilkdropPreset {

/**
 * @brief Holds the normalized and smoothed spectrum of the left channel in a texture.
 *
 * The bars are relative to the loudest one, with the quieter ones faded out. They rise and fall with a speed
 * set in the preset.
 */
class SpectrumTexture
{
public:
    using Spectrum = std::array<float, Audio::SpectrumSamples>;

    /**
     * @brief Creates the texture. Must be called if a shader uses the spectrum, otherwise it stays unused.
     */
    void Require();

    /**
     * @brief Updates the texture with the audio data of the current frame, if any shader uses it.
     * @param audioData The audio data.
     * @param attack The speed of rising bars, 0 to 1.
     * @param decay The slowness of falling bars, 0 to 1.
     */
    void Update(const Audio::FrameAudioData& audioData, float attack, float decay);

    /**
     * @brief Calculates the next values from a new spectrum.
     * @param spectrum The new spectrum.
     * @param attack The speed of rising bars, 0 to 1.
     * @param decay The slowness of falling bars, 0 to 1.
     * @param[in,out] values The values of the previous frame, replaced with the new ones.
     */
    static void Smooth(const Spectrum& spectrum, float attack, float decay, Spectrum& values);

    /**
     * @brief Returns the texture, one line with one bar per pixel.
     * @return The texture, or nullptr if no shader requires it.
     */
    auto Texture() const -> std::shared_ptr<Renderer::Texture>;

    /**
     * @brief Returns the sampler to use with the texture.
     * @return The sampler, or nullptr if no shader requires it.
     */
    auto Sampler() const -> std::shared_ptr<Renderer::Sampler>;

private:
    Spectrum m_values{};                          //!< The smoothed values.
    std::shared_ptr<Renderer::Texture> m_texture; //!< The spectrum texture.
    std::shared_ptr<Renderer::Sampler> m_sampler; //!< The sampler, with interpolation and without repeating.
};

} // namespace MilkdropPreset
} // namespace libprojectM
