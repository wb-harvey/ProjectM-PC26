/**
 * @file BufferPasses.hpp
 * @brief Draws the buffers A to D of .milk3 presets, a feature of MilkDrop 3.40.
 */
#pragma once

#include "Constants.hpp"
#include "MilkdropShader.hpp"

#include <Renderer/Framebuffer.hpp>
#include <Renderer/Mesh.hpp>

#include <array>
#include <memory>

namespace libprojectM {
namespace MilkdropPreset {

class PerFrameContext;
class PresetState;

/**
 * @brief Draws up to four additional images before the warp shader, each with its own shader.
 *
 * Each buffer keeps its last image in floating-point precision. It can read this image, those already drawn in this
 * frame, and the last image of the buffers after it. The warp and composite shaders read the images of this frame.
 */
class BufferPasses
{
public:
    BufferPasses();

    /**
     * @brief Loads the shader code. A buffer with invalid code stays black.
     * @param presetState The preset state with the code and settings.
     */
    void LoadShaders(PresetState& presetState);

    /**
     * @brief Creates the images and compiles the shaders. Must be called before compiling any other shader.
     * @param presetState The preset state, which receives the images.
     */
    void CompileShaders(PresetState& presetState);

    /**
     * @brief Draws all buffers. Changes the bound framebuffer.
     * @param presetState The preset state, which receives the images.
     * @param perFrameContext The per-frame context with dynamically calculated values.
     */
    void Draw(PresetState& presetState, const PerFrameContext& perFrameContext);

    /**
     * @brief Calculates the size of a buffer.
     * @param viewportSize The width or height of the preset's image.
     * @param scale The scale set in the preset.
     * @param maximum The largest possible size.
     * @return The width or height of the buffer.
     */
    static auto ScaledSize(int viewportSize, float scale, int maximum) -> int;

private:
    struct Buffer {
        std::unique_ptr<MilkdropShader> shader;             //!< The shader, empty if this buffer isn't used.
        std::unique_ptr<Renderer::Framebuffer> framebuffer; //!< The last and the current image.
        int lastImage{0};                                   //!< Index of the image drawn last.
    };

    /**
     * @brief Resizes the images if required. They are black after that, and the preset starts anew.
     */
    void UpdateSize(PresetState& presetState);

    /**
     * @brief Updates the time, frame counter, mouse and date.
     */
    static void UpdateValues(PresetState& presetState);

    std::array<Buffer, BufferCount> m_buffers; //!< The buffers A to D.
    Renderer::Mesh m_mesh;                     //!< A rectangle covering the whole image.
};

} // namespace MilkdropPreset
} // namespace libprojectM
