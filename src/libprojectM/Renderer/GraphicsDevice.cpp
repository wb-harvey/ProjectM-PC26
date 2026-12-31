#include "Renderer/GraphicsDevice.hpp"

#include "Renderer/Graphics.hpp"

namespace libprojectM {
namespace Renderer {

GraphicsDevice::Scope::Scope(GraphicsDevice* device)
    : m_device(device)
{
    if (m_device != nullptr && m_device->m_scopes++ == 0)
    {
        m_device->Activate();
    }
    m_previousGraphics = Graphics::MakeCurrent(m_device != nullptr ? m_device->GetGraphics() : nullptr);
}

GraphicsDevice::Scope::~Scope()
{
    Graphics::MakeCurrent(m_previousGraphics);
    if (m_device != nullptr && --m_device->m_scopes == 0)
    {
        m_device->Deactivate();
    }
}

auto GraphicsDevice::WindowSize() -> std::pair<int, int>
{
    return {};
}

auto GraphicsDevice::BeginFrame(int, int) -> bool
{
    return false;
}

void GraphicsDevice::FinishFrame()
{
}

auto GraphicsDevice::ReadFrame(int, int, void*) -> bool
{
    return false;
}

auto GraphicsDevice::Present(bool) -> bool
{
    return false;
}

} // namespace Renderer
} // namespace libprojectM
