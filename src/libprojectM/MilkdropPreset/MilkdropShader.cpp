#include "MilkdropShader.hpp"

#include "PresetState.hpp"
#include "ShadertoyCode.hpp"
#include "Utils.hpp"

#include <MilkdropStaticShaders.hpp>

#include <GLSLGenerator.h>
#include <HLSLGenerator.h>
#include <HLSLParser.h>
#include <Logging.hpp>

#include <Renderer/Graphics.hpp>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <map>
#include <regex>
#include <set>
#include <sstream>

namespace libprojectM {
namespace MilkdropPreset {

using libprojectM::MilkdropPreset::MilkdropStaticShaders;

static auto floatRand = []() { return static_cast<float>(rand() % 7381) / 7380.0f; };

static const std::regex texSizeDeclaration("float4\\s+texsize_.*");

MilkdropShader::MilkdropShader(ShaderType type)
    : m_type(type)
    , m_randValues({floatRand(), floatRand(), floatRand(), floatRand()})
{
    unsigned int index = 0;
    do
    {
        for (int i = 0; i < 4; i++)
        {
            float const m_randTranslationMult = 1;
            float const rotMult = 0.9f * powf(index / 8.0f, 3.2f);
            m_randTranslation[index].x = (floatRand() * 2 - 1) * m_randTranslationMult;
            m_randTranslation[index].y = (floatRand() * 2 - 1) * m_randTranslationMult;
            m_randTranslation[index].z = (floatRand() * 2 - 1) * m_randTranslationMult;
            m_randRotationCenters[index].x = floatRand() * 6.28f;
            m_randRotationCenters[index].y = floatRand() * 6.28f;
            m_randRotationCenters[index].z = floatRand() * 6.28f;
            m_randRotationSpeeds[index].x = (floatRand() * 2 - 1) * rotMult;
            m_randRotationSpeeds[index].y = (floatRand() * 2 - 1) * rotMult;
            m_randRotationSpeeds[index].z = (floatRand() * 2 - 1) * rotMult;
            index++;
        }
    } while (index < sizeof(m_randTranslation) / sizeof(m_randTranslation[0]));
}

void MilkdropShader::LoadCode(const std::string& presetShaderCode)
{
    m_fragmentShaderCode = presetShaderCode;
    m_preprocessedCode = m_fragmentShaderCode;

    m_isMainImage = m_type != ShaderType::WarpShader && ShadertoyCode::IsMainImage(m_preprocessedCode);
    if (m_isMainImage)
    {
        m_preprocessedCode = ShadertoyCode::Translate(m_preprocessedCode);
        GetReferencedSamplers(m_preprocessedCode);
        PreprocessMainImage(m_preprocessedCode);
        return;
    }

    GetReferencedSamplers(m_preprocessedCode);
    PreprocessPresetShader(m_preprocessedCode, m_type);
}

void MilkdropShader::LoadTexturesAndCompile(PresetState& presetState)
{
    std::locale loc;

    // Now request the textures and descriptors from the texture manager.
    for (const auto& name : m_samplerNames)
    {
        std::string baseName = name;
        if (name.length() > 3 && name.at(2) == '_')
        {
            baseName = name.substr(3);
        }

        std::string lowerCaseName = Utils::ToLower(baseName);

        // The "main" and "blurX" textures are preset-specific and are not managed by TextureManager.
        if (lowerCaseName == "main")
        {
            Renderer::TextureSamplerDescriptor desc(presetState.mainTexture.lock(),
                                                    presetState.renderContext.textureManager->GetSampler(name),
                                                    name,
                                                    "main");
            m_mainTextureDescriptors.push_back(std::move(desc));
            continue;
        }

        // A few presets directly use the (undocumented) sampler name.
        if (lowerCaseName == "blur1")
        {
            UpdateMaxBlurLevel(BlurTexture::BlurLevel::Blur1);
            continue;
        }
        if (lowerCaseName == "blur2")
        {
            UpdateMaxBlurLevel(BlurTexture::BlurLevel::Blur2);
            continue;
        }
        if (lowerCaseName == "blur3")
        {
            UpdateMaxBlurLevel(BlurTexture::BlurLevel::Blur3);
            continue;
        }

        // The spectrum is updated in every frame and belongs to the preset, too.
        if (lowerCaseName == "fft")
        {
            presetState.spectrumTexture.Require();
            m_textureSamplerDescriptors.emplace_back(presetState.spectrumTexture.Texture(),
                                                     presetState.spectrumTexture.Sampler(),
                                                     name,
                                                     name);
            continue;
        }

        if (lowerCaseName == "wave")
        {
            presetState.waveTexture.Require();
            m_textureSamplerDescriptors.emplace_back(presetState.waveTexture.Texture(),
                                                     presetState.waveTexture.Sampler(),
                                                     name,
                                                     name);
            continue;
        }

        // The buffers of .milk3 presets are swapped in every frame.
        if (lowerCaseName.length() == 4 && lowerCaseName.compare(0, 3, "buf") == 0 && lowerCaseName[3] >= 'a' && lowerCaseName[3] < 'a' + BufferCount)
        {
            int const index = lowerCaseName[3] - 'a';
            auto const& buffer = presetState.buffers.at(index);
            auto sampler = presetState.renderContext.textureManager->GetSampler(name);
            if (buffer.texture && buffer.mipmap)
            {
                sampler = std::make_shared<Renderer::Sampler>(sampler->WrapMode(), sampler->FilterMode() == Renderer::TextureFilter::Nearest ? Renderer::TextureFilter::NearestMipmap : Renderer::TextureFilter::LinearMipmap);
            }
            m_bufferTextureDescriptors.emplace_back(index, Renderer::TextureSamplerDescriptor(buffer.texture ? buffer.texture : presetState.BlackTexture(), sampler, name, baseName));
            continue;
        }

        if (lowerCaseName == "webcam")
        {
            m_textureSamplerDescriptors.emplace_back(presetState.BlackTexture(), presetState.renderContext.textureManager->GetSampler(name), name, baseName);
            continue;
        }

        // Random textures need special treatment.
        if (lowerCaseName.length() >= 6 &&
            lowerCaseName.substr(0, 4) == "rand" && std::isdigit(lowerCaseName.at(4), loc) && std::isdigit(lowerCaseName.at(5), loc))
        {
            // First look up the random texture index in the preset state so the texture matches between warp and composite shaders
            int randomSlot = -1;
            try
            {
                randomSlot = std::stoi(lowerCaseName.substr(4, 2));
            }
            catch (...) // Ignore any conversion errors.
            {
            }

            if (randomSlot >= 0 && randomSlot <= 15)
            {
                if (presetState.randomTextureDescriptors.find(randomSlot) != presetState.randomTextureDescriptors.end())
                {
                    // Use the texture already assigned to this slot, but with the sampler name used in this shader.
                    // The other shader might have used it with a different prefix, e.g. "rand00" and "rand00_smalltiled".
                    const auto& slotDescriptor = presetState.randomTextureDescriptors.at(randomSlot);
                    m_textureSamplerDescriptors.emplace_back(slotDescriptor.Texture(), slotDescriptor.Sampler(), name, name);
                    continue;
                }

                // Slot empty, request a new random texture.
                auto desc = presetState.renderContext.textureManager->GetRandomTexture(name);

                // Also store a copy in preset state!
                presetState.randomTextureDescriptors.insert({randomSlot, desc});

                m_textureSamplerDescriptors.push_back(std::move(desc));
                continue;
            }

            // Fall through if slot number is out of range and treat as normal texture.
        }

        auto desc = presetState.renderContext.textureManager->GetTexture(name);
        m_textureSamplerDescriptors.push_back(std::move(desc));
    }

    // Now that we have the textures, transpile the code.
    TranspileHLSLShader(presetState, m_preprocessedCode);

    // Update blur texture level if shader was compiled successfully.
    presetState.blurTexture.SetRequiredBlurLevel(m_maxBlurLevelRequired);
}

void MilkdropShader::LoadVariables(const PresetState& presetState, const PerFrameContext& perFrameContext)
{
    // These are the inputs: http://www.geisswerks.com/milkdrop/milkdrop_preset_authoring.html#3f6

    auto floatTime = static_cast<float>(presetState.renderContext.time);
    auto timeSincePresetStartWrapped = floatTime - static_cast<int>(floatTime / 10000.0) * 10000;
    auto mipX = logf(static_cast<float>(presetState.renderContext.viewportSizeX)) / logf(2.0f);
    auto mipY = logf(static_cast<float>(presetState.renderContext.viewportSizeY)) / logf(2.0f);
    auto mipAvg = 0.5f * (mipX + mipY);

    BlurTexture::Values blurMin;
    BlurTexture::Values blurMax;
    BlurTexture::GetSafeBlurMinMaxValues(perFrameContext, blurMin, blurMax);

    m_shader.Bind();

    m_shader.SetUniformMat4x4("vertex_transformation", PresetState::orthogonalProjection);

    m_shader.SetUniformFloat4("rand_frame", {floatRand(),
                                             floatRand(),
                                             floatRand(),
                                             floatRand()});
    m_shader.SetUniformFloat4("rand_preset", {m_randValues[0],
                                              m_randValues[1],
                                              m_randValues[2],
                                              m_randValues[3]});

    m_shader.SetUniformFloat4("_c0", {presetState.renderContext.aspectX,
                                      presetState.renderContext.aspectY,
                                      1.0f / presetState.renderContext.aspectX,
                                      1.0f / presetState.renderContext.aspectY});
    m_shader.SetUniformFloat4("_c1", {0.0,
                                      0.0,
                                      0.0,
                                      0.0});
    m_shader.SetUniformFloat4("_c2", {timeSincePresetStartWrapped,
                                      presetState.renderContext.fps,
                                      presetState.renderContext.frame,
                                      presetState.renderContext.progress});
    m_shader.SetUniformFloat4("_c3", {presetState.audioData.bass,
                                      presetState.audioData.mid,
                                      presetState.audioData.treb,
                                      presetState.audioData.vol});
    m_shader.SetUniformFloat4("_c4", {presetState.audioData.bassAtt,
                                      presetState.audioData.midAtt,
                                      presetState.audioData.trebAtt,
                                      presetState.audioData.volAtt});
    m_shader.SetUniformFloat4("_c5", {blurMax[0] - blurMin[0],
                                      blurMin[0],
                                      blurMax[1] - blurMin[1],
                                      blurMin[1]});
    m_shader.SetUniformFloat4("_c6", {blurMax[2] - blurMin[2],
                                      blurMin[2],
                                      blurMin[0],
                                      blurMax[0]});
    m_shader.SetUniformFloat4("_c7", {presetState.renderContext.viewportSizeX,
                                      presetState.renderContext.viewportSizeY,
                                      1.0f / static_cast<float>(presetState.renderContext.viewportSizeX),
                                      1.0f / static_cast<float>(presetState.renderContext.viewportSizeY)});

    m_shader.SetUniformFloat4("_c8", {0.5f + 0.5f * cosf(floatTime * 0.329f + 1.2f),
                                      0.5f + 0.5f * cosf(floatTime * 1.293f + 3.9f),
                                      0.5f + 0.5f * cosf(floatTime * 5.070f + 2.5f),
                                      0.5f + 0.5f * cosf(floatTime * 20.051f + 5.4f)});

    m_shader.SetUniformFloat4("_c9", {0.5f + 0.5f * sinf(floatTime * 0.329f + 1.2f),
                                      0.5f + 0.5f * sinf(floatTime * 1.293f + 3.9f),
                                      0.5f + 0.5f * sinf(floatTime * 5.070f + 2.5f),
                                      0.5f + 0.5f * sinf(floatTime * 20.051f + 5.4f)});

    m_shader.SetUniformFloat4("_c10", {0.5f + 0.5f * cosf(floatTime * 0.0050f + 2.7f),
                                       0.5f + 0.5f * cosf(floatTime * 0.0085f + 5.3f),
                                       0.5f + 0.5f * cosf(floatTime * 0.0133f + 4.5f),
                                       0.5f + 0.5f * cosf(floatTime * 0.0217f + 3.8f)});

    m_shader.SetUniformFloat4("_c11", {0.5f + 0.5f * sinf(floatTime * 0.0050f + 2.7f),
                                       0.5f + 0.5f * sinf(floatTime * 0.0085f + 5.3f),
                                       0.5f + 0.5f * sinf(floatTime * 0.0133f + 4.5f),
                                       0.5f + 0.5f * sinf(floatTime * 0.0217f + 3.8f)});

    m_shader.SetUniformFloat4("_c12", {mipX,
                                       mipY,
                                       mipAvg,
                                       0});
    m_shader.SetUniformFloat4("_c13", {blurMin[1],
                                       blurMax[1],
                                       blurMin[2],
                                       blurMax[2]});
    // In shaders, 0 is the top of the image. In equations, it's the bottom.
    auto const& mouse = presetState.renderContext;
    m_shader.SetUniformFloat4("_c14", {mouse.mouseX,
                                       mouse.mouseY < 0.0f ? -1.0f : 1.0f - mouse.mouseY,
                                       mouse.mouseDown ? 1.0f : 0.0f,
                                       mouse.mouseReleased ? 1.0f : 0.0f});
    auto const& clock = presetState.clock;
    m_shader.SetUniformFloat4("_c15", {static_cast<float>(clock.hour),
                                       static_cast<float>(clock.minute),
                                       static_cast<float>(clock.second),
                                       static_cast<float>(clock.TotalSeconds())});
    m_shader.SetUniformFloat4("_c16", {static_cast<float>(clock.year),
                                       static_cast<float>(clock.month),
                                       static_cast<float>(clock.day),
                                       static_cast<float>(clock.weekday)});

    auto const& extra = presetState.audioData.extra;
    for (size_t i = 0; i < Audio::ExtraValueCount; i += 4)
    {
        // The values are packed in the order of the enumeration, see the macros in the shader header.
        m_shader.SetUniformFloat4(("_a" + std::to_string(i / 4)).c_str(), {extra[i], extra[i + 1], extra[i + 2], extra[i + 3]});
    }

    std::array<glm::mat4, 24> tempMatrices{};

    // write matrices
    for (int i = 0; i < 20; i++)
    {
        glm::mat4 const rotationX = glm::rotate(glm::mat4(1.0f), m_randRotationCenters[i].x + m_randRotationSpeeds[i].x * floatTime, glm::vec3(1.0f, 0.0f, 0.0f));
        glm::mat4 const rotationY = glm::rotate(glm::mat4(1.0f), m_randRotationCenters[i].y + m_randRotationSpeeds[i].y * floatTime, glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 const rotationZ = glm::rotate(glm::mat4(1.0f), m_randRotationCenters[i].z + m_randRotationSpeeds[i].z * floatTime, glm::vec3(0.0f, 0.0f, 1.0f));

        glm::mat4 const randomTranslation = glm::translate(glm::mat4(1.0f), glm::vec3(m_randTranslation[i].x, m_randTranslation[i].y, m_randTranslation[i].z));

        tempMatrices[i] = randomTranslation * rotationX;
        tempMatrices[i] = rotationZ * tempMatrices[i];
        tempMatrices[i] = rotationY * tempMatrices[i];
    }

    // the last 4 are totally random, each frame
    for (int i = 20; i < 24; i++)
    {
        glm::mat4 const rotationX = glm::rotate(glm::mat4(1.0f), floatRand() * 6.28f, glm::vec3(1.0f, 0.0f, 0.0f));
        glm::mat4 const rotationY = glm::rotate(glm::mat4(1.0f), floatRand() * 6.28f, glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat4 const rotationZ = glm::rotate(glm::mat4(1.0f), floatRand() * 6.28f, glm::vec3(0.0f, 0.0f, 1.0f));

        glm::mat4 const randomTranslation = glm::translate(glm::mat4(1.0f), glm::vec3(floatRand(), floatRand(), floatRand()));

        tempMatrices[i] = randomTranslation * rotationX;
        tempMatrices[i] = rotationZ * tempMatrices[i];
        tempMatrices[i] = rotationY * tempMatrices[i];
    }

    m_shader.SetUniformMat3x4("rot_s1", tempMatrices[0]);
    m_shader.SetUniformMat3x4("rot_s2", tempMatrices[1]);
    m_shader.SetUniformMat3x4("rot_s3", tempMatrices[2]);
    m_shader.SetUniformMat3x4("rot_s4", tempMatrices[3]);
    m_shader.SetUniformMat3x4("rot_d1", tempMatrices[4]);
    m_shader.SetUniformMat3x4("rot_d2", tempMatrices[5]);
    m_shader.SetUniformMat3x4("rot_d3", tempMatrices[6]);
    m_shader.SetUniformMat3x4("rot_d4", tempMatrices[7]);
    m_shader.SetUniformMat3x4("rot_f1", tempMatrices[8]);
    m_shader.SetUniformMat3x4("rot_f2", tempMatrices[9]);
    m_shader.SetUniformMat3x4("rot_f3", tempMatrices[10]);
    m_shader.SetUniformMat3x4("rot_f4", tempMatrices[11]);
    m_shader.SetUniformMat3x4("rot_vf1", tempMatrices[12]);
    m_shader.SetUniformMat3x4("rot_vf2", tempMatrices[13]);
    m_shader.SetUniformMat3x4("rot_vf3", tempMatrices[14]);
    m_shader.SetUniformMat3x4("rot_vf4", tempMatrices[15]);
    m_shader.SetUniformMat3x4("rot_uf1", tempMatrices[16]);
    m_shader.SetUniformMat3x4("rot_uf2", tempMatrices[17]);
    m_shader.SetUniformMat3x4("rot_uf3", tempMatrices[18]);
    m_shader.SetUniformMat3x4("rot_uf4", tempMatrices[19]);
    m_shader.SetUniformMat3x4("rot_rand1", tempMatrices[20]);
    m_shader.SetUniformMat3x4("rot_rand2", tempMatrices[21]);
    m_shader.SetUniformMat3x4("rot_rand3", tempMatrices[22]);
    m_shader.SetUniformMat3x4("rot_rand4", tempMatrices[23]);

    // set program uniform "_q[a-p]" values (_qa.x, _qa.y, _qa.z, _qa.w, _qb.x, _qb.y ... ) alias q[1-64]
    for (int i = 0; i < QVarCount; i += 4)
    {
        std::string varName = "_q";
        varName.push_back(static_cast<char>('a' + i / 4));
        m_shader.SetUniformFloat4(varName.c_str(), {presetState.frameQVariables[i],
                                                    presetState.frameQVariables[i + 1],
                                                    presetState.frameQVariables[i + 2],
                                                    presetState.frameQVariables[i + 3]});
    }

    if (m_isMainImage || m_type == ShaderType::BufferShader)
    {
        auto const& values = presetState.shadertoy;
        SetImageSize(presetState.renderContext.viewportSizeX, presetState.renderContext.viewportSizeY);
        m_shader.SetUniformFloat4("_b1", {values.time, values.delta, static_cast<float>(values.frame), presetState.renderContext.fps});
        m_shader.SetUniformFloat4("_b2", {values.mouse[0], values.mouse[1], values.mouse[2], values.mouse[3]});
        m_shader.SetUniformFloat4("_b3", {values.date[0], values.date[1], values.date[2], values.date[3]});
    }

    // Bind all texture and sampler descriptors. This includes the main and blur textures.
    int textureUnit{0};
    for (auto& desc : m_mainTextureDescriptors)
    {
        // Update main texture, swaps every frame.
        desc.Texture(presetState.mainTexture);
        desc.Bind(textureUnit, m_shader);
        textureUnit++;
    }
    for (auto& desc : m_bufferTextureDescriptors)
    {
        auto const& texture = presetState.buffers.at(desc.first).texture;
        if (texture)
        {
            desc.second.Texture(texture);
        }
        desc.second.Bind(textureUnit, m_shader);
        textureUnit++;
    }
    presetState.blurTexture.Bind(textureUnit, m_shader);
    for (auto& desc : m_textureSamplerDescriptors)
    {
        if (desc.Empty())
        {
            desc.TryUpdate(*presetState.renderContext.textureManager);
        }
        desc.Bind(textureUnit, m_shader);
        textureUnit++;
    }
    m_usedTextureUnits = textureUnit;
}

void MilkdropShader::SetImageSize(int width, int height) const
{
    m_shader.SetUniformFloat4("_b0", {width, height, 1.0f / static_cast<float>(width), 1.0f / static_cast<float>(height)});
}

void MilkdropShader::UnbindSamplers()
{
    if (m_bufferTextureDescriptors.empty())
    {
        return;
    }
    for (int unit = 0; unit < m_usedTextureUnits; unit++)
    {
        Renderer::Sampler::Unbind(unit);
    }
}

auto MilkdropShader::Shader() -> Renderer::Shader&
{
    return m_shader;
}

void MilkdropShader::PreprocessPresetShader(std::string& program, ShaderType type)
{
    std::string shaderTypeString = "composite";
    if (type == ShaderType::WarpShader)
    {
        shaderTypeString = "warp";
    }
    else if (type == ShaderType::BufferShader)
    {
        shaderTypeString = "buffer";
    }

    if (program.length() <= 0)
    {
        throw Renderer::ShaderException("[MilkdropShader] Preset " + shaderTypeString + " shader is declared, but empty.");
    }

    size_t found;

    // Remove "= sampler_state {...}" from sampler declarations. Milkdrop ignores the settings in it, only the
    // sampler's name counts.
    // Use a comment-stripped copy for searching so commented-out sampler_state blocks are skipped.
    // StripComments preserves string length, so positions map 1:1 to the original as long as both are changed alike.
    std::string stripped = Utils::StripComments(program);
    found = stripped.find("sampler_state");
    while (found != std::string::npos)
    {
        auto const startPos = stripped.rfind('=', found);
        auto const endPos = stripped.find('}', found);
        if (endPos == std::string::npos)
        {
            // No closing brace.
            break;
        }

        // Only remove the block if it is assigned to something, so unrelated code is never removed.
        if (startPos == std::string::npos || stripped.find_first_not_of(" \t\r\n", startPos + 1) != found)
        {
            found = stripped.find("sampler_state", found + 1);
            continue;
        }

        stripped.erase(startPos, endPos + 1 - startPos);
        program.erase(startPos, endPos + 1 - startPos);

        found = stripped.find("sampler_state", startPos);
    }

    // replace shader_body with entry point function
    // Use the stripped copy so a commented-out shader_body is not matched.
    found = stripped.find("shader_body");
    if (found != std::string::npos)
    {
        if (type == ShaderType::WarpShader)
        {
            program.replace(int(found), 11, R"(
void PS(float4 _vDiffuse : COLOR,
        float4 _uv : TEXCOORD0,
        float2 _rad_ang : TEXCOORD1,
        out float4 _return_value : COLOR0,
        out float4 _mv_tex_coords : COLOR1)
)");
        }
        else
        {
            program.replace(int(found), 11, R"(
void PS(float4 _vDiffuse : COLOR,
        float2 _uv : TEXCOORD0,
        float2 _rad_ang : TEXCOORD1,
        out float4 _return_value : COLOR)
)");
        }
    }
    else
    {
        LOG_DEBUG("[MilkdropShader] Failed " + shaderTypeString + " shader code:\n" + program);
        throw Renderer::ShaderException("[MilkdropShader] Preset " + shaderTypeString + " shader is missing \"shader_body\" entry point.");
    }

    // replace the "{" immediately following shader_body with some variable declarations
    found = program.find('{', found);
    if (found != std::string::npos)
    {
        std::string progMain = "{\nfloat3 ret = 0;\n";
        if (type == ShaderType::BufferShader)
        {
            // Not macros as in the other shaders: functions in the common code can use these names for their parameters.
            progMain.append("float ret_a = 1.0;\n"
                            "float2 uv = _uv;\n"
                            "float2 uv_orig = _uv;\n"
                            "float2 _polar = (_uv * 2.0 - 1.0) * _c0.xy;\n"
                            "float rad = length(_polar) / length(_c0.xy);\n"
                            "float ang = atan2(_polar.y, _polar.x);\n"
                            "if (ang < 0.0) ang += M_PI_2;\n");
        }
        if (type == ShaderType::WarpShader)
        {
            progMain.append("_mv_tex_coords.xy = _uv.xy;\n");
        }
        program.replace(int(found), 1, progMain);
    }
    else
    {
        LOG_DEBUG("[MilkdropShader] Failed " + shaderTypeString + " shader code:\n" + program);
        throw Renderer::ShaderException("[MilkdropShader] Preset " + shaderTypeString + " shader has no opening braces.");
    }

    // replace "}" with return statement (this can probably be optimized for the GLSL conversion...)
    found = program.rfind('}');
    if (found != std::string::npos)
    {
        program.replace(int(found), 1, type == ShaderType::BufferShader ? "_return_value = float4(ret.xyz, ret_a);\n"
                                                                            "}\n"
                                                                          : "_return_value = float4(ret.xyz, _vDiffuse.w);\n"
                                                                            "}\n");
    }
    else
    {
        LOG_DEBUG("[MilkdropShader] Failed " + shaderTypeString + " shader code:\n" + program);
        throw Renderer::ShaderException("[MilkdropShader] Preset " + shaderTypeString + " shader has no closing brace.");
    }

    // Find matching closing brace and cut off excess text after shader's main function
    int bracesOpen = 1;
    size_t pos = found + 1;
    for (; pos < program.length() && bracesOpen > 0; ++pos)
    {
        switch (program.at(pos))
        {
            case '/':
                // Skip line comments until EoL to prevent false counting
                if (pos < program.length() - 1 && program.at(pos + 1) == '/')
                {
                    for (; pos < program.length(); ++pos)
                    {
                        if (program.at(pos) == '\n')
                        {
                            break;
                        }
                    }
                }
                // Skip block comments to prevent false counting
                else if (pos < program.length() - 1 && program.at(pos + 1) == '*')
                {
                    pos += 2;
                    for (; pos < program.length() - 1; ++pos)
                    {
                        if (program.at(pos) == '*' && program.at(pos + 1) == '/')
                        {
                            ++pos; // skip past '/'
                            break;
                        }
                    }
                }
                continue;

            case '{':
                bracesOpen++;
                continue;

            case '}':
                bracesOpen--;
        }
    }

    if (pos < program.length() - 1)
    {
        program.resize(pos);
    }

    std::string fullSource; //!< Full shader source before translation, includes all uniforms etc.

    // First copy the generic "header" into the shader. Includes uniforms and some defines
    // to unwrap the packed 4-element uniforms into single values.
    fullSource.append(MilkdropStaticShaders::Get()->GetPresetShaderHeader());

    if (type == ShaderType::WarpShader)
    {
        fullSource.append("#define rad _rad_ang.x\n"
                          "#define ang _rad_ang.y\n"
                          "#define uv _uv.xy\n"
                          "#define uv_orig _uv.zw\n");
    }
    else if (type == ShaderType::BufferShader)
    {
        fullSource.append(ShadertoyCode::Values());
        fullSource.append("#define hue_shader _vDiffuse.xyz\n");
    }
    else
    {
        fullSource.append("#define rad _rad_ang.x\n"
                          "#define ang _rad_ang.y\n"
                          "#define uv _uv.xy\n"
                          "#define uv_orig _uv.xy\n"
                          "#define hue_shader _vDiffuse.xyz\n");
    }

    fullSource.append(program);

    program = fullSource;
}

void MilkdropShader::PreprocessMainImage(std::string& program) const
{
    // Both kinds of shaders get their coordinates from the top, but Shadertoy counts from the bottom.
    program = ShadertoyCode::PrefixHeader(MilkdropStaticShaders::Get()->GetPresetShaderHeader()) +
              ShadertoyCode::Values() +
              ShadertoyCode::Functions() +
              program + R"(
void PS(float4 _vDiffuse : COLOR,
        float2 _uv : TEXCOORD0,
        float2 _rad_ang : TEXCOORD1,
        out float4 _return_value : COLOR)
{
    float4 _color = float4(0.0, 0.0, 0.0, 0.0);
    mainImage(_color, float2(_uv.x, 1.0 - _uv.y) * _b0.xy);
    _return_value = )" +
              (m_type == ShaderType::BufferShader ? "_color" : "float4(_color.xyz, _vDiffuse.w)") + ";\n}\n";
}

void MilkdropShader::RemoveSamplerAndTexSizeDeclarations(std::string& program)
{
    // The words can also be part of a comment.
    program = Utils::StripComments(program);
    RemoveSamplerDeclarations(program);
    Utils::EraseRegexMatches(program, "float4", texSizeDeclaration);
}

void MilkdropShader::GetReferencedSamplers(const std::string& program)
{
    // Look up samplers referenced in the shader program
    m_samplerNames.clear();

    // "main" should always be present.
    m_samplerNames.insert("main");

    // Samplers can also be named via macros, e.g. "#define base main" and "tex2D(base, uv)", which the HLSL
    // preprocessor turns into "sampler_fw_main". Search the macro-expanded code as well, so these are declared.
    std::string searchCode = program;
    {
        M4::Allocator allocator;
        M4::HLSLTree tree(&allocator);
        M4::HLSLParser parser(&allocator, &tree);
        std::string expandedCode;
        if (parser.ApplyPreprocessor("", program.c_str(), program.size(), expandedCode))
        {
            searchCode.append("\n").append(expandedCode);
        }
    }

    // Strip comments so that commented-out sampler/texsize declarations are not matched.
    std::string const stripped = Utils::StripComments(searchCode);

    static constexpr auto identifierCharacters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_";

    // A macro with the value "main" becomes this sampler in the preprocessor.
    static const std::regex mainMacro("#[ \\t]*define[ \\t]+\\w+[ \\t]+main\\b", std::regex::optimize);
    if (std::regex_search(stripped, mainMacro))
    {
        m_samplerNames.insert("fw_main");
    }

    // Search for sampler usage
    auto found = stripped.find("sampler_", 0);
    while (found != std::string::npos)
    {
        found += 8;
        size_t const end = stripped.find_first_not_of(identifierCharacters, found);

        if (end != std::string::npos)
        {
            std::string const sampler = stripped.substr(static_cast<int>(found), static_cast<int>(end - found));
            // Skip "sampler_state", as it's a reserved word and not a sampler.
            if (sampler != "state" && !sampler.empty())
            {
                m_samplerNames.insert(sampler);
            }
        }

        found = stripped.find("sampler_", found);
    }

    // MilkDrop also accepts samplers without the "sampler_" prefix. The whole name is the name of the texture then.
    m_plainSamplerNames = FindUnprefixedSamplers(stripped);
    m_plainSamplerNames.erase("main");
    m_samplerNames.insert(m_plainSamplerNames.begin(), m_plainSamplerNames.end());

    // Also search for texsize usage, some presets don't reference the sampler.
    found = stripped.find("texsize_", 0);
    while (found != std::string::npos)
    {
        found += 8;
        size_t const end = stripped.find_first_not_of(identifierCharacters, found);

        if (end != std::string::npos && end > found)
        {
            std::string const sampler = stripped.substr(static_cast<int>(found), static_cast<int>(end - found));
            m_samplerNames.insert(sampler);
        }

        found = stripped.find("texsize_", found);
    }

    {
        // Remove duplicate mentions or "randXX" names, keeping the long forms only (first one will determine the actual texture loaded).
        auto samplerName = m_samplerNames.begin();
        std::locale loc;
        while (samplerName != m_samplerNames.end())
        {
            std::string lowerCaseName = Utils::ToLower(*samplerName);
            if (lowerCaseName.length() == 6 &&
                lowerCaseName.substr(0, 4) == "rand" && std::isdigit(lowerCaseName.at(4), loc) && std::isdigit(lowerCaseName.at(5), loc))
            {
                auto additionalName = samplerName;
                additionalName++;
                if (additionalName != m_samplerNames.end())
                {
                    std::string addLowerCaseName = Utils::ToLower(*additionalName);
                    if (addLowerCaseName.length() > 7 &&
                        addLowerCaseName.substr(0, 6) == lowerCaseName &&
                        addLowerCaseName[6] == '_')
                    {
                        samplerName = m_samplerNames.erase(samplerName);
                    }
                }
            }
            samplerName++;
        }
    }

    if (stripped.find("get_fft") != std::string::npos)
    {
        m_samplerNames.insert("fft");
    }
    if (stripped.find("get_wave") != std::string::npos)
    {
        m_samplerNames.insert("wave");
    }

    if (stripped.find("GetBlur3") != std::string::npos)
    {
        UpdateMaxBlurLevel(BlurTexture::BlurLevel::Blur3);
    }
    else if (stripped.find("GetBlur2") != std::string::npos)
    {
        UpdateMaxBlurLevel(BlurTexture::BlurLevel::Blur2);
    }
    else if (stripped.find("GetBlur1") != std::string::npos)
    {
        UpdateMaxBlurLevel(BlurTexture::BlurLevel::Blur1);
    }
    else
    {
        m_maxBlurLevelRequired = BlurTexture::BlurLevel::None;
    }
}

void MilkdropShader::RemoveSamplerDeclarations(std::string& program)
{
    static const std::regex declaration("sampler(2D|3D|)(\\s+|\\().*", std::regex::optimize);
    static const std::regex parameter("sampler(2D|3D|)\\s+\\w+\\s*[,)]", std::regex::optimize);

    std::string result;
    auto position = program.cbegin();
    std::smatch match;
    while (std::regex_search(position, program.cend(), match, declaration))
    {
        result.append(position, match[0].first);

        // A function can also have a sampler as a parameter, which has to stay.
        auto const before = result.find_last_not_of(" \t\r\n");
        std::smatch parameterMatch;
        if (before != std::string::npos && (result[before] == '(' || result[before] == ',') &&
            std::regex_search(match[0].first, program.cend(), parameterMatch, parameter, std::regex_constants::match_continuous))
        {
            // GLSL has no "sampler" without the dimensions.
            result.append(match[1].length() > 0 ? "sampler" + match[1].str() : "sampler2D");
            position = match[1].second;
            continue;
        }

        // The names can be spread over several lines, and other code can follow after the semicolon. If the semicolon is
        // missing, only the rest of the line belongs to the declaration.
        auto end = match[1].second;
        char previous = ',';
        bool isComplete = false;
        for (; end != program.cend(); ++end)
        {
            if (*end == ';')
            {
                isComplete = true;
                ++end;
                break;
            }
            if (*end == '\n')
            {
                auto const next = std::find_if(end, program.cend(), [](char c) { return std::strchr(" \t\r\n", c) == nullptr; });
                if (previous != ',' && (next == program.cend() || (*next != ',' && *next != ';')))
                {
                    break;
                }
            }
            else if (std::strchr(" \t\r", *end) == nullptr)
            {
                if (!std::isalnum(static_cast<unsigned char>(*end)) && std::strchr("_,:()", *end) == nullptr)
                {
                    break;
                }
                previous = *end;
            }
        }
        position = isComplete ? end : match[0].second;
    }
    result.append(position, program.cend());

    program = std::move(result);
}

void MilkdropShader::TranspileHLSLShader(const PresetState& presetState, std::string& program)
{
    std::string shaderTypeString = "composite";
    if (m_type == ShaderType::WarpShader)
    {
        shaderTypeString = "warp";
    }
    else if (m_type == ShaderType::BufferShader)
    {
        shaderTypeString = "buffer";
    }

    M4::Allocator allocator;

    M4::HLSLTree tree(&allocator);
    M4::HLSLParser parser(&allocator, &tree);

    // Lines can be continued everywhere, not only in macros.
    std::string const joinedLines = std::regex_replace(Utils::StripComments(program), std::regex("\\\\[ \\t]*\\r?\\n"), " ");

    // Preprocess define macros
    std::string sourcePreprocessed;
    if (!parser.ApplyPreprocessor("", joinedLines.c_str(), joinedLines.size(), sourcePreprocessed))
    {
        LOG_DEBUG("[MilkdropShader] Failed " + shaderTypeString + " shader code:\n" + program);
        throw Renderer::ShaderException("Error translating HLSL " + shaderTypeString + " shader: Preprocessing failed.");
    }

    RemoveSamplerAndTexSizeDeclarations(sourcePreprocessed);

    // Add the missing prefix to all other samplers.
    for (const auto& name : m_plainSamplerNames)
    {
        sourcePreprocessed = std::regex_replace(sourcePreprocessed, std::regex("\\b" + name + "\\b"), "sampler_" + name);
    }

    // Collect unique samplers and texsize uniforms
    std::set<std::string> samplerDeclarations;
    std::set<std::string> texSizeDeclarations;
    for (const auto& desc : m_mainTextureDescriptors)
    {
        samplerDeclarations.insert(desc.SamplerDeclaration());
        texSizeDeclarations.insert(desc.TexSizeDeclaration());
    }
    for (const auto& desc : m_bufferTextureDescriptors)
    {
        samplerDeclarations.insert(desc.second.SamplerDeclaration());
        texSizeDeclarations.insert(desc.second.TexSizeDeclaration());
    }
    for (const auto& desc : presetState.blurTexture.GetDescriptorsForBlurLevel(m_maxBlurLevelRequired))
    {
        samplerDeclarations.insert(desc.SamplerDeclaration());
        texSizeDeclarations.insert(desc.TexSizeDeclaration());
    }
    for (const auto& desc : m_textureSamplerDescriptors)
    {
        samplerDeclarations.insert(desc.SamplerDeclaration());
        texSizeDeclarations.insert(desc.TexSizeDeclaration());
    }

    // Now insert them on top. Several names of the same random texture all come with the same short name.
    std::set<std::string> insertedLines;
    auto const insertOnTop = [&sourcePreprocessed, &insertedLines](const std::string& declarations) {
        std::string newLines;
        std::istringstream lines(declarations);
        for (std::string line; std::getline(lines, line);)
        {
            if (insertedLines.insert(line).second)
            {
                newLines += line + "\n";
            }
        }
        sourcePreprocessed.insert(0, newLines);
    };
    for (const auto& texSizeLine : texSizeDeclarations)
    {
        insertOnTop(texSizeLine);
    }
    for (const auto& shaderSamplerDeclaration : samplerDeclarations)
    {
        insertOnTop(shaderSamplerDeclaration);
    }

    // Transpile from HLSL (aka preset shader aka DirectX shader) to GLSL (aka OpenGL shader lang)
    // First, parse HLSL into a tree
    if (!parser.Parse("", sourcePreprocessed.c_str(), sourcePreprocessed.size()))
    {
        LOG_DEBUG("[MilkdropShader] Failed " + shaderTypeString + " shader code:\n" + program);
        LOG_DEBUG("[MilkdropShader] Failed preprocessed " + shaderTypeString + " shader code:\n" + sourcePreprocessed);
        throw Renderer::ShaderException("[MilkdropShader] Error translating HLSL " + shaderTypeString + " shader: HLSL parsing failed.");
    }

    if (Renderer::Graphics::Get().Language() == Renderer::ShaderLanguage::HLSL)
    {
        try
        {
            CompileHLSL(tree);
        }
        catch (const Renderer::ShaderException& ex)
        {
            LOG_DEBUG("[MilkdropShader] Failed " + shaderTypeString + " shader code:\n" + program);
            throw Renderer::ShaderException("[MilkdropShader] Error compiling the " + shaderTypeString + " shader for Direct3D 11: " + ex.message());
        }
        return;
    }

    // Then generate GLSL from the resulting parser tree
    M4::GLSLGenerator generator;
    if (!generator.Generate(&tree, M4::GLSLGenerator::Target_FragmentShader,
                            MilkdropStaticShaders::Get()->GetGlslGeneratorVersion(),
                            "PS", M4::GLSLGenerator::Options(M4::GLSLGenerator::Flag_AlternateNanPropagation)))
    {
        LOG_DEBUG("[MilkdropShader] Failed " + shaderTypeString + " shader code:\n" + program);
        LOG_DEBUG("[MilkdropShader] Failed preprocessed " + shaderTypeString + " shader code:\n" + sourcePreprocessed);
        throw Renderer::ShaderException("[MilkdropShader] Error translating HLSL " + shaderTypeString + " shader: GLSL generating failed.\nSource:\n" + sourcePreprocessed);
    }

    LOG_TRACE("[MilkdropShader] Transpiled GLSL " + shaderTypeString + " shader code:\n" + std::string(generator.GetResult()));

    // Now we have GLSL source for the preset shader program (hopefully it's valid!)
    // Compile the preset shader fragment shader with the standard vertex shader and cross our fingers.
    const auto& vertexShader = m_type == ShaderType::WarpShader
                                   ? MilkdropStaticShaders::Get()->GetPresetWarpVertexShader()
                                   : MilkdropStaticShaders::Get()->GetPresetCompVertexShader();
    std::string glsl = generator.GetResult();
    try
    {
        m_shader.CompileProgram(vertexShader, glsl);
    }
    catch (const Renderer::ShaderException&)
    {
        // Some PowerVR drivers refuse a shader with hundreds of NaN-safe multiplies when each one is a branch, and
        // only say "Compile failed.". Written as one select, the result is the same for every input, but some
        // drivers compile that more slowly, so it is only tried after the driver has refused the branch.
        if (!UseSelectForAltMult(glsl))
        {
            throw;
        }
        m_shader.CompileProgram(vertexShader, glsl);
    }
}

void MilkdropShader::CompileHLSL(M4::HLSLTree& tree)
{
    auto const compile = [&](unsigned int flags) {
        M4::HLSLGenerator generator;
        if (!generator.Generate(&tree, "PS", flags))
        {
            throw Renderer::ShaderException("HLSL generating failed.");
        }

        std::string const code = generator.GetResult();
        LOG_TRACE("[MilkdropShader] HLSL shader code for Direct3D 11:\n" + code);
        m_shader.CompileProgram(m_type == ShaderType::WarpShader
                                    ? MilkdropStaticShaders::Get()->GetPresetWarpVertexShader()
                                    : MilkdropStaticShaders::Get()->GetPresetCompVertexShader(),
                                code);
    };

    try
    {
        compile(0);
    }
    catch (const Renderer::ShaderException& ex)
    {
        // The compiler has to unroll loops to calculate which mipmap is used in them. If it can't, always use the first one.
        if (ex.message().find("X3511") == std::string::npos && ex.message().find("X3570") == std::string::npos &&
            ex.message().find("X4014") == std::string::npos)
        {
            throw;
        }
        compile(M4::HLSLGenerator::Flag_NoGradients);
    }
}

auto MilkdropShader::UseSelectForAltMult(std::string& glsl) -> bool
{
    static const std::string branch = "if (x == 0.0 || y == 0.0) { return 0.0; } else { return (x * y); }";
    static const std::string select = "return (x == 0.0 || y == 0.0) ? 0.0 : (x * y);";

    bool replaced = false;
    for (auto pos = glsl.find(branch); pos != std::string::npos; pos = glsl.find(branch, pos + select.size()))
    {
        glsl.replace(pos, branch.size(), select);
        replaced = true;
    }
    return replaced;
}

void MilkdropShader::UpdateMaxBlurLevel(BlurTexture::BlurLevel requestedLevel)
{
    if (m_maxBlurLevelRequired >= requestedLevel)
    {
        return;
    }

    m_maxBlurLevelRequired = requestedLevel;

    if (m_maxBlurLevelRequired == BlurTexture::BlurLevel::Blur3)
    {
        m_samplerNames.insert("blur1");
        m_samplerNames.insert("blur2");
        m_samplerNames.insert("blur3");
    }
    else if (m_maxBlurLevelRequired == BlurTexture::BlurLevel::Blur2)
    {
        m_samplerNames.insert("blur1");
        m_samplerNames.insert("blur2");
    }
    else
    {
        m_samplerNames.insert("blur1");
    }
}

auto MilkdropShader::FindUnprefixedSamplers(const std::string& code) -> std::set<std::string>
{
    // Several names can follow, and each one can be a macro with the real name as its value.
    static const std::regex samplerList("\\bsampler(2D|3D)?\\s+([A-Za-z_]\\w*(\\s*,\\s*[A-Za-z_]\\w*)*)\\s*(?=[;=])", std::regex::optimize);
    static const std::regex nameMacro("#[ \\t]*define[ \\t]+([A-Za-z_]\\w*)[ \\t]+([A-Za-z_]\\w*)[ \\t\\r]*(?=\\n|$)", std::regex::optimize);
    static const std::regex identifier("\\w+", std::regex::optimize);
    std::set<std::string> unprefixedNames;
    std::map<std::string, std::string> macros;
    for (std::sregex_iterator match(code.begin(), code.end(), nameMacro); match != std::sregex_iterator(); ++match)
    {
        macros[(*match)[1].str()] = (*match)[2].str();
    }
    for (std::sregex_iterator match(code.begin(), code.end(), samplerList); match != std::sregex_iterator(); ++match)
    {
        std::string const names = (*match)[2].str();
        for (std::sregex_iterator name(names.begin(), names.end(), identifier); name != std::sregex_iterator(); ++name)
        {
            std::string sampler = name->str();
            for (int level = 0; level < 10 && macros.count(sampler) != 0; ++level)
            {
                sampler = macros[sampler];
            }
            if (sampler.compare(0, 8, "sampler_") != 0)
            {
                unprefixedNames.insert(sampler);
            }
        }
    }

    return unprefixedNames;
}

} // namespace MilkdropPreset
} // namespace libprojectM
