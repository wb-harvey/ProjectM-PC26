/**
 * @file ColorFormat.hpp
 * @brief Selects the texture format of the internal render targets.
 */
#pragma once

#include <cstdint>

namespace libprojectM {
namespace Renderer {

/**
 * @brief The pixel formats of textures. Data passed to a texture has the same format.
 */
enum class ColorFormat : uint8_t
{
    None,           //!< Not a valid format.
    R8,             //!< Only red, 8 bits.
    RG8,            //!< Red and green, 8 bits each.
    RGB8,           //!< Red, green and blue, 8 bits each. There is no alpha channel, reading it gives 1.
    RGBA8,          //!< Red, green, blue and alpha, 8 bits each.
    BGRA8,          //!< Same as RGBA8, but the data starts with blue. The order is kept as it is in OpenGL ES.
    RGB10A2,        //!< Red, green and blue with 10 bits each, and 2 bits for alpha.
    R16F,           //!< Only red, as a 16-bit floating-point number. The data has 32 bits.
    RG16F,          //!< Red and green, as 16-bit floating-point numbers. The data has 32 bits each.
    RGBA16F,        //!< Red, green, blue and alpha, as 16-bit floating-point numbers. The data has 32 bits each.
    RGBA32F,        //!< Red, green, blue and alpha, as 32-bit floating-point numbers.
    Depth16,        //!< A depth buffer with 16 bits.
    Stencil8,       //!< A stencil buffer with 8 bits.
    Depth24Stencil8 //!< A depth buffer with 24 bits, combined with a stencil buffer with 8 bits.
};

/**
 * @brief Returns the format to use for internal render targets.
 *
 * If the framebuffer the application draws to has more than 8 bits per color channel, the
 * internal images use 10 bits per channel, so the additional precision is not lost before the
 * frame gets there. RGB10A2 is color-renderable in OpenGL 3.3 and OpenGL ES 3.0 and, like
 * the 8-bit format, stores values clamped to the 0..1 range.
 *
 * @param targetColorBits Bits per color channel of the framebuffer the frame is drawn to.
 * @return The color format for the internal render targets.
 */
inline auto RenderTargetColorFormat(int targetColorBits) -> ColorFormat
{
    if (targetColorBits > 8)
    {
        return ColorFormat::RGB10A2;
    }

    return ColorFormat::RGBA8;
}

} // namespace Renderer
} // namespace libprojectM
