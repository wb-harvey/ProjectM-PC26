#include "Border.hpp"

#include "PerFrameContext.hpp"

#include <Renderer/BlendMode.hpp>

namespace libprojectM {
namespace MilkdropPreset {

Border::Border(PresetState& presetState)
    : m_presetState(presetState)
    , m_borderMesh(Renderer::VertexBufferUsage::StreamDraw)
{
    m_borderMesh.SetRenderPrimitiveType(Renderer::Mesh::PrimitiveType::Triangles);
    m_borderMesh.SetVertexCount(8);

    m_borderMesh.Indices().Set({
    {
        0, 1, 4,
        1, 4, 5,
        2, 3, 6,
        3, 7, 6,
        2, 0, 6,
        0, 4, 6,
        3, 7, 5,
        1, 3, 5
    }});
}

void Border::Draw(const PerFrameContext& presetPerFrameContext)
{
    // Draw Borders
    float const outerBorderSize = static_cast<float>(*presetPerFrameContext.ob_size);
    float const innerBorderSize = static_cast<float>(*presetPerFrameContext.ib_size);

    // No additive drawing for borders
    Renderer::BlendMode::Set(true, Renderer::BlendMode::Function::SourceAlpha, Renderer::BlendMode::Function::OneMinusSourceAlpha);

    auto shader = m_presetState.untexturedShader.lock();
    shader->Bind();
    shader->SetUniformMat4x4("vertex_transformation", m_presetState.pixelAlignedProjection);
    shader->SetUniformFloat("vertex_point_size", 1.0f);

    m_borderMesh.Bind();

    for (int border = 0; border < 2; border++)
    {
        float r = (border == 0) ? static_cast<float>(*presetPerFrameContext.ob_r) : static_cast<float>(*presetPerFrameContext.ib_r);
        float g = (border == 0) ? static_cast<float>(*presetPerFrameContext.ob_g) : static_cast<float>(*presetPerFrameContext.ib_g);
        float b = (border == 0) ? static_cast<float>(*presetPerFrameContext.ob_b) : static_cast<float>(*presetPerFrameContext.ib_b);
        float a = (border == 0) ? static_cast<float>(*presetPerFrameContext.ob_a) : static_cast<float>(*presetPerFrameContext.ib_a);

        if (a > 0.001f)
        {
            // As in Milkdrop, colors are cut down to 8 bits. Values outside of 0..1 wrap around, some presets rely on it.
            Renderer::Graphics::Get().SetVertexAttributeValue(1,
                                                              Renderer::Color::ToByteSteps(r),
                                                              Renderer::Color::ToByteSteps(g),
                                                              Renderer::Color::ToByteSteps(b),
                                                              Renderer::Color::ToByteSteps(a));

            float innerRadius = (border == 0) ? 1.0f - outerBorderSize : 1.0f - outerBorderSize - innerBorderSize;
            float outerRadius = (border == 0) ? 1.0f : 1.0f - outerBorderSize;

            // A border ending exactly at the edge of the image misses the top row of pixels because of the pixel alignment,
            // so draw it a bit beyond the edge. A border without a width must stay invisible.
            if (outerRadius == 1.0f && innerRadius < 1.0f)
            {
                outerRadius = 1.1f;
            }

             m_borderMesh.Vertices().Set({{outerRadius, outerRadius},
                                                     {outerRadius, -outerRadius},
                                                     {-outerRadius, outerRadius},
                                                     {-outerRadius, -outerRadius},
                                                     {innerRadius, innerRadius},
                                                     {innerRadius, -innerRadius},
                                                     {-innerRadius, innerRadius},
                                                     {-innerRadius, -innerRadius}});

            m_borderMesh.Update();
            m_borderMesh.Draw();
        }
    }

    Renderer::Mesh::Unbind();
    Renderer::Shader::Unbind();
    Renderer::BlendMode::SetBlendActive(false);
}

} // namespace MilkdropPreset
} // namespace libprojectM
