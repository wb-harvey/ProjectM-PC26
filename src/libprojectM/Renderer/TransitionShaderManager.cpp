#include "Renderer/TransitionShaderManager.hpp"

#include "BuiltInTransitionsResources.hpp"
#include "Renderer/Graphics.hpp"

namespace libprojectM {
namespace Renderer {

TransitionShaderManager::TransitionShaderManager()
    : m_mersenneTwister(m_randomDevice())
{
    bool const isHlsl = Graphics::Get().Language() == ShaderLanguage::HLSL;
    m_transitionShaders = {CompileTransitionShader(isHlsl ? kTransitionShaderBuiltInCircleHlsl50 : kTransitionShaderBuiltInCircleGlsl330),
                           CompileTransitionShader(isHlsl ? kTransitionShaderBuiltInPlasmaHlsl50 : kTransitionShaderBuiltInPlasmaGlsl330),
                           CompileTransitionShader(isHlsl ? kTransitionShaderBuiltInSimpleBlendHlsl50 : kTransitionShaderBuiltInSimpleBlendGlsl330),
                           CompileTransitionShader(isHlsl ? kTransitionShaderBuiltInSweepHlsl50 : kTransitionShaderBuiltInSweepGlsl330),
                           CompileTransitionShader(isHlsl ? kTransitionShaderBuiltInWarpHlsl50 : kTransitionShaderBuiltInWarpGlsl330),
                           CompileTransitionShader(isHlsl ? kTransitionShaderBuiltInZoomBlurHlsl50 : kTransitionShaderBuiltInZoomBlurGlsl330)};
}

auto TransitionShaderManager::RandomTransition() -> std::shared_ptr<Shader>
{
    if (m_transitionShaders.empty())
    {
        return {};
    }

    return m_transitionShaders.at(m_mersenneTwister() % m_transitionShaders.size());
}

auto TransitionShaderManager::CompileTransitionShader(const std::string& shaderBodyCode) -> std::shared_ptr<Shader>
{
    bool const isHlsl = Graphics::Get().Language() == ShaderLanguage::HLSL;

    std::string const versionHeader(isHlsl ? "" : Shader::VersionHeaderWithDefaultPrecision());
    std::string fragmentShaderSource(versionHeader);
    fragmentShaderSource.append(isHlsl ? kTransitionShaderHeaderHlsl50 : kTransitionShaderHeaderGlsl330);
    fragmentShaderSource.append("\n");
    fragmentShaderSource.append(shaderBodyCode);
    fragmentShaderSource.append("\n");
    fragmentShaderSource.append(isHlsl ? kTransitionShaderMainHlsl50 : kTransitionShaderMainGlsl330);

    try
    {
        auto transitionShader = std::make_shared<Shader>();
        transitionShader->CompileProgram(versionHeader + (isHlsl ? kTransitionVertexShaderHlsl50 : kTransitionVertexShaderGlsl330), fragmentShaderSource);
        return transitionShader;
    }
    catch (const ShaderException&)
    {
        // ToDo: Log proper shader compile error once logging API is in place
        return {};
    }
}

} // namespace Renderer
} // namespace libprojectM
