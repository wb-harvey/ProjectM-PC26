#include "Renderer/OpenGL/OpenGLWindow.hpp"

#include "Renderer/OpenGL/OpenGL.h"
#include "Renderer/Platform/GLResolver.hpp"
#include "Renderer/Platform/GladLoader.hpp"

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <utility>

namespace libprojectM {
namespace Renderer {

OpenGLWindow::OpenGLWindow(HWND window)
    : m_window(window)
{
    m_previousDeviceContext = wglGetCurrentDC();
    m_previousContext = wglGetCurrentContext();
    try
    {
        Create();
    }
    catch (...)
    {
        Deactivate();
        Destroy();
        throw;
    }
    Deactivate();
}

OpenGLWindow::~OpenGLWindow()
{
    if (wglGetCurrentContext() == m_context)
    {
        wglMakeCurrent(nullptr, nullptr);
    }
    Destroy();
}

void OpenGLWindow::Create()
{
    m_deviceContext = GetDC(m_window);
    if (m_deviceContext == nullptr)
    {
        throw std::runtime_error("The window doesn't exist.");
    }

    // This can only be set once for each window.
    if (GetPixelFormat(m_deviceContext) == 0)
    {
        PIXELFORMATDESCRIPTOR description{};
        description.nSize = sizeof(description);
        description.nVersion = 1;
        description.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        description.iPixelType = PFD_TYPE_RGBA;
        description.cColorBits = 32;
        auto const format = ChoosePixelFormat(m_deviceContext, &description);
        if (format == 0 || SetPixelFormat(m_deviceContext, format, &description) == FALSE)
        {
            throw std::runtime_error("There is no OpenGL pixel format for the window.");
        }
    }

    // The function to select a version is only available with a context.
    auto* const temporaryContext = wglCreateContext(m_deviceContext);
    if (temporaryContext == nullptr || wglMakeCurrent(m_deviceContext, temporaryContext) == FALSE)
    {
        wglDeleteContext(temporaryContext);
        throw std::runtime_error("Could not create an OpenGL context.");
    }
    using CreateContextAttributes = HGLRC(WINAPI*)(HDC, HGLRC, const int*);
    auto const createContext = reinterpret_cast<CreateContextAttributes>(
        reinterpret_cast<void*>(wglGetProcAddress("wglCreateContextAttribsARB")));
    if (createContext != nullptr)
    {
        // Major version, minor version, profile: core
        int const attributes[] = {0x2091, 3, 0x2092, 3, 0x9126, 1, 0};
        m_context = createContext(m_deviceContext, nullptr, attributes);
    }
    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(temporaryContext);

    if (m_context == nullptr || wglMakeCurrent(m_deviceContext, m_context) == FALSE)
    {
        throw std::runtime_error("The graphics driver doesn't support OpenGL 3.3.");
    }

    m_setSwapInterval = reinterpret_cast<SetSwapInterval>(reinterpret_cast<void*>(wglGetProcAddress("wglSwapIntervalEXT")));

    if (!Platform::GLResolver::Instance().Initialize(nullptr, nullptr) || !Platform::GladLoader::Instance().Initialize())
    {
        throw std::runtime_error("Could not load the OpenGL functions.");
    }
}

void OpenGLWindow::Destroy()
{
    if (m_context != nullptr)
    {
        wglDeleteContext(m_context);
        m_context = nullptr;
    }
    if (m_deviceContext != nullptr)
    {
        ReleaseDC(m_window, m_deviceContext);
        m_deviceContext = nullptr;
    }
}

auto OpenGLWindow::IsLost() -> bool
{
    return false;
}

auto OpenGLWindow::GetGraphics() -> Graphics*
{
    return nullptr;
}

void OpenGLWindow::Activate()
{
    m_previousDeviceContext = wglGetCurrentDC();
    m_previousContext = wglGetCurrentContext();
    if (m_previousContext != m_context)
    {
        wglMakeCurrent(m_deviceContext, m_context);
    }
}

void OpenGLWindow::Deactivate()
{
    if (m_previousContext != m_context)
    {
        wglMakeCurrent(m_previousDeviceContext, m_previousContext);
    }
}

auto OpenGLWindow::WindowSize() -> std::pair<int, int>
{
    RECT area{};
    GetClientRect(m_window, &area);
    return {area.right, area.bottom};
}

auto OpenGLWindow::BeginFrame(int width, int height) -> bool
{
    m_hasFrame = false;
    m_width = width;
    m_height = height;
    return wglGetCurrentContext() == m_context;
}

void OpenGLWindow::FinishFrame()
{
    m_hasFrame = true;
}

auto OpenGLWindow::ReadFrame(int width, int height, void* pixels) -> bool
{
    if (!m_hasFrame || width != m_width || height != m_height)
    {
        return false;
    }

    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, width, height, GL_BGRA, GL_UNSIGNED_BYTE, pixels);

    // OpenGL starts with the bottom row.
    auto* const bytes = static_cast<uint8_t*>(pixels);
    auto const rowSize = static_cast<size_t>(width) * 4;
    for (int y = 0; y < height / 2; y++)
    {
        std::swap_ranges(bytes + rowSize * y, bytes + rowSize * (y + 1), bytes + rowSize * (height - 1 - y));
    }
    for (size_t alpha = 3; alpha < rowSize * height; alpha += 4)
    {
        bytes[alpha] = 255;
    }
    return true;
}

auto OpenGLWindow::Present(bool waitForScreen) -> bool
{
    if (!m_hasFrame)
    {
        return false;
    }
    m_hasFrame = false;

    int const swapInterval = waitForScreen ? 1 : 0;
    if (m_setSwapInterval != nullptr && swapInterval != m_swapInterval)
    {
        m_setSwapInterval(swapInterval);
        m_swapInterval = swapInterval;
    }
    return SwapBuffers(m_deviceContext) != FALSE;
}

} // namespace Renderer
} // namespace libprojectM
