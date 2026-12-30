/**
 * @file TextureAttachment.hpp
 * @brief Defines a class to hold a framebuffer texture attachment.
 */
#pragma once

#include "Renderer/Texture.hpp"

#include <memory>

namespace libprojectM {
namespace Renderer {

/**
 * @brief Framebuffer texture attachment. Stores the texture and attachment type.
 */
class TextureAttachment
{
public:
    /**
     * Framebuffer attachment type this attachment is used for.
     */
    enum class AttachmentType
    {
        Color,       //!< Color texture attachment. Uses the RGBA8 format by default.
        Depth,       //!< Depth buffer attachment. Uses the Depth16 format.
        Stencil,     //!< Stencil buffer attachment. Uses the Stencil8 format.
        DepthStencil //!< Depth stencil buffer attachment. Uses the Depth24Stencil8 format.
    };

    TextureAttachment() = delete;
    TextureAttachment(const TextureAttachment&) = delete;
    auto operator=(const TextureAttachment&) -> TextureAttachment& = delete;

    /**
     * @brief Creates a new texture attachment with the given type and size.
     * @param attachmentType The attachment type.
     * @param width The width of the texture in pixels.
     * @param height The height of the texture in pixels.
     */
    explicit TextureAttachment(AttachmentType attachmentType, int width, int height);

    /**
     * @brief Creates a new 2D color texture attachment with the given format and size.
     * Must have the same size as the framebuffer.
     * @param format The pixel format.
     * @param width The width of the texture in pixels.
     * @param height The height of the texture in pixels.
     */
    explicit TextureAttachment(ColorFormat format, int width, int height);

    TextureAttachment(TextureAttachment&& other) = default;
    auto operator=(TextureAttachment&& other) -> TextureAttachment& = default;

    ~TextureAttachment() = default;

    /**
     * @brief Returns the attachment type.
     * @return The attachment type value.
     */
    auto Type() const -> AttachmentType;

    /**
     * @brief Returns the internal texture of this attachment.
     * @return The texture instance of this attachment.
     */
    auto Texture() const -> std::shared_ptr<class Texture>;

    /**
     * @brief Replaces the current internal texture with the given one.
     * Texture size is not changed.
     * @param texture
     */
    void Texture(const std::shared_ptr<class Texture>& texture);

    /**
     * @brief Sets a new texture size.
     * Effectively reallocates the texture.
     * @param width The new width.
     * @param height The new height.
     */
    void SetSize(int width, int height);

    /**
     * @brief Sets a new texture format for a color attachment.
     * Reallocates the texture if the format differs from the current one. The contents are lost.
     * @param format The pixel format.
     * @return true if the format was changed, false if it already was the requested one.
     */
    auto SetFormat(ColorFormat format) -> bool;

private:
    /**
     * @brief Replaces the current texture with a new one, e.g. if the framebuffer was resized.
     * @param width The new texture width.
     * @param height The new texture height.
     * @param force If true, also replaces the texture if the size hasn't changed.
     */
    void ReplaceTexture(int width, int height, bool force = false);

    AttachmentType m_attachmentType{AttachmentType::Color};                      //!< Attachment type of this texture.
    std::shared_ptr<class Texture> m_texture{std::make_shared<class Texture>()}; //!< The texture.

    ColorFormat m_format{ColorFormat::RGBA8}; //!< The pixel format. Only used for color attachments.
};

} // namespace Renderer
} // namespace libprojectM
