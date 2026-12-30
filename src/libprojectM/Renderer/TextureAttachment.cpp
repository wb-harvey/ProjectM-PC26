#include "Renderer/TextureAttachment.hpp"

namespace libprojectM {
namespace Renderer {

TextureAttachment::TextureAttachment(AttachmentType attachment, int width, int height)
    : m_attachmentType(attachment)
{
    if (width > 0 && height > 0)
    {
        ReplaceTexture(width, height);
    }
}

TextureAttachment::TextureAttachment(ColorFormat format, int width, int height)
    : m_attachmentType(AttachmentType::Color)
    , m_format(format)
{
    if (width > 0 && height > 0)
    {
        ReplaceTexture(width, height);
    }
}

auto TextureAttachment::Type() const -> TextureAttachment::AttachmentType
{
    return m_attachmentType;
}

auto TextureAttachment::Texture() const -> std::shared_ptr<class Texture>
{
    return m_texture;
}

void TextureAttachment::Texture(const std::shared_ptr<class Texture>& texture)
{
    m_texture = texture;
}

void TextureAttachment::SetSize(int width, int height)
{
    if (width > 0 && height > 0)
    {
        ReplaceTexture(width, height);
    }
    else
    {
        m_texture = std::make_unique<class Texture>();
    }
}

auto TextureAttachment::SetFormat(ColorFormat format) -> bool
{
    if (m_attachmentType != AttachmentType::Color || m_format == format)
    {
        return false;
    }

    m_format = format;

    if (!m_texture->Empty())
    {
        ReplaceTexture(m_texture->Width(), m_texture->Height(), true);
    }

    return true;
}

void TextureAttachment::ReplaceTexture(int width, int height, bool force)
{
    // Don't replace if size hasn't changed
    if (!force && m_texture->Width() == width && m_texture->Height() == height)
    {
        return;
    }

    ColorFormat format{m_format};
    switch (m_attachmentType)
    {
        case AttachmentType::Color:
            break;
        case AttachmentType::Depth:
            format = ColorFormat::Depth16;
            break;
        case AttachmentType::Stencil:
            format = ColorFormat::Stencil8;
            break;
        case AttachmentType::DepthStencil:
            format = ColorFormat::Depth24Stencil8;
            break;

        default:
            return;
    }

    // Delete the old texture before creating the new one, as both can be large.
    m_texture.reset();

    m_texture = std::make_shared<class Texture>("", TextureType::Texture2D, width, height, 0, format, false);
    m_texture->SetSampling(TextureWrap::ClampToEdge, TextureFilter::Nearest);
}

} // namespace Renderer
} // namespace libprojectM
