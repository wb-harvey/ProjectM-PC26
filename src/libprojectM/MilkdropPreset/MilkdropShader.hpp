/**
 * @file MilkdropShader.hpp
 * @brief Holds a warp or composite shader of Milkdrop presets.
 *
 * This class wraps the conversion from HLSL shader code to GLSL and also manages the
 * drawing.
 */
#pragma once

#include "BlurTexture.hpp"

#include <Renderer/Shader.hpp>
#include <Renderer/TextureManager.hpp>

#include <array>
#include <set>
#include <utility>
#include <vector>

namespace M4 {
class HLSLTree;
} // namespace M4

namespace libprojectM {
namespace MilkdropPreset {

class PerFrameContext;
class PresetState;

/**
 * @brief Holds a warp or composite shader of Milkdrop presets.
 * Also does the required shader translation from HLSL to GLSL using hlslparser.
 */
class MilkdropShader
{
public:
    enum class ShaderType
    {
        WarpShader,      //!< Warp shader
        CompositeShader, //!< Composite shader
        BufferShader     //!< Shader of a buffer in .milk3 presets
    };

    /**
     * constructor.
     * @param type The preset shader type.
     */
    explicit MilkdropShader(ShaderType type);

    /**
     * @brief Translates and compiles the shader code.
     * @param presetShaderCode The preset shader code.
     */
    void LoadCode(const std::string& presetShaderCode);

    /**
     * @brief Removes the sampler and texsize declarations of the preset from the preprocessed shader code.
     * These are declared by projectM itself. Doesn't require an OpenGL context.
     * @param program The preprocessed program code to work on.
     */
    static void RemoveSamplerAndTexSizeDeclarations(std::string& program);

    /**
     * @brief Loads the required texture references into the shader.
     * Binds the underlying shader program.
     * @param presetState The preset state to pull the values and textures from.
     */
    void LoadTexturesAndCompile(PresetState& presetState);

    /**
     * @brief Returns the names of samplers declared without the "sampler_" prefix.
     *
     * Milkdrop loads a texture for every sampler a shader uses, whatever its name, so a declaration
     * like "sampler mytexture;" uses the texture "mytexture". This finds such declarations
     * ("sampler", "sampler2D" or "sampler3D", followed by a name and a semicolon).
     * Doesn't require an OpenGL context.
     * @param code The shader code, with comments already removed.
     * @return The names of the samplers declared without the prefix.
     */
    static auto FindUnprefixedSamplers(const std::string& code) -> std::set<std::string>;

    /**
     * @brief Loads all required shader variables into the uniforms.
     * Binds the underlying shader program.
     * @param presetState The preset state to pull the values from.
     * @param perFrameContext The per-frame context with dynamically calculated values.
     */
    void LoadVariables(const PresetState& presetState, const PerFrameContext& perFrameContext);

    /**
     * @brief Sets the size of the image drawn by this shader, if it differs from the viewport. Call after LoadVariables().
     */
    void SetImageSize(int width, int height) const;

    /**
     * @brief Removes the samplers from the texture units, as those of a buffer don't suit other textures.
     */
    void UnbindSamplers();

    /**
     * @brief Returns the contained shader.
     * @return The shader program wrapper.
     */
    auto Shader() -> Renderer::Shader&;

    /**
     * @brief Prepares the shader code to be translated into GLSL.
     * Doesn't require an OpenGL context.
     * @param program The program code to work on.
     * @param type The type of the shader the code belongs to.
     * @throws Renderer::ShaderException if the code is empty or misses the shader_body entry point or braces.
     */
    static void PreprocessPresetShader(std::string& program, ShaderType type);

private:
    /**
     * @brief Creates the entry point of a shader with a mainImage() function, and adds the header.
     * @param program The translated code to work on.
     */
    void PreprocessMainImage(std::string& program) const;

    /**
     * @brief Searches for sampler references in the program and stores them in m_samplerNames.
     * @param program The program code to work on.
     */
    void GetReferencedSamplers(const std::string& program);

    /**
     * @brief Removes the declarations of samplers, but keeps them as parameters of functions.
     * @param program The program code to work on.
     */
    static void RemoveSamplerDeclarations(std::string& program);

    /**
     * @brief Translates the HLSL shader into GLSL.
     * @param presetState The preset state to pull the blur textures from.
     * @param program The shader to transpile.
     */
    void TranspileHLSLShader(const PresetState& presetState, std::string& program);

    /**
     * @brief Compiles the parsed shader code for Direct3D 11.
     * @param tree The syntax tree of the shader.
     */
    void CompileHLSL(M4::HLSLTree& tree);

    /**
     * @brief Rewrites the NaN-safe multiply helpers from an if/else into a single select.
     * @param glsl The generated GLSL code.
     * @return false if the code contains none of the helpers, so a retry would compile the same code again.
     */
    static auto UseSelectForAltMult(std::string& glsl) -> bool;

    /**
     * @brief Updates the requested blur level if higher than before.
     * Also adds the required samplers.
     * @param requestedLevel The requested blur level.
     */
    void UpdateMaxBlurLevel(BlurTexture::BlurLevel requestedLevel);

    ShaderType m_type{ShaderType::WarpShader}; //!< Type of this shader.
    std::string m_fragmentShaderCode;          //!< The original preset fragment shader code.
    std::string m_preprocessedCode;            //!< The preprocessed preset shader code.

    std::set<std::string> m_samplerNames;                                        //!< All sampler names referenced in the shader code.
    std::set<std::string> m_plainSamplerNames;                                   //!< Samplers declared without the "sampler_" prefix.
    std::vector<Renderer::TextureSamplerDescriptor> m_mainTextureDescriptors;              //!< Descriptors for all main texture references.
    std::vector<Renderer::TextureSamplerDescriptor> m_textureSamplerDescriptors;           //!< Descriptors of all referenced samplers in the shader code.
    std::vector<std::pair<int, Renderer::TextureSamplerDescriptor>> m_bufferTextureDescriptors; //!< Index and descriptor of all referenced buffers.
    bool m_isMainImage{false};                                                   //!< true if the code has a mainImage() function as in Shadertoy.
    int m_usedTextureUnits{0};                                                   //!< Number of texture units used in the last LoadVariables() call.
    BlurTexture::BlurLevel m_maxBlurLevelRequired{BlurTexture::BlurLevel::None}; //!< Max blur level of main texture required by this shader.

    std::array<float, 4> m_randValues{};               //!< Random values which don't change every frame.
    std::array<glm::vec3, 20> m_randTranslation{};     //!< Random translation vectors which don't change every frame.
    std::array<glm::vec3, 20> m_randRotationCenters{}; //!< Random rotation center vectors which don't change every frame.
    std::array<glm::vec3, 20> m_randRotationSpeeds{};  //!< Random rotation speeds which don't change every frame.

    Renderer::Shader m_shader;
};

} // namespace MilkdropPreset
} // namespace libprojectM
