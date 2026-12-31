/**
 * @file OpenGLGraphics.hpp
 * @brief Draws with OpenGL or OpenGL ES.
 */
#pragma once

#include "Renderer/Graphics.hpp"

namespace libprojectM {
namespace Renderer {

/**
 * @brief The OpenGL and OpenGL ES implementation of the graphics interface.
 *
 * Has no data of its own, as the OpenGL context keeps all objects and settings.
 */
class OpenGLGraphics : public Graphics
{
public:
    auto Language() const -> ShaderLanguage override;
    void CheckRequirements() override;
    auto MaximumTextureSize() -> int override;
    auto CanRenderToHalfFloat() -> bool override;

    auto CreateTexture() -> uint32_t override;
    void DeleteTexture(uint32_t texture) override;
    void BindTexture(int unit, TextureType type, uint32_t texture) override;
    void SetTextureImage(uint32_t texture, TextureType type, ColorFormat format,
                         int width, int height, int depth, const void* data) override;
    void UpdateTextureImage(uint32_t texture, ColorFormat format,
                            int x, int y, int width, int height, const void* data) override;
    void GenerateMipmaps(uint32_t texture, TextureType type) override;
    void DisableMipmaps(uint32_t texture, TextureType type) override;
    void SetTextureSampling(uint32_t texture, TextureType type, TextureWrap wrap, TextureFilter filter) override;

    auto CreateSampler(TextureWrap wrap, TextureFilter filter) -> uint32_t override;
    void DeleteSampler(uint32_t sampler) override;
    void SetSamplerWrap(uint32_t sampler, TextureWrap wrap) override;
    void SetSamplerFilter(uint32_t sampler, TextureFilter filter) override;
    void BindSampler(int unit, uint32_t sampler) override;

    void CreateFramebuffers(int count, uint32_t* framebuffers) override;
    void DeleteFramebuffers(int count, const uint32_t* framebuffers) override;
    void BindFramebuffer(FramebufferTarget target, uint32_t framebuffer) override;
    auto BoundFramebuffer(FramebufferTarget target) -> uint32_t override;
    void AttachTexture(AttachmentPoint point, uint32_t texture) override;
    void SetDrawBuffers(const std::vector<AttachmentPoint>& buffers) override;
    void MaskDrawBuffer(int bufferIndex, bool masked) override;
    void Clear(float red, float green, float blue, float alpha) override;
    void BindOutputFramebuffer(uint32_t framebuffer) override;
    auto FramebufferColorBits(uint32_t framebuffer) -> int override;

    auto CreateProgram() -> uint32_t override;
    void DeleteProgram(uint32_t program) override;
    void CompileProgram(uint32_t program, const std::string& vertexShaderSource, const std::string& fragmentShaderSource) override;
    auto ValidateProgram(uint32_t program, std::string& validationMessage) -> bool override;
    void UseProgram(uint32_t program) override;
    void SetUniform(uint32_t program, const char* name, UniformType type, const void* values) override;

    auto CreateBuffer() -> uint32_t override;
    void DeleteBuffer(uint32_t buffer) override;
    void BindBuffer(BufferType type, uint32_t buffer) override;
    void SetBufferData(BufferType type, size_t size, const void* data, VertexBufferUsage usage) override;
    void UpdateBufferData(BufferType type, size_t size, const void* data) override;
    auto CreateVertexArray() -> uint32_t override;
    void DeleteVertexArray(uint32_t vertexArray) override;
    void BindVertexArray(uint32_t vertexArray) override;
    void SetVertexAttribute(uint32_t index, int components, size_t stride) override;
    void EnableVertexAttribute(uint32_t index, bool enable) override;
    void SetVertexAttributeValue(uint32_t index, float x, float y, float z, float w) override;

    void SetViewport(int x, int y, int width, int height) override;
    void SetBlending(bool enable) override;
    void SetBlendFunction(BlendFunction source, BlendFunction destination) override;
    void SetBlendFunction(BlendFunction source, BlendFunction destination,
                          BlendFunction sourceAlpha, BlendFunction destinationAlpha) override;
    void SetLineSmoothing(bool enable) override;
    void SetLineWidth(float width) override;
    void SetPointSize(int size) override;
    auto LineWidthRange() -> std::pair<float, float> override;
    void DrawIndexed(PrimitiveType type, size_t count) override;
    void Draw(PrimitiveType type, uint32_t first, uint32_t count) override;
};

} // namespace Renderer
} // namespace libprojectM
