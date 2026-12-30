#include "Sprite.hpp"

#include "PresetFileParser.hpp"
#include "PresetState.hpp"

#include <MilkdropStaticShaders.hpp>

#include <Renderer/TextureManager.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace libprojectM {
namespace MilkdropPreset {

Sprite::Sprite()
    : m_mesh(Renderer::VertexBufferUsage::StreamDraw, false, true)
{
    m_mesh.SetRenderPrimitiveType(Renderer::Mesh::PrimitiveType::TriangleStrip);
    m_mesh.SetVertexCount(4);
}

void Sprite::Initialize(const PresetFileParser& parsedFile)
{
    m_name = parsedFile.GetString("SpriteName", "");
    m_name.erase(m_name.find_last_not_of(" \t\r\n") + 1);

    try
    {
        m_colorKey = static_cast<uint32_t>(std::stoul(parsedFile.GetString("SpriteColorKey", "0"), nullptr, 0)) & 0xFFFFFFU;
    }
    catch (std::logic_error&)
    {
        m_colorKey = 0;
    }

    m_layer = parsedFile.GetInt("SpriteLayer", m_layer);
    m_blendMode = parsedFile.GetInt("SpriteBlend", m_blendMode);
    m_opacity = parsedFile.GetFloat("SpriteAlpha", m_opacity);
    m_burn = parsedFile.GetInt("SpriteBurn", static_cast<int>(m_burn)) != 0;
    m_x = parsedFile.GetFloat("SpriteX", m_x);
    m_y = parsedFile.GetFloat("SpriteY", m_y);
    m_sizeX = parsedFile.GetFloat("SpriteSX", m_sizeX);
    m_sizeY = parsedFile.GetFloat("SpriteSY", m_sizeY);
    m_rotation = static_cast<int>(parsedFile.GetFloat("SpriteRot", static_cast<float>(m_rotation)));
    m_rotationSpeed = parsedFile.GetFloat("SpriteSpeed", m_rotationSpeed);
    m_repeatX = parsedFile.GetFloat("SpriteRepeatX", m_repeatX);
    m_repeatY = parsedFile.GetFloat("SpriteRepeatY", m_repeatY);
}

void Sprite::LoadImage(const PresetState& presetState)
{
    if (m_name.empty() || m_texture)
    {
        return;
    }

    m_texture = presetState.renderContext.textureManager->LoadSpriteImage(m_name, m_colorKey);
    if (!m_texture)
    {
        return;
    }

    auto staticShaders = MilkdropStaticShaders::Get();
    m_shader.CompileProgram(staticShaders->GetTexturedDrawVertexShader(),
                            staticShaders->GetSpriteFragmentShader());
}

void Sprite::DrawLayer(const PresetState& presetState, Layer layer)
{
    if (!m_texture || m_layer != static_cast<int>(layer))
    {
        return;
    }

    // MilkDrop 3 burns in the sprite first, then draws it again to the current target. In these layers, it's the same image.
    if (m_burn)
    {
        Draw(presetState);
    }
    Draw(presetState);
}

auto Sprite::IsOnTop() const -> bool
{
    return m_texture && (m_layer <= static_cast<int>(Layer::Top) || m_layer > static_cast<int>(Layer::AboveBorders));
}

auto Sprite::BurnsIn() const -> bool
{
    return m_burn;
}

void Sprite::Draw(const PresetState& presetState)
{
    if (!m_texture || m_texture->Width() == 0 || m_texture->Height() == 0 ||
        presetState.renderContext.viewportSizeX == 0 || presetState.renderContext.viewportSizeY == 0)
    {
        return;
    }

    float const width = 1.0f + m_sizeX;
    float const height = 1.0f + m_sizeY;

    m_mesh.Vertices().Set({{-width, -height}, {width, -height}, {-width, height}, {width, height}});

    float const left = 0.5f - 0.5f * m_repeatX;
    float const right = 0.5f + 0.5f * m_repeatX;
    float const top = 0.5f - 0.5f * m_repeatY;
    float const bottom = 0.5f + 0.5f * m_repeatY;
    m_mesh.UVs().Set({{left, top}, {right, top}, {left, bottom}, {right, bottom}});

    float const imageAspect = static_cast<float>(m_texture->Height()) / static_cast<float>(m_texture->Width());
    float const screenAspect = static_cast<float>(presetState.renderContext.viewportSizeX) / static_cast<float>(presetState.renderContext.viewportSizeY);

    float angle{0.0f};
    if (m_rotation == 1)
    {
        angle = presetState.renderContext.time * m_rotationSpeed;
    }
    else if (m_rotation == 2)
    {
        angle = -presetState.renderContext.time * m_rotationSpeed;
    }
    float const cosine = std::cos(angle);
    float const sine = std::sin(angle);

    for (auto& point : m_mesh.Vertices().Get())
    {
        float pointX = point.X();
        float pointY = point.Y();

        // Keep the proportions of the image.
        if (imageAspect < 1.0f)
        {
            pointY *= imageAspect;
        }
        else
        {
            pointX /= imageAspect;
        }

        float const x = pointX * cosine - pointY * sine + m_x;
        float const y = pointX * sine + pointY * cosine + m_y;

        // The size is relative to the longer side of the screen.
        point = {screenAspect > 1.0f ? x : x / screenAspect,
                 screenAspect > 1.0f ? y * screenAspect : y};
    }

    Renderer::Graphics::Get().SetBlending(true);
    // The factors for the alpha channel leave it as it is.
    using Renderer::BlendFunction;
    auto const setBlending = [](BlendFunction source, BlendFunction destination) {
        Renderer::Graphics::Get().SetBlendFunction(source, destination, BlendFunction::Zero, BlendFunction::One);
    };
    switch (static_cast<BlendMode>(m_blendMode))
    {
        case BlendMode::Decal:
            setBlending(BlendFunction::One, BlendFunction::Zero);
            break;

        case BlendMode::Additive:
        case BlendMode::Vivid:
            setBlending(BlendFunction::One, BlendFunction::One);
            break;

        case BlendMode::SourceColor:
            setBlending(BlendFunction::SourceColor, BlendFunction::OneMinusSourceColor);
            break;

        case BlendMode::Multiplicative:
            setBlending(BlendFunction::DestinationColor, BlendFunction::Zero);
            break;

        case BlendMode::Subtractive:
            setBlending(BlendFunction::Zero, BlendFunction::OneMinusSourceColor);
            break;

        case BlendMode::Darken:
            setBlending(BlendFunction::Zero, BlendFunction::SourceColor);
            break;

        case BlendMode::Blend:
        case BlendMode::ColorKey:
        case BlendMode::Invert:
        case BlendMode::CutOff:
        default:
            setBlending(BlendFunction::SourceAlpha, BlendFunction::OneMinusSourceAlpha);
            break;
    }

    m_shader.Bind();
    m_shader.SetUniformMat4x4("vertex_transformation", PresetState::orthogonalProjection);
    m_shader.SetUniformInt("texture_sampler", 0);
    m_shader.SetUniformInt("blend_mode", m_blendMode);
    m_shader.SetUniformFloat("opacity", std::min(1.0f, std::max(0.0f, m_opacity)));

    // The texture has its own filter and wrap settings.
    m_texture->Bind(0);
    Renderer::Sampler::Unbind(0);

    m_mesh.Update();
    m_mesh.Draw();
    Renderer::Mesh::Unbind();

    m_texture->Unbind(0);
    Renderer::Graphics::Get().SetBlending(false);
    Renderer::Graphics::Get().SetBlendFunction(Renderer::BlendFunction::SourceAlpha, Renderer::BlendFunction::OneMinusSourceAlpha);
    Renderer::Shader::Unbind();
}

} // namespace MilkdropPreset
} // namespace libprojectM
