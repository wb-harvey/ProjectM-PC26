/**
 * @file Sprite.hpp
 * @brief Draws the image which a MilkDrop 3 preset can show on top of or inside its picture.
 */
#pragma once

#include <Renderer/Mesh.hpp>
#include <Renderer/Shader.hpp>
#include <Renderer/Texture.hpp>

#include <cstdint>
#include <memory>
#include <string>

namespace libprojectM {
namespace MilkdropPreset {

class PresetFileParser;
class PresetState;

/**
 * @brief The sprite of a preset.
 */
class Sprite
{
public:
    /**
     * @brief The point in the drawing order at which the sprite is drawn.
     */
    enum class Layer : int
    {
        Top = 0,          //!< Over the final image.
        AboveWarp = 1,    //!< After warping the previous image, under everything else.
        AboveShapes = 2,  //!< After the custom shapes.
        AboveWaves = 3,   //!< After the custom waveforms.
        AboveBorders = 4  //!< After the default waveform and the borders.
    };

    /**
     * @brief How the sprite is mixed with the image below.
     */
    enum class BlendMode : int
    {
        Blend = 0,          //!< Uses the opacity, but not the transparency of the image.
        Decal = 1,          //!< Replaces the image below.
        Additive = 2,       //!< Adds the colors.
        SourceColor = 3,    //!< Dark colors are transparent.
        ColorKey = 4,       //!< Uses the transparency of the image.
        Multiplicative = 5, //!< Multiplies the colors.
        Subtractive = 6,    //!< Bright colors darken the image below.
        Invert = 7,         //!< Inverted colors.
        CutOff = 8,         //!< Uses the transparency of the image, with bright tints reversed.
        Darken = 9,         //!< Multiplies with brightened colors.
        Vivid = 10          //!< Adds the doubled colors.
    };

    Sprite();

    /**
     * @brief Reads the sprite settings from the preset.
     * @param parsedFile The preset data.
     */
    void Initialize(const PresetFileParser& parsedFile);

    /**
     * @brief Loads the image, if the preset has a sprite.
     * @param presetState The preset state.
     */
    void LoadImage(const PresetState& presetState);

    /**
     * @brief Draws the sprite to the current framebuffer if it belongs to the given layer.
     *
     * Not used for the Top layer, which needs another framebuffer for burning in the sprite.
     *
     * @param presetState The preset state.
     * @param layer The current layer.
     */
    void DrawLayer(const PresetState& presetState, Layer layer);

    /**
     * @brief Returns if the sprite has to be drawn over the final image.
     * @return true if there is a sprite, and it's drawn on top.
     */
    auto IsOnTop() const -> bool;

    /**
     * @brief Returns if the sprite is also drawn to the image fed back into the next frame.
     * @return true if the sprite is burned in.
     */
    auto BurnsIn() const -> bool;

    /**
     * @brief Draws the sprite to the current framebuffer.
     * @param presetState The preset state.
     */
    void Draw(const PresetState& presetState);

private:
    std::string m_name;           //!< The file name of the image. Empty if there is no sprite.
    uint32_t m_colorKey{0};       //!< This color becomes transparent.
    int m_layer{0};               //!< The layer, see Layer. Unknown layers are drawn on top.
    int m_blendMode{4};           //!< The blend mode, see BlendMode.
    float m_opacity{1.0f};        //!< Opacity.
    bool m_burn{true};            //!< Also draw to the image fed back into the next frame.
    float m_x{0.0f};              //!< Horizontal offset from the center.
    float m_y{0.0f};              //!< Vertical offset from the center.
    float m_sizeX{-0.5f};         //!< Added to the normal width.
    float m_sizeY{-0.5f};         //!< Added to the normal height.
    int m_rotation{0};            //!< 0: not rotating, 1 or 2: the direction.
    float m_rotationSpeed{0.0f};  //!< Rotation speed in radians per second.
    float m_repeatX{1.0f};        //!< Number of horizontal repeats.
    float m_repeatY{1.0f};        //!< Number of vertical repeats.

    std::shared_ptr<Renderer::Texture> m_texture; //!< The image.
    Renderer::Shader m_shader;                    //!< The shader for all blend modes.
    Renderer::Mesh m_mesh;                        //!< The rectangle with the image.
};

} // namespace MilkdropPreset
} // namespace libprojectM
