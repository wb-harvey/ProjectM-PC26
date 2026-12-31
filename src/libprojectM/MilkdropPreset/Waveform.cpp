#include "Waveform.hpp"

#include "PerFrameContext.hpp"
#include "PresetState.hpp"

#include "Waveforms/Factory.hpp"

#include <Renderer/BlendMode.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace libprojectM {
namespace MilkdropPreset {

Waveform::Waveform(PresetState& presetState)
    : m_presetState(presetState)
    , m_waveMesh(Renderer::VertexBufferUsage::StreamDraw)
{
}

auto Waveform::ToMode(int mode) -> WaveformMode
{
    return static_cast<WaveformMode>(mode % static_cast<int>(WaveformMode::Count));
}

void Waveform::Draw(const PerFrameContext& presetPerFrameContext)
{
    // The per-frame code can change the mode and the drawing flags at any time.
    auto const mode = ToMode(static_cast<int>(*presetPerFrameContext.wave_mode));

    if (!m_waveformMath || mode != m_mode)
    {
        m_mode = mode;
        m_waveformMath = Waveforms::Factory::Create(m_mode);
        if (!m_waveformMath)
        {
            return;
        }
    }

    auto smoothedVertices = m_waveformMath->GetVertices(m_presetState, presetPerFrameContext);
    DrawVertices(presetPerFrameContext, smoothedVertices, m_waveformMath->IsLoop(), Opacity(presetPerFrameContext, m_mode));
}

void Waveform::DrawMorphed(const PerFrameContext& presetPerFrameContext, int oldMode, float mix)
{
    auto const mode = ToMode(static_cast<int>(*presetPerFrameContext.wave_mode));
    if (mode == ToMode(oldMode))
    {
        Draw(presetPerFrameContext);
        return;
    }

    if (!m_waveformMath || mode != m_mode)
    {
        m_mode = mode;
        m_waveformMath = Waveforms::Factory::Create(m_mode);
    }
    if (!m_oldWaveformMath || ToMode(oldMode) != m_oldMode)
    {
        m_oldMode = ToMode(oldMode);
        m_oldWaveformMath = Waveforms::Factory::Create(m_oldMode);
    }
    if (!m_waveformMath || !m_oldWaveformMath)
    {
        return;
    }

    // Both modes can have two separate lines. As in Milkdrop, the points of both are used one after another.
    auto const join = [](const VertexLists& lines, size_t& firstLineLength) {
        auto vertices = lines[0];
        vertices.insert(vertices.end(), lines[1].begin(), lines[1].end());
        firstLineLength = lines[1].empty() ? vertices.size() : lines[0].size();
        return vertices;
    };

    size_t lineBreak{};
    size_t oldLineBreak{};
    auto vertices = join(m_waveformMath->GetUnsmoothedVertices(m_presetState, presetPerFrameContext), lineBreak);
    auto const oldVertices = join(m_oldWaveformMath->GetUnsmoothedVertices(m_presetState, presetPerFrameContext), oldLineBreak);
    if (vertices.empty() || oldVertices.empty())
    {
        return;
    }

    float const step = static_cast<float>(oldVertices.size() - 1) / static_cast<float>(vertices.size());
    for (size_t i = 0; i < vertices.size(); i++)
    {
        float const position = static_cast<float>(i) * step;
        auto const index = static_cast<size_t>(position);
        float const fraction = position - static_cast<float>(index);

        auto oldVertex = oldVertices[index];
        if (index + 1 == oldLineBreak && oldLineBreak < oldVertices.size())
        {
            // Never interpolate from the end of the first to the start of the second line.
            lineBreak = i + 1;
        }
        else if (index + 1 < oldVertices.size())
        {
            oldVertex.SetX(oldVertex.X() + (oldVertices[index + 1].X() - oldVertex.X()) * fraction);
            oldVertex.SetY(oldVertex.Y() + (oldVertices[index + 1].Y() - oldVertex.Y()) * fraction);
        }

        vertices[i] = Renderer::Point(vertices[i].X() * mix + oldVertex.X() * (1.0f - mix),
                                      vertices[i].Y() * mix + oldVertex.Y() * (1.0f - mix));
    }

    auto const breakPosition = vertices.begin() + static_cast<std::ptrdiff_t>(std::min(lineBreak, vertices.size()));
    VertexLists smoothedVertices;
    Waveforms::WaveformMath::SmoothWave({vertices.begin(), breakPosition}, smoothedVertices[0]);
    Waveforms::WaveformMath::SmoothWave({breakPosition, vertices.end()}, smoothedVertices[1]);

    float const opacity = Opacity(presetPerFrameContext, m_mode) * mix + Opacity(presetPerFrameContext, m_oldMode) * (1.0f - mix);
    DrawVertices(presetPerFrameContext, smoothedVertices, false, opacity);
}

void Waveform::DrawVertices(const PerFrameContext& presetPerFrameContext, VertexLists& smoothedVertices, bool isLoop, float opacity)
{
    bool const additive = *presetPerFrameContext.wave_additive != 0.0;
    bool const useDots = *presetPerFrameContext.wave_usedots != 0.0;
    bool const thick = *presetPerFrameContext.wave_thick != 0.0;

    Renderer::Graphics::Get().SetLineSmoothing(false);
    Renderer::Graphics::Get().SetLineWidth(1.0f);

    auto shader = m_presetState.untexturedShader.lock();
    shader->Bind();
    shader->SetUniformMat4x4("vertex_transformation", m_presetState.pixelAlignedProjectionFlipped);
    shader->SetUniformFloat("vertex_point_size", 1.0f);

    // Additive wave drawing (vice overwrite)
    if (additive)
    {
        Renderer::BlendMode::Set(true, Renderer::BlendMode::Function::SourceAlpha, Renderer::BlendMode::Function::One);
    }
    else
    {
        Renderer::BlendMode::Set(true, Renderer::BlendMode::Function::SourceAlpha, Renderer::BlendMode::Function::OneMinusSourceAlpha);
    }

    auto const color = Color(presetPerFrameContext, opacity);

    auto const thickness = std::min(static_cast<float>(*presetPerFrameContext.wave_thickness), 50.0f);
    if (thickness > 0.0f)
    {
        for (auto const& smoothedWave : smoothedVertices)
        {
            std::vector<ThickLine::Vertex> line;
            line.reserve(smoothedWave.size());
            for (auto const& point : smoothedWave)
            {
                line.push_back({point, {color[0], color[1], color[2], color[3]}, thickness});
            }
            if (useDots)
            {
                m_thickLine.DrawDots(line, m_presetState.renderContext.viewportSizeX, m_presetState.renderContext.viewportSizeY);
            }
            else if (!line.empty())
            {
                m_thickLine.DrawLine(line, isLoop, m_presetState.renderContext.viewportSizeX, m_presetState.renderContext.viewportSizeY);
            }
        }

        Renderer::BlendMode::SetBlendActive(false);
        Renderer::Shader::Unbind();
        return;
    }

    Renderer::Graphics::Get().SetVertexAttributeValue(1, color[0], color[1], color[2], color[3]);

    for (auto& smoothedWave : smoothedVertices)
    {
        if (smoothedWave.empty())
        {
            continue;
        }

        // Always draw "thick" dots.
        const auto iterations = thick || useDots ? 4 : 1;

        // One pixel to the right and one down. The positions of this waveform point up.
        const auto incrementX = 2.0f / static_cast<float>(m_presetState.renderContext.viewportSizeX);
        const auto incrementY = -2.0f / static_cast<float>(m_presetState.renderContext.viewportSizeY);

        m_waveMesh.SetRenderPrimitiveType(useDots
                                              ? Renderer::Mesh::PrimitiveType::Points
                                          : isLoop
                                              ? Renderer::Mesh::PrimitiveType::LineLoop
                                              : Renderer::Mesh::PrimitiveType::LineStrip);

        // If thick outline is used, draw the shape four times with slight offsets
        // (top left, top right, bottom right, bottom left).
        for (auto iteration = 0; iteration < iterations; iteration++)
        {
            switch (iteration)
            {
                case 0:
                    break;

                case 1:
                    for (auto j = 0U; j < smoothedWave.size(); j++)
                    {
                        smoothedWave[j].SetX(smoothedWave[j].X() + incrementX);
                    }
                    break;

                case 2:
                    for (auto j = 0U; j < smoothedWave.size(); j++)
                    {
                        smoothedWave[j].SetY(smoothedWave[j].Y() + incrementY);
                    }
                    break;

                case 3:
                    for (auto j = 0U; j < smoothedWave.size(); j++)
                    {
                        smoothedWave[j].SetX(smoothedWave[j].X() - incrementX);
                    }
                    break;
            }

            m_waveMesh.Vertices().Set(smoothedWave);
            m_waveMesh.Indices().Resize(smoothedWave.size());
            m_waveMesh.Indices().MakeContinuous();
            m_waveMesh.Update();
            m_waveMesh.Draw();

            if (!useDots)
            {
                // Direct3D 9 also draws the last pixel of each line segment, while OpenGL leaves it out.
                // Without it, a small wave with segments shorter than a pixel would be invisible.
                m_waveMesh.DrawPoints(1, static_cast<uint32_t>(smoothedWave.size()) - 1);
            }
        }
    }

    Renderer::BlendMode::SetBlendActive(false);
    Renderer::Mesh::Unbind();
    Renderer::Shader::Unbind();
}

auto Waveform::ModulateOpacityByVolume(float opacity) const -> float
{
    //modulate volume by opacity
    //
    //set an upper and lower bound and linearly
    //calculate the opacity from 0=lower to 1=upper
    //based on current volume
    //
    //the result scales the opacity calculated so far, and is only limited to 0..1 later on
    float const range = m_presetState.modWaveAlphaEnd - m_presetState.modWaveAlphaStart;
    float const volume = m_presetState.audioData.vol - m_presetState.modWaveAlphaStart;
    if (std::fabs(range) < 0.0001f)
    {
        return (volume > 0.0f && opacity > 0.0f) ? 1.0f : 0.0f;
    }

    return opacity * volume / range;
}

auto Waveform::Opacity(const PerFrameContext& presetPerFrameContext, WaveformMode mode) const -> float
{
    auto opacity = static_cast<float>(*presetPerFrameContext.wave_a);

    // Milkdrop's code reduces the opacity of modes 2, 3 and 5 only if the canvas is exactly 256, 512, 1024 or
    // 2048 pixels wide. The canvas has the size of the window, so in practice the opacity is used as it is.
    if (mode == WaveformMode::XYOscillationSpiral)
    {
        opacity *= 1.25f;
    }
    else if (mode == WaveformMode::CenteredSpiroVolume)
    {
        opacity *= 1.3f;
        // Milkdrop uses the absolute treble level here, which is well above 1 with most music.
        // The relative level is the lower limit, so the wave stays visible if there's hardly any treble.
        opacity *= std::pow(std::max(m_presetState.audioData.trebAbsolute, m_presetState.audioData.treb), 2.0f);
    }

    if (m_presetState.modWaveAlphaByvolume)
    {
        opacity = ModulateOpacityByVolume(opacity);
    }

    return std::min(std::max(opacity, 0.0f), 1.0f);
}

auto Waveform::Color(const PerFrameContext& presetPerFrameContext, float opacity) -> std::array<float, 4>
{
    //wave color brightening
    //
    //forces max color value to 1.0 and scales
    // the rest accordingly
    float waveR{std::min(std::max(static_cast<float>(*presetPerFrameContext.wave_r), 0.0f), 1.0f)};
    float waveG{std::min(std::max(static_cast<float>(*presetPerFrameContext.wave_g), 0.0f), 1.0f)};
    float waveB{std::min(std::max(static_cast<float>(*presetPerFrameContext.wave_b), 0.0f), 1.0f)};

    if (*presetPerFrameContext.wave_brighten > 0)
    {
        constexpr float fMaximizeWaveColorAmount = 1.0f;

        float max = waveR;
        if (max < waveG)
        {
            max = waveG;
        }
        if (max < waveB)
        {
            max = waveB;
        }
        if (max > 0.01f)
        {
            waveR = waveR / max * fMaximizeWaveColorAmount + waveR * (1.0f - fMaximizeWaveColorAmount);
            waveG = waveG / max * fMaximizeWaveColorAmount + waveG * (1.0f - fMaximizeWaveColorAmount);
            waveB = waveB / max * fMaximizeWaveColorAmount + waveB * (1.0f - fMaximizeWaveColorAmount);
        }
    }

    // MilkDrop doesn't draw a wave with a lower opacity, and passes the color with 8 bits.
    if (opacity < 0.004f)
    {
        opacity = 0.0f;
    }

    return {{Renderer::Color::ToByteSteps(waveR),
             Renderer::Color::ToByteSteps(waveG),
             Renderer::Color::ToByteSteps(waveB),
             Renderer::Color::ToByteSteps(opacity)}};
}

} // namespace MilkdropPreset
} // namespace libprojectM
