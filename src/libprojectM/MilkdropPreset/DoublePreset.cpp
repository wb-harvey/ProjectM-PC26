#include "DoublePreset.hpp"

#include "EquationCompiler.hpp"
#include "PresetFileParser.hpp"

#include <Renderer/TouchRenderer.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <sstream>
#include <utility>

namespace libprojectM {
namespace MilkdropPreset {

namespace {

auto CreatePreset(const std::string& data) -> std::unique_ptr<MilkdropPreset>
{
    std::istringstream stream(data);
    return std::make_unique<MilkdropPreset>(stream);
}

} // namespace

DoublePreset::DoublePreset(const DoublePresetFile& file)
    : m_first(CreatePreset(file.FirstPreset()))
    , m_second(CreatePreset(file.SecondPreset()))
    , m_blend(file.Blend())
{
    m_motionVectorUVMap = std::make_shared<Renderer::TextureAttachment>(Renderer::ColorFormat::RG16F, 0, 0);
    m_framebuffer.CreateColorAttachment(0, 0);
    m_framebuffer.CreateColorAttachment(1, 0);
    Renderer::Framebuffer::Unbind();

    constexpr float pi{3.14159265f};
    m_mix = 0.5f - 0.5f * std::cos(m_blend.progress * pi);

    PresetFileParser spriteSettings;
    std::istringstream spriteStream(file.Sprite());
    if (!file.Sprite().empty() && spriteSettings.Read(spriteStream))
    {
        m_sprite.Initialize(spriteSettings);
    }
}

void DoublePreset::Initialize(const Renderer::RenderContext& renderContext)
{
    EquationCompiler::ResetLoopLimit();

    SetSize(renderContext);
    SetMainTexture(m_framebuffer.GetColorAttachmentTexture(m_previousFrameBuffer, 0));

    for (auto* preset : {m_first.get(), m_second.get()})
    {
        preset->m_state.renderContext = renderContext;
        preset->m_state.blurTexture.Initialize(renderContext);
        preset->m_state.LoadShaders();
        preset->CompileCodeAndRunInitExpressions();
        preset->m_perPixelMesh.CompileWarpShader(preset->m_state);
        preset->m_finalComposite.CompileCompositeShader(preset->m_state);
    }
    m_sprite.LoadImage(m_second->m_state);

    // If only one of the presets has a composite shader, MilkDrop takes all settings which can't be mixed from the other one.
    bool const firstHasShader = m_first->m_finalComposite.HasCompositeShader();
    bool const secondHasShader = m_second->m_finalComposite.HasCompositeShader();
    if (firstHasShader != secondHasShader)
    {
        m_snap = firstHasShader ? -0.01f : 1.01f;
    }
}

void DoublePreset::RenderFrame(const libprojectM::Audio::FrameAudioData& audioData, const Renderer::RenderContext& renderContext)
{
    EquationCompiler::ResetLoopLimit();

    if (SetSize(renderContext))
    {
        m_isFirstFrame = true;
    }
    UpdateColorFormat(Renderer::RenderTargetColorFormat(renderContext.targetColorBits));

    for (auto* preset : {m_first.get(), m_second.get()})
    {
        auto& state = preset->m_state;
        state.audioData = audioData;
        state.renderContext = renderContext;
        state.UpdatePixelAlignedProjections();
        state.UpdateAudioTextures();
    }

    PerFrameUpdate();
    UpdateWeights();

    Renderer::Graphics::Get().SetViewport(0, 0, renderContext.viewportSizeX, renderContext.viewportSizeY);

    m_framebuffer.Bind(m_previousFrameBuffer);
    if (!m_isFirstFrame)
    {
        m_second->m_motionVectors.Draw(m_second->m_perFrameContext, m_motionVectorUVMap->Texture());
    }

    // y-flip the previous frame and assign the flipped texture as "main"
    m_flipTexture.Draw(*renderContext.shaderCache, m_framebuffer.GetColorAttachmentTexture(m_previousFrameBuffer, 0), nullptr, true, false);
    SetMainTexture(m_flipTexture.Texture());

    m_framebuffer.Bind(m_currentFrameBuffer);

    DrawWarp();
    DrawShapesAndWaves();

    // The blur is made from the shared canvas. Each preset has its own textures, but both use the same, mixed settings.
    {
        const auto currentImage = m_framebuffer.GetColorAttachmentTexture(m_currentFrameBuffer, 0);
        m_first->m_state.blurTexture.Update(*currentImage, m_second->m_perFrameContext);
        m_second->m_state.blurTexture.Update(*currentImage, m_second->m_perFrameContext);
    }

    if (renderContext.touchRenderer != nullptr)
    {
        renderContext.touchRenderer->Draw(audioData, renderContext);
    }

    m_flipTexture.Draw(*renderContext.shaderCache, m_framebuffer.GetColorAttachmentTexture(m_currentFrameBuffer, 0), nullptr, true, false);
    SetMainTexture(m_flipTexture.Texture());

    DrawComposite();

    std::swap(m_currentFrameBuffer, m_previousFrameBuffer);

    m_isFirstFrame = false;
}

auto DoublePreset::OutputTexture() const -> std::shared_ptr<Renderer::Texture>
{
    return m_framebuffer.GetColorAttachmentTexture(m_currentFrameBuffer, 0);
}

void DoublePreset::DrawInitialImage(const std::shared_ptr<Renderer::Texture>& image, const Renderer::RenderContext& renderContext)
{
    SetSize(renderContext);
    m_flipTexture.Draw(*renderContext.shaderCache, image, m_framebuffer, m_previousFrameBuffer);
}

void DoublePreset::BindFramebuffer()
{
    if (m_framebuffer.Width() > 0 && m_framebuffer.Height() > 0)
    {
        m_framebuffer.BindDraw(m_previousFrameBuffer);
    }
}

void DoublePreset::UpdateColorFormat(Renderer::ColorFormat colorFormat)
{
    bool changed = false;
    for (int framebufferIndex = 0; framebufferIndex < 2; framebufferIndex++)
    {
        changed |= m_framebuffer.SetColorAttachmentFormat(framebufferIndex, 0, colorFormat);
    }
    m_flipTexture.SetColorFormat(colorFormat);
    m_flipOutput.SetColorFormat(colorFormat);
    m_first->m_state.blurTexture.SetColorFormat(colorFormat);
    m_second->m_state.blurTexture.SetColorFormat(colorFormat);

    if (changed)
    {
        m_isFirstFrame = true;
    }
}

auto DoublePreset::SetSize(const Renderer::RenderContext& renderContext) -> bool
{
    m_motionVectorUVMap->SetSize(renderContext.viewportSizeX, renderContext.viewportSizeY);
    return m_framebuffer.SetSize(renderContext.viewportSizeX, renderContext.viewportSizeY);
}

void DoublePreset::SetMainTexture(const std::shared_ptr<Renderer::Texture>& texture)
{
    m_first->m_state.mainTexture = texture;
    m_second->m_state.mainTexture = texture;
}

void DoublePreset::PerFrameUpdate()
{
    m_first->PerFrameUpdate();
    m_second->PerFrameUpdate();

    auto& first = m_first->m_perFrameContext;
    auto& second = m_second->m_perFrameContext;

    using Variable = PRJM_EVAL_F* PerFrameContext::*;

    static constexpr std::array<Variable, 38> mixedVariables{{
        &PerFrameContext::decay,
        &PerFrameContext::wave_a, &PerFrameContext::wave_r, &PerFrameContext::wave_g, &PerFrameContext::wave_b,
        &PerFrameContext::wave_x, &PerFrameContext::wave_y, &PerFrameContext::wave_mystery, &PerFrameContext::wave_thickness,
        &PerFrameContext::ob_size, &PerFrameContext::ob_r, &PerFrameContext::ob_g, &PerFrameContext::ob_b, &PerFrameContext::ob_a,
        &PerFrameContext::ib_size, &PerFrameContext::ib_r, &PerFrameContext::ib_g, &PerFrameContext::ib_b, &PerFrameContext::ib_a,
        &PerFrameContext::mv_x, &PerFrameContext::mv_y, &PerFrameContext::mv_dx, &PerFrameContext::mv_dy, &PerFrameContext::mv_l,
        &PerFrameContext::mv_r, &PerFrameContext::mv_g, &PerFrameContext::mv_b, &PerFrameContext::mv_a,
        &PerFrameContext::echo_zoom, &PerFrameContext::echo_alpha, &PerFrameContext::gamma,
        &PerFrameContext::blur1_min, &PerFrameContext::blur2_min, &PerFrameContext::blur3_min,
        &PerFrameContext::blur1_max, &PerFrameContext::blur2_max, &PerFrameContext::blur3_max,
        &PerFrameContext::blur1_edge_darken}};

    static constexpr std::array<Variable, 11> switchedVariables{{
        &PerFrameContext::echo_orient,
        &PerFrameContext::wave_usedots, &PerFrameContext::wave_thick, &PerFrameContext::wave_additive, &PerFrameContext::wave_brighten,
        &PerFrameContext::darken_center, &PerFrameContext::wrap, &PerFrameContext::invert,
        &PerFrameContext::brighten, &PerFrameContext::darken, &PerFrameContext::solarize}};

    for (auto const variable : mixedVariables)
    {
        *(second.*variable) = static_cast<PRJM_EVAL_F>(m_mix) * *(second.*variable) + static_cast<PRJM_EVAL_F>(1.0f - m_mix) * *(first.*variable);
    }

    if (m_mix < m_snap)
    {
        for (auto const variable : switchedVariables)
        {
            *(second.*variable) = *(first.*variable);
        }
    }

    // The shaders of the first preset also have to know the range of the shared blur.
    *first.blur1_min = *second.blur1_min;
    *first.blur2_min = *second.blur2_min;
    *first.blur3_min = *second.blur3_min;
    *first.blur1_max = *second.blur1_max;
    *first.blur2_max = *second.blur2_max;
    *first.blur3_max = *second.blur3_max;

    // Two video echos with a different orientation can't be mixed. One fades out before the other one fades in.
    auto const& firstState = m_first->m_state;
    auto const& secondState = m_second->m_state;
    if (firstState.videoEchoAlpha > 0.01f && secondState.videoEchoAlpha > 0.01f &&
        firstState.videoEchoOrientation != secondState.videoEchoOrientation)
    {
        if (m_blend.progress < m_snap)
        {
            *second.echo_orient = static_cast<PRJM_EVAL_F>(firstState.videoEchoOrientation);
            *second.echo_alpha *= static_cast<PRJM_EVAL_F>(1.0f - 2.0f * m_mix);
        }
        else
        {
            *second.echo_alpha *= static_cast<PRJM_EVAL_F>(2.0f * m_mix - 1.0f);
        }
    }
}

void DoublePreset::UpdateWeights()
{
    auto const& context = m_second->m_state.renderContext;
    if (context.perPixelMeshX == 0 || context.perPixelMeshY == 0 ||
        (m_weights.gridX == context.perPixelMeshX && m_weights.gridY == context.perPixelMeshY &&
         m_weightsWidth == context.viewportSizeX && m_weightsHeight == context.viewportSizeY))
    {
        return;
    }

    m_weights.gridX = context.perPixelMeshX;
    m_weights.gridY = context.perPixelMeshY;
    m_weightsWidth = context.viewportSizeX;
    m_weightsHeight = context.viewportSizeY;
    m_weights.values = BlendPattern::Weights(m_blend, m_weights.gridX, m_weights.gridY, context.aspectX, context.aspectY);
}

void DoublePreset::DrawWarp()
{
    auto const firstVertices = m_first->m_perPixelMesh.CalculateTextureCoordinates(m_first->m_state, m_first->m_perFrameContext, m_first->m_perPixelContext);
    auto vertices = m_second->m_perPixelMesh.CalculateTextureCoordinates(m_second->m_state, m_second->m_perFrameContext, m_second->m_perPixelContext);
    if (vertices.empty() || vertices.size() != firstVertices.size() || vertices.size() != m_weights.values.size())
    {
        return;
    }

    // Both presets move the image to the same place, which is the mix of both movements.
    auto const lineLength = static_cast<size_t>(m_weights.gridX) + 1;
    for (size_t index = 0; index < vertices.size(); index++)
    {
        // The warp mesh starts at the top, the weights start at the bottom.
        size_t const row = static_cast<size_t>(m_weights.gridY) - index / lineLength;
        float const weight = m_weights.values[row * lineLength + index % lineLength];

        vertices[index].u = weight * vertices[index].u + (1.0f - weight) * firstVertices[index].u;
        vertices[index].v = weight * vertices[index].v + (1.0f - weight) * firstVertices[index].v;
        vertices[index].alpha = weight;
    }

    auto const decay = static_cast<float>(*m_second->m_perFrameContext.decay);
    bool const wrap = static_cast<float>(*m_second->m_perFrameContext.wrap) > m_snap;

    bool const hasShader = m_first->m_perPixelMesh.HasWarpShader() || m_second->m_perPixelMesh.HasWarpShader();

    // Add motion vector u/v texture for the first pass. The coordinates are the same in both.
    m_framebuffer.SetAttachment(m_currentFrameBuffer, 1, m_motionVectorUVMap);
    m_first->m_perPixelMesh.DrawBlended(m_first->m_state, m_first->m_perFrameContext, vertices, decay, wrap, false);
    m_framebuffer.RemoveColorAttachment(m_currentFrameBuffer, 1);

    if (hasShader)
    {
        m_second->m_perPixelMesh.DrawBlended(m_second->m_state, m_second->m_perFrameContext, vertices, decay, wrap, true);
    }
}

void DoublePreset::DrawShapesAndWaves()
{
    auto const& spriteState = m_second->m_state;
    float const progress = m_blend.progress;

    m_sprite.DrawLayer(spriteState, Sprite::Layer::AboveWarp);

    for (auto& shape : m_second->m_customShapes)
    {
        shape->Draw(m_second->RepeatShapeTexture(), progress);
    }
    for (auto& shape : m_first->m_customShapes)
    {
        shape->Draw(m_first->RepeatShapeTexture(), 1.0f - progress);
    }
    m_sprite.DrawLayer(spriteState, Sprite::Layer::AboveShapes);

    for (auto& wave : m_second->m_customWaveforms)
    {
        wave->Draw(m_second->m_perFrameContext, progress);
    }
    for (auto& wave : m_first->m_customWaveforms)
    {
        wave->Draw(m_first->m_perFrameContext, 1.0f - progress);
    }
    m_sprite.DrawLayer(spriteState, Sprite::Layer::AboveWaves);

    m_second->m_waveform.DrawMorphed(m_second->m_perFrameContext, m_first->m_state.waveMode, m_mix);

    if (*m_second->m_perFrameContext.darken_center > 0)
    {
        m_second->m_darkenCenter.Draw();
    }
    m_second->m_border.Draw(m_second->m_perFrameContext);
    m_sprite.DrawLayer(spriteState, Sprite::Layer::AboveBorders);
}

void DoublePreset::DrawComposite()
{
    auto& first = *m_first;
    auto& second = *m_second;
    bool const firstHasShader = first.m_finalComposite.HasCompositeShader();
    bool const secondHasShader = second.m_finalComposite.HasCompositeShader();

    m_framebuffer.BindRead(m_currentFrameBuffer);
    m_framebuffer.BindDraw(m_previousFrameBuffer);

    if (firstHasShader && secondHasShader)
    {
        first.m_finalComposite.Draw(first.m_state, first.m_perFrameContext);
        second.m_finalComposite.DrawBlended(second.m_state, second.m_perFrameContext, m_weights, false);
    }
    else
    {
        // The old-school effects of the preset without a shader, always with the mixed settings.
        auto& classic = secondHasShader ? first : second;
        classic.m_finalComposite.Draw(classic.m_state, second.m_perFrameContext);

        // These are still upside down.
        m_flipOutput.Draw(*second.m_state.renderContext.shaderCache, m_framebuffer.GetColorAttachmentTexture(m_previousFrameBuffer, 0), m_framebuffer, m_previousFrameBuffer, true, false);

        m_framebuffer.BindRead(m_currentFrameBuffer);
        m_framebuffer.BindDraw(m_previousFrameBuffer);

        if (secondHasShader)
        {
            second.m_finalComposite.DrawBlended(second.m_state, second.m_perFrameContext, m_weights, false);
        }
        else if (firstHasShader)
        {
            first.m_finalComposite.DrawBlended(first.m_state, first.m_perFrameContext, m_weights, true);
        }
    }

    if (m_sprite.IsOnTop())
    {
        if (m_sprite.BurnsIn())
        {
            m_framebuffer.BindDraw(m_currentFrameBuffer);
            m_sprite.Draw(second.m_state);
        }
        m_framebuffer.BindDraw(m_previousFrameBuffer);
        m_sprite.Draw(second.m_state);
    }
}

} // namespace MilkdropPreset
} // namespace libprojectM
