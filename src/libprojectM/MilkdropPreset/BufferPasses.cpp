#include "BufferPasses.hpp"

#include "PerFrameContext.hpp"
#include "PresetState.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <ctime>

#ifdef MILKDROP_PRESET_DEBUG
#include <iostream>
#endif

namespace libprojectM {
namespace MilkdropPreset {

BufferPasses::BufferPasses()
{
    RenderItem::Init();
}

void BufferPasses::InitVertexAttrib()
{
    // The first line of the texture is the top of the image, as in the "main" texture read by the shaders.
    static constexpr TexturedPoint points[]{
        {-1.0f, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f},
        {1.0f, -1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f},
        {-1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f},
        {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f}};

    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);

    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(TexturedPoint), reinterpret_cast<void*>(offsetof(TexturedPoint, x))); // Position
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(TexturedPoint), reinterpret_cast<void*>(offsetof(TexturedPoint, r))); // Color
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(TexturedPoint), reinterpret_cast<void*>(offsetof(TexturedPoint, u))); // Texture coordinate

    glBufferData(GL_ARRAY_BUFFER, sizeof(points), points, GL_STATIC_DRAW);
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
#ifdef MILKDROP_PRESET_DEBUG
            std::cerr << "[Buffer Shader] Error loading shader code of buffer " << static_cast<char>('A' + index) << ":" << ex.message() << std::endl;
#else
            (void) ex; // silence unused parameter warning
#endif
            buffer.shader.reset();
        }

        if (buffer.shader)
        {
            GLint const internalFormat = settings.format == 32 ? GL_RGBA32F : GL_RGBA16F;
            buffer.framebuffer = std::make_unique<Renderer::Framebuffer>(2);
            buffer.framebuffer->CreateColorAttachment(0, 0, internalFormat, GL_RGBA, GL_FLOAT);
            buffer.framebuffer->CreateColorAttachment(1, 0, internalFormat, GL_RGBA, GL_FLOAT);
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
#ifdef MILKDROP_PRESET_DEBUG
            std::cerr << "[Buffer Shader] Successfully compiled shader code of buffer " << static_cast<char>('A' + index) << "." << std::endl;
#endif
        }
        catch (Renderer::ShaderException& ex)
        {
#ifdef MILKDROP_PRESET_DEBUG
            std::cerr << "[Buffer Shader] Error compiling shader code of buffer " << static_cast<char>('A' + index) << ":" << ex.message() << std::endl;
#else
            (void) ex; // silence unused parameter warning
#endif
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
        glViewport(0, 0, texture->Width(), texture->Height());
        glDisable(GL_BLEND);

        buffer.shader->LoadVariables(presetState, perFrameContext);
        buffer.shader->SetImageSize(texture->Width(), texture->Height());

        glBindVertexArray(m_vaoID);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glBindVertexArray(0);
        buffer.shader->UnbindSamplers();

        if (presetState.buffers.at(index).mipmap)
        {
            texture->Bind(0);
            glGenerateMipmap(GL_TEXTURE_2D);
            texture->Unbind(0);
        }

        // From here on, all shaders read the new image.
        buffer.lastImage = image;
        presetState.buffers.at(index).texture = texture;
    }

    Renderer::Shader::Unbind();
    glViewport(0, 0, presetState.renderContext.viewportSizeX, presetState.renderContext.viewportSizeY);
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

    GLint maximum{0};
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
            glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maximum);
        }

        if (!buffer.framebuffer->SetSize(ScaledSize(context.viewportSizeX, settings.scale, maximum),
                                         ScaledSize(context.viewportSizeY, settings.scale, maximum)))
        {
            continue;
        }

        GLfloat clearColor[4];
        glGetFloatv(GL_COLOR_CLEAR_VALUE, clearColor);
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        for (int image = 0; image < 2; image++)
        {
            buffer.framebuffer->Bind(image);
            glClear(GL_COLOR_BUFFER_BIT);

            buffer.framebuffer->GetColorAttachmentTexture(image, 0)->Bind(0);
            if (settings.mipmap)
            {
                glGenerateMipmap(GL_TEXTURE_2D);
            }
            else
            {
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
            }
            glBindTexture(GL_TEXTURE_2D, 0);
        }
        glClearColor(clearColor[0], clearColor[1], clearColor[2], clearColor[3]);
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

    std::time_t const now = std::time(nullptr);
    std::tm date{};
#ifdef _WIN32
    bool const isValid = localtime_s(&date, &now) == 0;
#else
    bool const isValid = localtime_r(&now, &date) != nullptr;
#endif
    if (isValid)
    {
        values.date = {static_cast<float>(date.tm_year + 1900), static_cast<float>(date.tm_mon), static_cast<float>(date.tm_mday),
                       static_cast<float>(date.tm_hour * 3600 + date.tm_min * 60 + date.tm_sec)};
    }
}

} // namespace MilkdropPreset
} // namespace libprojectM
