#include "Waveform.hpp"

#include "PerFrameContext.hpp"
#include "PresetState.hpp"

#include "Waveforms/Factory.hpp"

#include <projectM-opengl.h>

#include <Audio/AudioConstants.hpp>

#include <algorithm>
#include <cmath>

using libprojectM::Renderer::RenderItem;

namespace libprojectM {
namespace MilkdropPreset {

Waveform::Waveform(PresetState& presetState)
    : RenderItem()
    , m_presetState(presetState)
{
    RenderItem::Init();
}

void Waveform::InitVertexAttrib()
{
    glEnableVertexAttribArray(0);
    glDisableVertexAttribArray(1);

    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);

    std::vector<Point> vertexData;
    vertexData.resize(std::max(libprojectM::Audio::SpectrumSamples, libprojectM::Audio::WaveformSamples) * 2 + 2);
    glBufferData(GL_ARRAY_BUFFER, sizeof(Point) * vertexData.size(), vertexData.data(), GL_STREAM_DRAW);
}

void Waveform::Draw(const PerFrameContext& presetPerFrameContext)
{
    // The per-frame code can change the mode and the drawing flags at any time.
    auto const mode = static_cast<WaveformMode>(static_cast<int>(*presetPerFrameContext.wave_mode) % static_cast<int>(WaveformMode::Count));
    bool const additive = *presetPerFrameContext.wave_additive != 0.0;
    bool const useDots = *presetPerFrameContext.wave_usedots != 0.0;
    bool const thick = *presetPerFrameContext.wave_thick != 0.0;

    if (!m_waveformMath || mode != m_mode)
    {
        m_mode = mode;
        m_waveformMath = Waveforms::Factory::Create(m_mode);
        if (!m_waveformMath)
        {
            return;
        }
    }

#ifndef USE_GLES
    glDisable(GL_LINE_SMOOTH);
#endif
    glLineWidth(1);

    m_presetState.untexturedShader.Bind();
    m_presetState.untexturedShader.SetUniformMat4x4("vertex_transformation", m_presetState.pixelAlignedProjectionFlipped);
    m_presetState.untexturedShader.SetUniformFloat("vertex_point_size", 1.0f);

    glBindVertexArray(m_vaoID);
    glBindBuffer(GL_ARRAY_BUFFER, m_vboID);

    // Additive wave drawing (vice overwrite)
    glEnable(GL_BLEND);
    if (additive)
    {
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    }
    else
    {
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }

    auto smoothedVertices = m_waveformMath->GetVertices(m_presetState, presetPerFrameContext);

    for (auto& smoothedWave : smoothedVertices)
    {
        if (smoothedWave.empty())
        {
            continue;
        }

        m_tempAlpha = static_cast<float>(*presetPerFrameContext.wave_a);
        MaximizeColors(presetPerFrameContext);

        // Always draw "thick" dots.
        const auto iterations = thick || useDots ? 4 : 1;

        const auto incrementX = 2.0f / static_cast<float>(m_presetState.renderContext.viewportSizeX);
        const auto incrementY = 2.0f / static_cast<float>(m_presetState.renderContext.viewportSizeY);

        GLuint drawType = useDots ? GL_POINTS : (m_waveformMath->IsLoop() ? GL_LINE_LOOP : GL_LINE_STRIP);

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
                        smoothedWave[j].x += incrementX;
                    }
                    break;

                case 2:
                    for (auto j = 0U; j < smoothedWave.size(); j++)
                    {
                        smoothedWave[j].y += incrementY;
                    }
                    break;

                case 3:
                    for (auto j = 0U; j < smoothedWave.size(); j++)
                    {
                        smoothedWave[j].x -= incrementX;
                    }
                    break;
            }

            glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(Point) * smoothedWave.size(), smoothedWave.data());
            glDrawArrays(drawType, 0, static_cast<GLsizei>(smoothedWave.size()));

            if (drawType != GL_POINTS)
            {
                // Direct3D 9 also draws the last pixel of each line segment, while OpenGL leaves it out.
                // Without it, a small wave with segments shorter than a pixel would be invisible.
                glDrawArrays(GL_POINTS, 1, static_cast<GLsizei>(smoothedWave.size()) - 1);
            }
        }
    }

    glDisable(GL_BLEND);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    Renderer::Shader::Unbind();
}

void Waveform::ModulateOpacityByVolume()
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
        m_tempAlpha = (volume > 0.0f && m_tempAlpha > 0.0f) ? 1.0f : 0.0f;
    }
    else
    {
        m_tempAlpha *= volume / range;
    }
}

void Waveform::MaximizeColors(const PerFrameContext& presetPerFrameContext)
{
    //wave color brightening
    //
    //forces max color value to 1.0 and scales
    // the rest accordingly
    // Milkdrop's code reduces the opacity of modes 2, 3 and 5 only if the canvas is exactly 256, 512, 1024 or
    // 2048 pixels wide. The canvas has the size of the window, so in practice the opacity is used as it is.
    if (m_mode == WaveformMode::XYOscillationSpiral)
    {
        m_tempAlpha *= 1.25f;
    }
    else if (m_mode == WaveformMode::CenteredSpiroVolume)
    {
        m_tempAlpha *= 1.3f;
        // Milkdrop uses the absolute treble level here, which is well above 1 with most music.
        // The relative level is the lower limit, so the wave stays visible if there's hardly any treble.
        m_tempAlpha *= std::pow(std::max(m_presetState.audioData.trebAbsolute, m_presetState.audioData.treb), 2.0f);
    }

    if (m_presetState.modWaveAlphaByvolume)
    {
        ModulateOpacityByVolume();
    }

    if (m_tempAlpha < 0.0f)
    {
        m_tempAlpha = 0.0f;
    }

    if (m_tempAlpha > 1.0f)
    {
        m_tempAlpha = 1.0f;
    }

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

    glVertexAttrib4f(1, waveR, waveG, waveB, m_tempAlpha);
}

} // namespace MilkdropPreset
} // namespace libprojectM
