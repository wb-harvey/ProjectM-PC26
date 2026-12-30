/**
 * @file DoublePreset.hpp
 * @brief Draws the double presets of MilkDrop 3.
 */
#pragma once

#include "DoublePresetFile.hpp"
#include "MilkdropPreset.hpp"
#include "Preset.hpp"
#include "Sprite.hpp"

#include <Renderer/CopyTexture.hpp>
#include <Renderer/Framebuffer.hpp>

#include <memory>

namespace libprojectM {
namespace MilkdropPreset {

/**
 * @brief Two presets mixed with a blend pattern.
 *
 * This isn't a mix of two finished pictures. As in MilkDrop 3, both presets draw to the same canvas in turn, so each
 * one moves and changes what the other one has drawn before. Some things only exist once, like the default waveform or
 * the borders. These use the mixed values of both presets.
 */
class DoublePreset : public ::libprojectM::Preset
{
public:
    /**
     * @brief Loads both presets.
     * @param file The double preset file.
     * @throws MilkdropPresetLoadException Thrown if one of the presets can't be read.
     */
    explicit DoublePreset(const DoublePresetFile& file);

    void Initialize(const Renderer::RenderContext& renderContext) override;

    void RenderFrame(const libprojectM::Audio::FrameAudioData& audioData,
                     const Renderer::RenderContext& renderContext) override;

    auto OutputTexture() const -> std::shared_ptr<Renderer::Texture> override;

    void DrawInitialImage(const std::shared_ptr<Renderer::Texture>& image, const Renderer::RenderContext& renderContext) override;

    void BindFramebuffer() override;

private:
    /**
     * @brief Sets the size of all buffers.
     * @return true if the size has changed.
     */
    auto SetSize(const Renderer::RenderContext& renderContext) -> bool;

    /**
     * @brief Uses the given color format for all images. If it changes, the previous image is lost.
     */
    void UpdateColorFormat(const Renderer::ColorFormat& colorFormat);

    /**
     * @brief Uses the same main image in both presets.
     */
    void SetMainTexture(const std::shared_ptr<Renderer::Texture>& texture);

    /**
     * @brief Runs the per-frame code of both presets and mixes the results.
     */
    void PerFrameUpdate();

    /**
     * @brief Calculates the blend pattern if the mesh or screen size has changed.
     */
    void UpdateWeights();

    /**
     * @brief Moves the previous image with the warp mesh of both presets.
     */
    void DrawWarp();

    /**
     * @brief Draws shapes, waveforms, borders and sprites.
     */
    void DrawShapesAndWaves();

    /**
     * @brief Draws the final image.
     */
    void DrawComposite();

    std::unique_ptr<MilkdropPreset> m_first;  //!< The first ("old") preset.
    std::unique_ptr<MilkdropPreset> m_second; //!< The second ("new") preset. Its per-frame variables also hold the mixed values.
    Sprite m_sprite;                          //!< The sprite of the double preset.

    BlendSettings m_blend;             //!< The blend settings.
    float m_mix{0.5f};                 //!< The eased blend progress, used for all mixed values.
    float m_snap{0.5f};                //!< Values which can't be mixed are taken from the second preset if m_mix isn't below this.
    FinalComposite::Weights m_weights; //!< The blend pattern.
    int m_weightsWidth{};              //!< The viewport width used for the current blend pattern.
    int m_weightsHeight{};             //!< The viewport height used for the current blend pattern.

    Renderer::Framebuffer m_framebuffer{2};                           //!< The canvas with two surfaces (last frame and current frame).
    int m_currentFrameBuffer{0};                                      //!< Framebuffer ID of the current frame.
    int m_previousFrameBuffer{1};                                     //!< Framebuffer ID of the previous frame.
    std::shared_ptr<Renderer::TextureAttachment> m_motionVectorUVMap; //!< The UV map of the previous frame's warp mesh.
    Renderer::CopyTexture m_flipTexture;                              //!< Holds the flipped main image.
    Renderer::CopyTexture m_flipOutput;                               //!< Flips the output of the old-school effects.
    bool m_isFirstFrame{true};                                        //!< Controls drawing the motion vectors starting with the second frame.
};

} // namespace MilkdropPreset
} // namespace libprojectM
