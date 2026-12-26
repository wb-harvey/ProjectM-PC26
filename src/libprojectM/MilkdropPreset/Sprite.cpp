#include "Sprite.hpp"

#include "PresetFileParser.hpp"
#include "PresetState.hpp"

#include <MilkdropStaticShaders.hpp>

#include <Renderer/TextureManager.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>

namespace libprojectM {
namespace MilkdropPreset {

Sprite::Sprite()
    : RenderItem()
{
    RenderItem::Init();
}

void Sprite::InitVertexAttrib()
{
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(2);

    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(TexturedPoint), reinterpret_cast<void*>(offsetof(TexturedPoint, x)));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(TexturedPoint), reinterpret_cast<void*>(offsetof(TexturedPoint, u)));

    glBufferData(GL_ARRAY_BUFFER, sizeof(TexturedPoint) * 4, nullptr, GL_STREAM_DRAW);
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

    std::array<TexturedPoint, 4> points{};
    points[0].x = points[2].x = -width;
    points[1].x = points[3].x = width;
    points[0].y = points[1].y = -height;
    points[2].y = points[3].y = height;
    points[0].u = points[2].u = 0.5f - 0.5f * m_repeatX;
    points[1].u = points[3].u = 0.5f + 0.5f * m_repeatX;
    points[0].v = points[1].v = 0.5f - 0.5f * m_repeatY;
    points[2].v = points[3].v = 0.5f + 0.5f * m_repeatY;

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

    for (auto& point : points)
    {
        // Keep the proportions of the image.
        if (imageAspect < 1.0f)
        {
            point.y *= imageAspect;
        }
        else
        {
            point.x /= imageAspect;
        }

        float const x = point.x * cosine - point.y * sine + m_x;
        float const y = point.x * sine + point.y * cosine + m_y;

        // The size is relative to the longer side of the screen.
        point.x = screenAspect > 1.0f ? x : x / screenAspect;
        point.y = screenAspect > 1.0f ? y * screenAspect : y;
    }

    glEnable(GL_BLEND);
    // The factors for the alpha channel leave it as it is.
    auto const setBlending = [](GLenum source, GLenum destination) {
        glBlendFuncSeparate(source, destination, GL_ZERO, GL_ONE);
    };
    switch (static_cast<BlendMode>(m_blendMode))
    {
        case BlendMode::Decal:
            setBlending(GL_ONE, GL_ZERO);
            break;

        case BlendMode::Additive:
        case BlendMode::Vivid:
            setBlending(GL_ONE, GL_ONE);
            break;

        case BlendMode::SourceColor:
            setBlending(GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR);
            break;

        case BlendMode::Multiplicative:
            setBlending(GL_DST_COLOR, GL_ZERO);
            break;

        case BlendMode::Subtractive:
            setBlending(GL_ZERO, GL_ONE_MINUS_SRC_COLOR);
            break;

        case BlendMode::Darken:
            setBlending(GL_ZERO, GL_SRC_COLOR);
            break;

        case BlendMode::Blend:
        case BlendMode::ColorKey:
        case BlendMode::Invert:
        case BlendMode::CutOff:
        default:
            setBlending(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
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

    glBindVertexArray(m_vaoID);
    glBindBuffer(GL_ARRAY_BUFFER, m_vboID);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(TexturedPoint) * points.size(), points.data());
    glDrawArrays(GL_TRIANGLE_STRIP, 0, static_cast<GLsizei>(points.size()));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    m_texture->Unbind(0);
    glDisable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    Renderer::Shader::Unbind();
}

} // namespace MilkdropPreset
} // namespace libprojectM
