#include "Renderer/Framebuffer.hpp"

namespace libprojectM {
namespace Renderer {

namespace {

/**
 * @brief Returns the attachment point of a color texture.
 */
auto ColorAttachment(int attachmentIndex) -> AttachmentPoint
{
    return static_cast<AttachmentPoint>(static_cast<int>(AttachmentPoint::Color0) + attachmentIndex);
}

} // namespace

Framebuffer::Framebuffer()
{
    m_framebufferIds.resize(1);
    Graphics::Get().CreateFramebuffers(1, m_framebufferIds.data());
    m_attachments.emplace(0, AttachmentsPerSlot());
}

Framebuffer::Framebuffer(int framebufferCount)
{
    m_framebufferIds.resize(framebufferCount);
    Graphics::Get().CreateFramebuffers(framebufferCount, m_framebufferIds.data());
    for (int index = 0; index < framebufferCount; index++)
    {
        m_attachments.emplace(index, AttachmentsPerSlot());
    }
}

Framebuffer::~Framebuffer()
{
    if (!m_framebufferIds.empty())
    {
        // Delete FBOs first — this also releases driver references to attached textures.
        Graphics::Get().DeleteFramebuffers(static_cast<int>(m_framebufferIds.size()), m_framebufferIds.data());
        m_framebufferIds.clear();

        m_attachments.clear();
    }
}

auto Framebuffer::Count() const -> int
{
    return static_cast<int>(m_framebufferIds.size());
}

void Framebuffer::Bind(int framebufferIndex)
{
    if (framebufferIndex < 0 || framebufferIndex >= static_cast<int>(m_framebufferIds.size()))
    {
        return;
    }

    Graphics::Get().BindFramebuffer(FramebufferTarget::ReadAndDraw, m_framebufferIds.at(framebufferIndex));

    m_readFramebuffer = m_drawFramebuffer = framebufferIndex;
}

void Framebuffer::BindRead(int framebufferIndex)
{
    if (framebufferIndex < 0 || framebufferIndex >= static_cast<int>(m_framebufferIds.size()))
    {
        return;
    }

    Graphics::Get().BindFramebuffer(FramebufferTarget::Read, m_framebufferIds.at(framebufferIndex));

    m_readFramebuffer = framebufferIndex;
}

void Framebuffer::BindDraw(int framebufferIndex)
{
    if (framebufferIndex < 0 || framebufferIndex >= static_cast<int>(m_framebufferIds.size()))
    {
        return;
    }

    Graphics::Get().BindFramebuffer(FramebufferTarget::Draw, m_framebufferIds.at(framebufferIndex));

    m_drawFramebuffer = framebufferIndex;
}

void Framebuffer::Unbind()
{
    Graphics::Get().BindFramebuffer(FramebufferTarget::Draw, 0);
}

bool Framebuffer::SetSize(int width, int height)
{
    if (width == 0 || height == 0 ||
        (width == m_width && height == m_height))
    {
        return false;
    }

    m_width = width;
    m_height = height;

    for (auto& attachments : m_attachments)
    {
        Bind(attachments.first);
        for (auto& texture : attachments.second)
        {
            // Detach old texture, resize (destroys old and creates new), reattach new.
            Graphics::Get().AttachTexture(texture.first, 0);
            texture.second->SetSize(width, height);
            Graphics::Get().AttachTexture(texture.first, texture.second->Texture()->TextureID());
        }
    }
    Graphics::Get().BindFramebuffer(FramebufferTarget::ReadAndDraw, 0);

    return true;
}

auto Framebuffer::Width() const -> int
{
    return m_width;
}

auto Framebuffer::Height() const -> int
{
    return m_height;
}

auto Framebuffer::GetAttachment(int framebufferIndex, TextureAttachment::AttachmentType type, int attachmentIndex) const -> std::shared_ptr<TextureAttachment>
{
    if (framebufferIndex < 0 || framebufferIndex >= static_cast<int>(m_framebufferIds.size()))
    {
        return {};
    }

    const auto& framebufferAttachments = m_attachments.at(framebufferIndex);
    AttachmentPoint attachmentPoint{AttachmentPoint::Color0};

    switch (type)
    {
        case TextureAttachment::AttachmentType::Color:
            attachmentPoint = ColorAttachment(attachmentIndex);
            break;
        case TextureAttachment::AttachmentType::Depth:
            attachmentPoint = AttachmentPoint::Depth;
            break;
        case TextureAttachment::AttachmentType::Stencil:
            attachmentPoint = AttachmentPoint::Stencil;
            break;
        case TextureAttachment::AttachmentType::DepthStencil:
            attachmentPoint = AttachmentPoint::DepthStencil;
            break;
    }

    if (framebufferAttachments.find(attachmentPoint) == framebufferAttachments.end()) {
        return {};
    }

    return framebufferAttachments.at(attachmentPoint);
}

void Framebuffer::SetAttachment(int framebufferIndex, int attachmentIndex, const std::shared_ptr<TextureAttachment>& attachment)
{
    if (!attachment)
    {
        return;
    }

    if (framebufferIndex < 0 || framebufferIndex >= static_cast<int>(m_framebufferIds.size()))
    {
        return;
    }

    AttachmentPoint attachmentPoint{AttachmentPoint::Color0};

    switch (attachment->Type())
    {
        case TextureAttachment::AttachmentType::Color:
            attachmentPoint = ColorAttachment(attachmentIndex);
            break;
        case TextureAttachment::AttachmentType::Depth:
            attachmentPoint = AttachmentPoint::Depth;
            break;
        case TextureAttachment::AttachmentType::Stencil:
            attachmentPoint = AttachmentPoint::Stencil;
            break;
        case TextureAttachment::AttachmentType::DepthStencil:
            attachmentPoint = AttachmentPoint::DepthStencil;
            break;
    }
    m_attachments.at(framebufferIndex).insert({attachmentPoint, attachment});

    Graphics::Get().BindFramebuffer(FramebufferTarget::ReadAndDraw, m_framebufferIds.at(framebufferIndex));

    if (m_width > 0 && m_height > 0)
    {
        Graphics::Get().AttachTexture(attachmentPoint, attachment->Texture()->TextureID());
    }
    UpdateDrawBuffers(framebufferIndex);

    // Reset to previous read/draw buffers
    Graphics::Get().BindFramebuffer(FramebufferTarget::Read, m_framebufferIds.at(m_readFramebuffer));
    Graphics::Get().BindFramebuffer(FramebufferTarget::Draw, m_framebufferIds.at(m_drawFramebuffer));
}

void Framebuffer::CreateColorAttachment(int framebufferIndex, int attachmentIndex)
{
    CreateColorAttachment(framebufferIndex, attachmentIndex, ColorFormat::RGBA8);
}

void Framebuffer::CreateColorAttachment(int framebufferIndex, int attachmentIndex, ColorFormat format)
{
    if (framebufferIndex < 0 || framebufferIndex >= static_cast<int>(m_framebufferIds.size()))
    {
        return;
    }

    auto textureAttachment = std::make_shared<TextureAttachment>(format, m_width, m_height);
    const auto texture = textureAttachment->Texture();
    m_attachments.at(framebufferIndex).insert({ColorAttachment(attachmentIndex), std::move(textureAttachment)});

    Bind(framebufferIndex);
    if (m_width > 0 && m_height > 0)
    {
        Graphics::Get().AttachTexture(ColorAttachment(attachmentIndex), texture->TextureID());
    }
    UpdateDrawBuffers(framebufferIndex);
    Graphics::Get().BindFramebuffer(FramebufferTarget::ReadAndDraw, 0);
}

auto Framebuffer::SetColorAttachmentFormat(int framebufferIndex, int attachmentIndex,
                                           ColorFormat format) -> bool
{
    if (framebufferIndex < 0 || framebufferIndex >= static_cast<int>(m_framebufferIds.size()))
    {
        return false;
    }

    const auto& attachments = m_attachments.at(framebufferIndex);
    const auto attachment = attachments.find(ColorAttachment(attachmentIndex));
    if (attachment == attachments.end() || !attachment->second->SetFormat(format))
    {
        return false;
    }

    if (m_width > 0 && m_height > 0)
    {
        // The attachment has a new texture now.
        Graphics::Get().BindFramebuffer(FramebufferTarget::ReadAndDraw, m_framebufferIds.at(framebufferIndex));
        Graphics::Get().AttachTexture(ColorAttachment(attachmentIndex), attachment->second->Texture()->TextureID());

        // Reset to previous read/draw buffers
        Graphics::Get().BindFramebuffer(FramebufferTarget::Read, m_framebufferIds.at(m_readFramebuffer));
        Graphics::Get().BindFramebuffer(FramebufferTarget::Draw, m_framebufferIds.at(m_drawFramebuffer));
    }

    return true;
}

void Framebuffer::RemoveColorAttachment(int framebufferIndex, int attachmentIndex)
{
    RemoveAttachment(framebufferIndex,  ColorAttachment(attachmentIndex));
}

auto Framebuffer::GetColorAttachmentTexture(int framebufferIndex, int attachmentIndex) const -> std::shared_ptr<class Texture>
{
    if (framebufferIndex < 0 || framebufferIndex >= static_cast<int>(m_framebufferIds.size()))
    {
        return {};
    }

    const auto& attachment = m_attachments.at(framebufferIndex);
    if (attachment.find(ColorAttachment(attachmentIndex)) == attachment.end())
    {
        return {};
    }

    return attachment.at(ColorAttachment(attachmentIndex))->Texture();
}

void Framebuffer::CreateDepthAttachment(int framebufferIndex)
{
    if (framebufferIndex < 0 || framebufferIndex >= static_cast<int>(m_framebufferIds.size()))
    {
        return;
    }

    auto textureAttachment = std::make_shared<TextureAttachment>(TextureAttachment::AttachmentType::Depth, m_width, m_height);
    const auto texture = textureAttachment->Texture();
    m_attachments.at(framebufferIndex).insert({AttachmentPoint::Depth, std::move(textureAttachment)});

    Bind(framebufferIndex);
    if (m_width > 0 && m_height > 0)
    {
        Graphics::Get().AttachTexture(AttachmentPoint::Depth, texture->TextureID());
    }
    UpdateDrawBuffers(framebufferIndex);
    Graphics::Get().BindFramebuffer(FramebufferTarget::ReadAndDraw, 0);
}

void Framebuffer::RemoveDepthAttachment(int framebufferIndex)
{
    RemoveAttachment(framebufferIndex, AttachmentPoint::Depth);
}

void Framebuffer::CreateStencilAttachment(int framebufferIndex)
{
    if (framebufferIndex < 0 || framebufferIndex >= static_cast<int>(m_framebufferIds.size()))
    {
        return;
    }

    auto textureAttachment = std::make_shared<TextureAttachment>(TextureAttachment::AttachmentType::Stencil, m_width, m_height);
    const auto texture = textureAttachment->Texture();
    m_attachments.at(framebufferIndex).insert({AttachmentPoint::Stencil, std::move(textureAttachment)});

    Bind(framebufferIndex);
    if (m_width > 0 && m_height > 0)
    {
        Graphics::Get().AttachTexture(AttachmentPoint::Stencil, texture->TextureID());
    }
    UpdateDrawBuffers(framebufferIndex);
    Graphics::Get().BindFramebuffer(FramebufferTarget::ReadAndDraw, 0);
}

void Framebuffer::RemoveStencilAttachment(int framebufferIndex)
{
    RemoveAttachment(framebufferIndex, AttachmentPoint::Stencil);
}

void Framebuffer::CreateDepthStencilAttachment(int framebufferIndex)
{
    if (framebufferIndex < 0 || framebufferIndex >= static_cast<int>(m_framebufferIds.size()))
    {
        return;
    }

    auto textureAttachment = std::make_shared<TextureAttachment>(TextureAttachment::AttachmentType::DepthStencil, m_width, m_height);
    const auto texture = textureAttachment->Texture();
    m_attachments.at(framebufferIndex).insert({AttachmentPoint::DepthStencil, std::move(textureAttachment)});

    Bind(framebufferIndex);
    if (m_width > 0 && m_height > 0)
    {
        Graphics::Get().AttachTexture(AttachmentPoint::DepthStencil, texture->TextureID());
    }
    UpdateDrawBuffers(framebufferIndex);
    Graphics::Get().BindFramebuffer(FramebufferTarget::ReadAndDraw, 0);
}

void Framebuffer::RemoveDepthStencilAttachment(int framebufferIndex)
{
    RemoveAttachment(framebufferIndex, AttachmentPoint::DepthStencil);
}

void Framebuffer::MaskDrawBuffer(int bufferIndex, bool masked)
{
    Graphics::Get().MaskDrawBuffer(bufferIndex, masked);
}

void Framebuffer::UpdateDrawBuffers(int framebufferIndex)
{
    if (framebufferIndex < 0 || framebufferIndex >= static_cast<int>(m_framebufferIds.size()))
    {
        return;
    }

    const auto& attachments = m_attachments.at(framebufferIndex);

    std::vector<AttachmentPoint> buffers;

    bool hasDepthAttachment = false;
    bool hasStencilAttachment = false;
    bool hasDepthStencilAttachment = false;

    for (const auto& attachment : attachments)
    {
        if (attachment.first != AttachmentPoint::Depth &&
            attachment.first != AttachmentPoint::Stencil &&
            attachment.first != AttachmentPoint::DepthStencil)
        {
            buffers.push_back(attachment.first);
        }
        else
        {
            switch (attachment.first)
            {
                case AttachmentPoint::Depth:
                    hasDepthAttachment = true;
                    break;
                case AttachmentPoint::Stencil:
                    hasStencilAttachment = true;
                    break;
                case AttachmentPoint::DepthStencil:
                    hasDepthStencilAttachment = true;
                    break;
                default:
                    break;
            }
        }
    }

    if (hasDepthAttachment)
    {
        buffers.push_back(AttachmentPoint::Depth);
    }
    if (hasStencilAttachment)
    {
        buffers.push_back(AttachmentPoint::Stencil);
    }
    if (hasDepthStencilAttachment)
    {
        buffers.push_back(AttachmentPoint::DepthStencil);
    }

    Graphics::Get().SetDrawBuffers(buffers);
}

void Framebuffer::RemoveAttachment(int framebufferIndex, AttachmentPoint attachmentType)
{
    if (framebufferIndex < 0 || framebufferIndex >= static_cast<int>(m_framebufferIds.size()))
    {
        return;
    }

    Graphics::Get().BindFramebuffer(FramebufferTarget::ReadAndDraw, m_framebufferIds.at(framebufferIndex));

    Graphics::Get().AttachTexture(attachmentType, 0);
    UpdateDrawBuffers(framebufferIndex);

    m_attachments.at(framebufferIndex).erase(attachmentType);

    // Reset to previous read/draw buffers
    Graphics::Get().BindFramebuffer(FramebufferTarget::Read, m_framebufferIds.at(m_readFramebuffer));
    Graphics::Get().BindFramebuffer(FramebufferTarget::Draw, m_framebufferIds.at(m_drawFramebuffer));
}

} // namespace Renderer
} // namespace libprojectM
