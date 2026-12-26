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
 * @brief Holds the normalized and smoothed spectrum in a texture.
 *
 * The bars are relative to the average loudness. They rise and fall with a speed set in the preset. The second line holds the peaks: they stay for a moment, and then fall slowly.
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
     * @param peakSpeed The speed of falling peaks, 0 to 1.
     * @param peakHold The time a peak stays before it falls, in seconds.
     * @param secondsSinceLastFrame The duration of the last frame.
     */
    void Update(const Audio::FrameAudioData& audioData, float attack, float decay, float peakSpeed, float peakHold, float secondsSinceLastFrame);

    /**
     * @brief Calculates the next values from a new spectrum.
     * @param spectrum The new spectrum.
     * @param attack The speed of rising bars, 0 to 1.
     * @param decay The slowness of falling bars, 0 to 1.
     * @param secondsSinceLastFrame The duration of the last frame.
     * @param[in,out] values The values of the previous frame, replaced with the new ones.
     */
    static void Smooth(const Spectrum& spectrum, float attack, float decay, float secondsSinceLastFrame, Spectrum& values);

    /**
     * @brief Calculates the next peaks.
     * @param values The bars of the current frame.
     * @param peakSpeed The speed of falling peaks, 0 to 1.
     * @param peakHold The time a peak stays before it falls, in seconds.
     * @param secondsSinceLastFrame The duration of the last frame.
     * @param[in,out] peaks The peaks of the previous frame, replaced with the new ones.
     * @param[in,out] ages The seconds since each peak was reached.
     */
    static void HoldPeaks(const Spectrum& values, float peakSpeed, float peakHold, float secondsSinceLastFrame, Spectrum& peaks, Spectrum& ages);

    /**
     * @brief Returns the texture, with one bar per pixel. The first line has the bars, the second one the peaks.
     * @return The texture, or nullptr if no shader requires it.
     */
    auto Texture() const -> std::shared_ptr<Renderer::Texture>;

    /**
     * @brief Returns the sampler to use with the texture.
     * @return The sampler, or nullptr if no shader requires it.
     */
    auto Sampler() const -> std::shared_ptr<Renderer::Sampler>;

private:
    /**
     * @brief Copies the bars and peaks into the texture.
     */
    void Upload() const;

    Spectrum m_values{};                          //!< The smoothed values.
    Spectrum m_peaks{};                           //!< The peaks.
    Spectrum m_peakAges{};                        //!< The seconds since each peak was reached.
    std::shared_ptr<Renderer::Texture> m_texture; //!< The spectrum texture.
    std::shared_ptr<Renderer::Sampler> m_sampler; //!< The sampler, with interpolation and without repeating.
};

} // namespace MilkdropPreset
} // namespace libprojectM
