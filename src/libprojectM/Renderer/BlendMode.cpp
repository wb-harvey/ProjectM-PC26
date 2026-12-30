#include "Renderer/BlendMode.hpp"

namespace libprojectM {
namespace Renderer {

void BlendMode::Set(bool enable, Function srcFunc, Function dstFunc)
{
    SetBlendActive(enable);
    SetBlendFunction(srcFunc, dstFunc);
}

void BlendMode::SetBlendActive(bool enable)
{
    Graphics::Get().SetBlending(enable);
}

void BlendMode::SetBlendFunction(Function srcFunc, Function dstFunc)
{
    Graphics::Get().SetBlendFunction(srcFunc, dstFunc);
}

void BlendMode::SetBlendFunction(Function srcFunc, Function dstFunc, Function srcAlphaFunc, Function dstAlphaFunc)
{
    Graphics::Get().SetBlendFunction(srcFunc, dstFunc, srcAlphaFunc, dstAlphaFunc);
}

} // namespace Renderer
} // namespace libprojectM
