/**
 * @file ShadertoyCode.hpp
 * @brief Translates shaders written in the style of Shadertoy, which .milk3 files of MilkDrop 3 can contain.
 */
#pragma once

#include <string>

namespace libprojectM {
namespace MilkdropPreset {

/**
 * @brief Turns the GLSL names in a shader with a mainImage() function into the HLSL ones of all other preset shaders.
 *
 * Only the names are translated. As in MilkDrop, matrices are used as in HLSL.
 */
class ShadertoyCode
{
public:
    ShadertoyCode() = delete;

    /**
     * @brief Checks if a shader is written in the style of Shadertoy.
     * @param code The shader code.
     * @return true if the code has a mainImage() function and no shader_body.
     */
    static auto IsMainImage(const std::string& code) -> bool;

    /**
     * @brief Translates the names of types, functions and channels.
     * @param code The shader code.
     * @return The translated code, without comments.
     */
    static auto Translate(const std::string& code) -> std::string;

    /**
     * @brief Puts "md_" in front of all MilkDrop values in the shader header, e.g. "bass" becomes "md_bass".
     * @param header The header used for the shaders in MilkDrop style.
     * @return The changed header.
     */
    static auto PrefixHeader(const std::string& header) -> std::string;

    /**
     * @brief Returns the names of Shadertoy for the resolution, time, mouse and date.
     * Used in the header of all buffers, and in those with a mainImage() function.
     */
    static auto Values() -> std::string;

    /**
     * @brief Returns the functions called by translated code.
     */
    static auto Functions() -> std::string;
};

} // namespace MilkdropPreset
} // namespace libprojectM
