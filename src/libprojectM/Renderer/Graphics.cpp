#include "Renderer/Graphics.hpp"

#include "Renderer/OpenGL/OpenGLGraphics.hpp"

namespace libprojectM {
namespace Renderer {

namespace {

/// Each thread can draw another projectM instance, and they don't need to use the same graphics API.
thread_local Graphics* currentGraphics{nullptr};

} // namespace

auto Graphics::Get() -> Graphics&
{
    if (currentGraphics != nullptr)
    {
        return *currentGraphics;
    }

    static OpenGLGraphics openGL;
    return openGL;
}

auto Graphics::MakeCurrent(Graphics* graphics) -> Graphics*
{
    auto* const previousGraphics = currentGraphics;
    currentGraphics = graphics;
    return previousGraphics;
}

} // namespace Renderer
} // namespace libprojectM
