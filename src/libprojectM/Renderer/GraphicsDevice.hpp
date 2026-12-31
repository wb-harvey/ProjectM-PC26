/**
 * @file GraphicsDevice.hpp
 * @brief What an instance draws with if it doesn't use the application's OpenGL context.
 */
#pragma once

#include <cstddef>
#include <utility>

namespace libprojectM {
namespace Renderer {

/**
 * @brief A graphics API together with the objects needed to use it, and optionally a window to draw to.
 */
class GraphicsDevice
{
public:
    /**
     * @brief Selects a device for the current thread, and selects the previous one again when it's destroyed.
     *
     * The settings of the application don't change. Can be nested, as applications call projectM in callbacks.
     */
    class Scope
    {
    public:
        /**
         * @brief Constructor.
         * @param device The device, or nullptr for the OpenGL context of the application.
         */
        explicit Scope(GraphicsDevice* device);
        ~Scope();

        Scope(const Scope&) = delete;
        Scope(Scope&&) = delete;
        auto operator=(const Scope&) -> Scope& = delete;
        auto operator=(Scope&&) -> Scope& = delete;

    private:
        GraphicsDevice* m_device{};
        class Graphics* m_previousGraphics{};
    };

    GraphicsDevice() = default;
    virtual ~GraphicsDevice() = default;

    GraphicsDevice(const GraphicsDevice&) = delete;
    GraphicsDevice(GraphicsDevice&&) = delete;
    auto operator=(const GraphicsDevice&) -> GraphicsDevice& = delete;
    auto operator=(GraphicsDevice&&) -> GraphicsDevice& = delete;

    /**
     * @brief Returns true if the device stopped working, and has to be replaced.
     */
    virtual auto IsLost() -> bool = 0;

    // For windows. All of these need a scope.

    /**
     * @brief Returns the current width and height of the window.
     */
    virtual auto WindowSize() -> std::pair<int, int>;

    /**
     * @brief Prepares drawing a frame.
     * @return false if that's not possible.
     */
    virtual auto BeginFrame(int width, int height) -> bool;

    /**
     * @brief Finishes the frame.
     */
    virtual void FinishFrame();

    /**
     * @brief Copies the finished frame as BGRA pixels, with the top row first.
     */
    virtual auto ReadFrame(int width, int height, void* pixels) -> bool;

    /**
     * @brief Shows the finished frame in the window.
     */
    virtual auto Present(bool waitForScreen) -> bool;

protected:
    /**
     * @brief Returns the graphics API, or nullptr for OpenGL.
     */
    virtual auto GetGraphics() -> class Graphics* = 0;

    /**
     * @brief Saves the settings of the application, and activates those of the device.
     */
    virtual void Activate() = 0;

    /**
     * @brief Activates the settings of the application again.
     */
    virtual void Deactivate() = 0;

private:
    int m_scopes{}; //!< The number of nested scopes.
};

} // namespace Renderer
} // namespace libprojectM
