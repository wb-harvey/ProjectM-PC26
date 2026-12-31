/**
 * @file OpenGLWindow.hpp
 * @brief Draws into a window with an OpenGL context of its own. Windows only.
 */
#pragma once

#include "Renderer/GraphicsDevice.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace libprojectM {
namespace Renderer {

/**
 * @brief Creates an OpenGL 3.3 context for a window.
 */
class OpenGLWindow : public GraphicsDevice
{
public:
    /**
     * @brief Constructor.
     * @param window The window.
     * @throws std::runtime_error Thrown if the graphics driver doesn't support OpenGL 3.3.
     */
    explicit OpenGLWindow(HWND window);

    ~OpenGLWindow() override;

    auto IsLost() -> bool override;
    auto WindowSize() -> std::pair<int, int> override;
    auto BeginFrame(int width, int height) -> bool override;
    void FinishFrame() override;
    auto ReadFrame(int width, int height, void* pixels) -> bool override;
    auto Present(bool waitForScreen) -> bool override;

protected:
    auto GetGraphics() -> Graphics* override;
    void Activate() override;
    void Deactivate() override;

private:
    using SetSwapInterval = BOOL(WINAPI*)(int);

    /**
     * @brief Creates the context, and loads the OpenGL functions if that wasn't done before.
     */
    void Create();

    /**
     * @brief Deletes the context, and frees the window.
     */
    void Destroy();

    HWND m_window{};
    HDC m_deviceContext{};
    HGLRC m_context{};
    SetSwapInterval m_setSwapInterval{};
    int m_swapInterval{-1};
    int m_width{};
    int m_height{};
    bool m_hasFrame{false}; //!< true if there is a frame that wasn't shown yet.

    HDC m_previousDeviceContext{}; //!< The device context of the application while this one is active.
    HGLRC m_previousContext{};     //!< The OpenGL context of the application while this one is active.
};

} // namespace Renderer
} // namespace libprojectM
