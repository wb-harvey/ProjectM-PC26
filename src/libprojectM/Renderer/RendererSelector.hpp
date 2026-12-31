/**
 * @file RendererSelector.hpp
 * @brief Finds a renderer that works.
 */
#pragma once

#include "Renderer/GraphicsDevice.hpp"

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace libprojectM {
namespace Renderer {

/**
 * @brief The ways to draw into a window.
 */
enum class RendererType : uint8_t
{
    Automatic,     //!< The first one that works. As the current renderer: none.
    D3D11,         //!< Direct3D 11 on the graphics card.
    OpenGL,        //!< OpenGL.
    D3D11Software, //!< Direct3D 11 on the processor.
};

/**
 * @brief Tries the renderers in their order, and decides what to do after a device was lost.
 */
class RendererSelector
{
public:
    using TimePoint = std::chrono::steady_clock::time_point;

    /**
     * @brief Creates a device. Throws an exception or returns nullptr if it isn't available.
     */
    using Factory = std::function<std::unique_ptr<GraphicsDevice>(RendererType)>;

    /**
     * @brief Creates everything needed to draw with the device. Throws an exception if that fails.
     */
    using Setup = std::function<void(GraphicsDevice&)>;

    /**
     * @brief Constructor.
     * @param factory Creates the devices.
     * @param type The only renderer to use, or Automatic to try all of them.
     * @param now Returns the current time.
     */
    RendererSelector(Factory factory, RendererType type, std::function<TimePoint()> now = std::chrono::steady_clock::now);

    /**
     * @brief Creates a device.
     *
     * If the current one was lost, the same renderer is tried first, unless it was already lost during the last minute.
     * After all renderers have failed, they aren't tried again for a second.
     *
     * @param setup Creates everything needed to draw with the device. If it fails, the next renderer is tried.
     * @return The device, or nullptr if no renderer works.
     */
    auto Select(const Setup& setup) -> std::unique_ptr<GraphicsDevice>;

    /**
     * @brief Returns the renderer of the last device created, or Automatic if no renderer worked.
     */
    auto Current() const -> RendererType;

private:
    Factory m_factory;
    std::function<TimePoint()> m_now;
    std::vector<RendererType> m_types; //!< The renderers to try, in this order.
    size_t m_index{};                  //!< The current renderer.
    bool m_works{false};               //!< true if the current renderer was working.
    bool m_wasLost{false};             //!< true if a device was lost before.
    bool m_hasFailed{false};           //!< true if all renderers have failed.
    TimePoint m_lastLoss;              //!< The time a device was lost last.
    TimePoint m_lastFailure;           //!< The time all renderers failed last.
};

} // namespace Renderer
} // namespace libprojectM
