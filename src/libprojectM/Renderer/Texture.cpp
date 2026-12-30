#include "Renderer/Texture.hpp"

#include <utility>

namespace libprojectM {
namespace Renderer {

Texture::Texture(std::string name, const int width, const int height, const bool isUserTexture)
    : m_type(TextureType::Texture2D)
    , m_name(std::move(name))
    , m_width(width)
    , m_height(height)
    , m_isUserTexture(isUserTexture)
    , m_format(ColorFormat::RGB8)
{
    CreateNewTexture();
}

Texture::Texture(std::string name, TextureType type, int width, int height, int depth,
                 ColorFormat format, bool isUserTexture)
    : m_type(type)
    , m_name(std::move(name))
    , m_width(width)
    , m_height(height)
    , m_depth(depth)
    , m_isUserTexture(isUserTexture)
    , m_format(format)
{
    CreateNewTexture();
}

Texture::Texture(std::string name, const uint32_t texID, const TextureType type,
                 const int width, const int height, const bool isUserTexture, const bool owned)
    : m_textureId(texID)
    , m_type(type)
    , m_name(std::move(name))
    , m_width(width)
    , m_height(height)
    , m_isUserTexture(isUserTexture)
    , m_owned(owned)
{
}

Texture::Texture(std::string name, const void* data, TextureType type, int width, int height, int depth, ColorFormat format, bool isUserTexture)
    : m_type(type)
    , m_name(std::move(name))
    , m_width(width)
    , m_height(height)
    , m_depth(depth)
    , m_isUserTexture(isUserTexture)
    , m_format(format)
{
    m_textureId = Graphics::Get().CreateTexture();
    Update(data);
}

Texture::~Texture()
{
    if (m_textureId > 0 && m_owned)
    {
        Graphics::Get().DeleteTexture(m_textureId);
        m_textureId = 0;
    }
}

void Texture::Bind(int slot, const Sampler::Ptr& sampler) const
{
    Graphics::Get().BindTexture(slot, m_type, m_textureId);

    if (sampler)
    {
        sampler->Bind(slot);
    }
}

void Texture::Unbind(int slot) const
{
    Graphics::Get().BindTexture(slot, m_type, 0);
}

auto Texture::TextureID() const -> uint32_t
{
    return m_textureId;
}

auto Texture::Name() const -> const std::string&
{
    return m_name;
}

auto Texture::Type() const -> TextureType
{
    return m_type;
}

auto Texture::Width() const -> int
{
    return m_width;
}

auto Texture::Height() const -> int
{
    return m_height;
}

auto Texture::Depth() const -> int
{
    return m_depth;
}

auto Texture::IsUserTexture() const -> bool
{
    return m_isUserTexture;
}

auto Texture::Empty() const -> bool
{
    return m_textureId == 0;
}

void Texture::Update(const void* data) const
{
    Graphics::Get().SetTextureImage(m_textureId, m_type, m_format, m_width, m_height, m_depth, data);
}

void Texture::UpdateRegion(int x, int y, int width, int height, const void* data) const
{
    Graphics::Get().UpdateTextureImage(m_textureId, m_format, x, y, width, height, data);
}

void Texture::GenerateMipmaps() const
{
    Graphics::Get().GenerateMipmaps(m_textureId, m_type);
}

void Texture::DisableMipmaps() const
{
    Graphics::Get().DisableMipmaps(m_textureId, m_type);
}

void Texture::SetSampling(TextureWrap wrap, TextureFilter filter) const
{
    Graphics::Get().SetTextureSampling(m_textureId, m_type, wrap, filter);
}

void Texture::CreateNewTexture()
{
    m_textureId = Graphics::Get().CreateTexture();
    Graphics::Get().SetTextureImage(m_textureId, m_type, m_format, m_width, m_height, m_depth, nullptr);
}

} // namespace Renderer
} // namespace libprojectM
