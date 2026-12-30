#include "BufferPasses.hpp"

#include "PerFrameContext.hpp"
#include "PresetState.hpp"

#include <Logging.hpp>
#include <Renderer/BlendMode.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace libprojectM {
namespace MilkdropPreset {

BufferPasses::BufferPasses()
    : m_mesh(Renderer::VertexBufferUsage::StaticDraw, true, true)
{
    // The first line of the texture is the top of the image, as in the "main" texture read by the shaders.
    m_mesh.SetRenderPrimitiveType(Renderer::Mesh::PrimitiveType::TriangleStrip);
    m_mesh.Vertices().Set({{-1.0f, -1.0f}, {1.0f, -1.0f}, {-1.0f, 1.0f}, {1.0f, 1.0f}});
    m_mesh.Colors().Set(std::vector<Renderer::Color>(4, Renderer::Color(1.0f, 1.0f, 1.0f, 1.0f)));
    m_mesh.UVs().Set({{0.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 1.0f}, {1.0f, 1.0f}});
    m_mesh.Update();
    Renderer::Mesh::Unbind();
}

void BufferPasses::LoadShaders(PresetState& presetState)
{
    for (size_t index = 0; index < m_buffers.size(); index++)
    {
        auto const& settings = presetState.buffers.at(index);
        if (settings.code.empty())
        {
            continue;
        }

        auto& buffer = m_buffers.at(index);
        try
        {
            buffer.shader = std::make_unique<MilkdropShader>(MilkdropShader::ShaderType::BufferShader);
            buffer.shader->LoadCode(presetState.commonShader + "\n" + settings.code);
        }
        catch (Renderer::ShaderException& ex)
        {
            LOG_WARN("[BufferPasses] Error loading shader code of buffer " + std::string(1, static_cast<char>('A' + index)) + ": " + ex.message());
            buffer.shader.reset();
        }

        if (buffer.shader)
        {
            auto const format = settings.format == 32 ? Renderer::ColorFormat::RGBA32F : Renderer::ColorFormat::RGBA16F;
            buffer.framebuffer = std::make_unique<Renderer::Framebuffer>(2);
            buffer.framebuffer->CreateColorAttachment(0, 0, format);
            buffer.framebuffer->CreateColorAttachment(1, 0, format);
        }
    }
    Renderer::Framebuffer::Unbind();
}

void BufferPasses::CompileShaders(PresetState& presetState)
{
    UpdateSize(presetState);

    for (size_t index = 0; index < m_buffers.size(); index++)
    {
        auto& buffer = m_buffers.at(index);
        if (!buffer.shader)
        {
            continue;
        }

        try
        {
            buffer.shader->LoadTexturesAndCompile(presetState);
            LOG_DEBUG("[BufferPasses] Successfully compiled shader code of buffer " + std::string(1, static_cast<char>('A' + index)) + ".");
        }
        catch (Renderer::ShaderException& ex)
        {
            LOG_WARN("[BufferPasses] Error compiling shader code of buffer " + std::string(1, static_cast<char>('A' + index)) + ": " + ex.message());
            // The other shaders can still read the black image.
            buffer.shader.reset();
        }
    }
}

void BufferPasses::Draw(PresetState& presetState, const PerFrameContext& perFrameContext)
{
    UpdateSize(presetState);
    UpdateValues(presetState);

    for (size_t index = 0; index < m_buffers.size(); index++)
    {
        auto& buffer = m_buffers.at(index);
        if (!buffer.shader)
        {
            continue;
        }

        int const image = 1 - buffer.lastImage;
        auto const texture = buffer.framebuffer->GetColorAttachmentTexture(image, 0);
        if (!texture || texture->Empty())
        {
            continue;
        }

        buffer.framebuffer->Bind(image);
        Renderer::Graphics::Get().SetViewport(0, 0, texture->Width(), texture->Height());
        Renderer::BlendMode::SetBlendActive(false);

        buffer.shader->LoadVariables(presetState, perFrameContext);
        buffer.shader->SetImageSize(texture->Width(), texture->Height());

        m_mesh.Draw();
        buffer.shader->UnbindSamplers();

        if (presetState.buffers.at(index).mipmap)
        {
            texture->GenerateMipmaps();
        }

        // From here on, all shaders read the new image.
        buffer.lastImage = image;
        presetState.buffers.at(index).texture = texture;
    }

    Renderer::Shader::Unbind();
    Renderer::Graphics::Get().SetViewport(0, 0, presetState.renderContext.viewportSizeX, presetState.renderContext.viewportSizeY);
}

auto BufferPasses::ScaledSize(int viewportSize, float scale, int maximum) -> int
{
    // Written this way, an invalid number gives the normal size.
    float const limitedScale = scale >= 0.125f ? std::min(scale, 4.0f) : (scale < 0.125f ? 0.125f : 1.0f);
    auto const size = static_cast<int>(std::floor(static_cast<float>(viewportSize) * limitedScale + 0.5f));
    return std::max(1, std::min(size, maximum));
}

void BufferPasses::UpdateSize(PresetState& presetState)
{
    auto const& context = presetState.renderContext;
    if (context.viewportSizeX <= 0 || context.viewportSizeY <= 0)
    {
        return;
    }

    int maximum{0};
    for (size_t index = 0; index < m_buffers.size(); index++)
    {
        auto& buffer = m_buffers.at(index);
        auto& settings = presetState.buffers.at(index);
        if (!buffer.framebuffer)
        {
            continue;
        }

        if (maximum == 0)
        {
            maximum = Renderer::Graphics::Get().MaximumTextureSize();
        }

        if (!buffer.framebuffer->SetSize(ScaledSize(context.viewportSizeX, settings.scale, maximum),
                                         ScaledSize(context.viewportSizeY, settings.scale, maximum)))
        {
            continue;
        }

        for (int image = 0; image < 2; image++)
        {
            buffer.framebuffer->Bind(image);
            Renderer::Graphics::Get().Clear(0.0f, 0.0f, 0.0f, 0.0f);

            auto const texture = buffer.framebuffer->GetColorAttachmentTexture(image, 0);
            if (settings.mipmap)
            {
                texture->GenerateMipmaps();
            }
            else
            {
                texture->DisableMipmaps();
            }
        }
        Renderer::Framebuffer::Unbind();

        buffer.lastImage = 0;
        settings.texture = buffer.framebuffer->GetColorAttachmentTexture(0, 0);

        // Presets fill their buffers in frame 0.
        presetState.shadertoy.started = false;
        presetState.shadertoy.time = 0.0f;
        presetState.shadertoy.frame = -1;
    }
}

void BufferPasses::UpdateValues(PresetState& presetState)
{
    auto const& context = presetState.renderContext;
    auto& values = presetState.shadertoy;

    values.delta = values.started ? std::max(0.0f, context.time - values.lastTime) : 1.0f / 60.0f;
    values.time += values.started ? values.delta : 0.0f;
    values.lastTime = context.time;
    values.started = true;
    values.frame++;

    // As on Shadertoy, the position only changes while the button is down.
    float const x = std::max(0.0f, context.mouseX) * static_cast<float>(context.viewportSizeX);
    float const y = std::max(0.0f, context.mouseY) * static_cast<float>(context.viewportSizeY);
    bool const isClick = context.mouseDown && !values.mouseDown;
    if (context.mouseDown)
    {
        values.mouse[0] = x;
        values.mouse[1] = y;
    }
    if (isClick)
    {
        values.mouse[2] = std::max(1.0f, x);
        values.mouse[3] = std::max(1.0f, y);
    }
    else
    {
        values.mouse[2] = context.mouseDown ? std::abs(values.mouse[2]) : -std::abs(values.mouse[2]);
        values.mouse[3] = -std::abs(values.mouse[3]);
    }
    values.mouseDown = context.mouseDown;

    auto const& clock = presetState.clock;
    values.date = {static_cast<float>(clock.year), static_cast<float>(std::max(0, clock.month - 1)), static_cast<float>(clock.day),
                   static_cast<float>(clock.hour * 3600 + clock.minute * 60 + clock.second)};
}

} // namespace MilkdropPreset
} // namespace libprojectM
