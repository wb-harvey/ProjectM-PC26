#include "Renderer/RendererSelector.hpp"

#include <Logging.hpp>

#include <exception>
#include <string>

namespace libprojectM {
namespace Renderer {

namespace {

constexpr std::chrono::seconds LossPeriod{60}; //!< A renderer lost twice within this time isn't used again.
constexpr std::chrono::seconds RetryPeriod{1}; //!< The time to wait if no renderer works.

auto Name(RendererType type) -> std::string
{
    switch (type)
    {
        case RendererType::D3D11:
            return "Direct3D 11";
        case RendererType::OpenGL:
            return "OpenGL";
        case RendererType::D3D11Software:
            return "Direct3D 11 (software)";
        default:
            return "none";
    }
}

} // namespace

RendererSelector::RendererSelector(Factory factory, RendererType type, std::function<TimePoint()> now)
    : m_factory(std::move(factory))
    , m_now(std::move(now))
{
    if (type == RendererType::Automatic)
    {
        m_types = {RendererType::D3D11, RendererType::OpenGL, RendererType::D3D11Software};
    }
    else
    {
        m_types = {type};
    }
}

auto RendererSelector::Select(const Setup& setup) -> std::unique_ptr<GraphicsDevice>
{
    auto const now = m_now();

    if (m_works)
    {
        LOG_WARN("[RendererSelector] The graphics device was lost: " + Name(m_types[m_index]));
        if (m_wasLost && now - m_lastLoss < LossPeriod)
        {
            m_index = (m_index + 1) % m_types.size();
        }
        m_wasLost = true;
        m_lastLoss = now;
        m_works = false;
    }
    else if (m_hasFailed && now - m_lastFailure < RetryPeriod)
    {
        return {};
    }

    for (size_t tries = 0; tries < m_types.size(); tries++)
    {
        auto const type = m_types[m_index];
        std::string reason{"not available"};
        try
        {
            auto device = m_factory(type);
            if (device)
            {
                setup(*device);
                LOG_INFO("[RendererSelector] Drawing with " + Name(type));
                m_works = true;
                m_hasFailed = false;
                return device;
            }
        }
        catch (const std::exception& ex)
        {
            reason = ex.what();
        }
        catch (...)
        {
            reason = "unknown error";
        }

        LOG_WARN("[RendererSelector] Can't draw with " + Name(type) + ": " + reason);
        m_index = (m_index + 1) % m_types.size();
    }

    m_index = 0;
    m_hasFailed = true;
    m_lastFailure = m_now();
    return {};
}

auto RendererSelector::Current() const -> RendererType
{
    return m_works ? m_types[m_index] : RendererType::Automatic;
}

} // namespace Renderer
} // namespace libprojectM
