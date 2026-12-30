#include "Sampler.hpp"

namespace libprojectM {
namespace Renderer {

Sampler::Sampler(const TextureWrap wrapMode, const TextureFilter filterMode)
    : m_samplerId(Graphics::Get().CreateSampler(wrapMode, filterMode))
    , m_wrapMode(wrapMode)
    , m_filterMode(filterMode)
{
}


Sampler::~Sampler()
{
    Graphics::Get().DeleteSampler(m_samplerId);
}

void Sampler::Bind(int unit) const
{
    Graphics::Get().BindSampler(unit, m_samplerId);
}

void Sampler::Unbind(int unit)
{
    Graphics::Get().BindSampler(unit, 0);
}

auto Sampler::WrapMode() const -> TextureWrap
{
    return m_wrapMode;
}

void Sampler::WrapMode(TextureWrap wrapMode)
{
    if (wrapMode == m_wrapMode)
    {
        return;
    }

    m_wrapMode = wrapMode;

    Graphics::Get().SetSamplerWrap(m_samplerId, wrapMode);
}

auto Sampler::FilterMode() const -> TextureFilter
{
    return m_filterMode;
}

void Sampler::FilterMode(TextureFilter filterMode)
{
    if (filterMode == m_filterMode)
    {
        return;
    }

    m_filterMode = filterMode;

    Graphics::Get().SetSamplerFilter(m_samplerId, filterMode);
}

} // namespace Renderer
} // namespace libprojectM
