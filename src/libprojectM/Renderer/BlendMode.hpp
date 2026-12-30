#pragma once

#include "Renderer/Graphics.hpp"

namespace libprojectM {
namespace Renderer {

/**
 * A simple wrapper class around the blend mode functionality of the graphics API.
 */
class BlendMode
{
public:
    /**
     * Available blend functions.
     * @see https://registry.khronos.org/OpenGL-Refpages/gl4/html/glBlendFunc.xhtml
     */
    using Function = BlendFunction;

    BlendMode() = delete;

    /**
     * @brief Enables or disables blending and sets the blend functions.
     * A convenience wrapper around BlendMode::SetBlendActive() and BlendMode::SetBlendFunction().
     * @param enable If true, blending is enabled, otherwise disabled.
     * @param srcFunc The blend function to determine the source color.
     * @param dstFunc the blend function to determine the destination color.
     */
    static void Set(bool enable, Function srcFunc, Function dstFunc);

    /**
     * Enables or disables blending.
     * @param enable If true, blending is enabled, otherwise disabled.
     */
    static void SetBlendActive(bool enable);

    /**
     * Sets the blend functions.
     * @param srcFunc The blend function to determine the source color.
     * @param dstFunc the blend function to determine the destination color.
     */
    static void SetBlendFunction(Function srcFunc, Function dstFunc);

    /**
     * Sets separate blend functions for the colors and the alpha channel.
     * @param srcFunc The blend function to determine the source color.
     * @param dstFunc The blend function to determine the destination color.
     * @param srcAlphaFunc The blend function to determine the source alpha value.
     * @param dstAlphaFunc The blend function to determine the destination alpha value.
     */
    static void SetBlendFunction(Function srcFunc, Function dstFunc, Function srcAlphaFunc, Function dstAlphaFunc);
};

} // namespace Renderer
} // namespace libprojectM
