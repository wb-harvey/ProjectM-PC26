/**
 * @file D3D11Graphics.hpp
 * @brief Draws with Direct3D 11.
 */
#pragma once

#include "Renderer/D3D11/CompiledShaders.hpp"
#include "Renderer/Graphics.hpp"

#include <d3d11.h>
#include <wrl/client.h>

#include <array>
#include <map>
#include <unordered_map>

namespace libprojectM {
namespace Renderer {

/**
 * @brief The Direct3D 11 implementation of the graphics interface.
 *
 * Direct3D stores images with the top row first, and has its Y axis pointing down in images, but up on the screen.
 * To get the same results as OpenGL without changing any texture coordinates, all images are stored upside down, as
 * they are in OpenGL. The vertex shaders turn the positions over, and FinishFrame() turns the finished image the right
 * way up.
 *
 * Shaders are written in HLSL for shader model 5, with "main" as the entry point:
 * - Vertex attributes have the semantic ATTRIBUTE, followed by the index of the attribute.
 * - Vertex shaders pass the position through ClipPosition(), which is always available.
 * - Uniforms are global variables. Matrices are used as in OpenGL: mul(matrix, vector).
 * - A texture named "name" is read with the sampler state named "name_state". The uniform with the name of the
 *   texture selects the texture unit of both.
 */
class D3D11Graphics : public Graphics
{
public:
    /**
     * @brief Constructor.
     * @param device The device to draw with. Uses its immediate context.
     */
    explicit D3D11Graphics(ID3D11Device* device);

    /**
     * @brief Selects the image FinishFrame() draws to. The contents of framebuffer 0 are lost if its size changes.
     * @param target The application's render target, a flat texture. nullptr to release the current one.
     * @return false if it can't be used.
     */
    auto SetOutput(ID3D11RenderTargetView* target) -> bool;

    /**
     * @brief Releases the application's render target, but keeps the contents of framebuffer 0.
     */
    void ReleaseOutputTarget();

    /**
     * @brief Draws the contents of framebuffer 0 to the application's render target.
     */
    void FinishFrame();

    auto Language() const -> ShaderLanguage override;
    void CheckRequirements() override;
    auto IsLost() -> bool override;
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

private:
    template<class T>
    using ComPtr = Microsoft::WRL::ComPtr<T>;

    static constexpr int MaxColorBuffers{D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT}; //!< The number of images drawn to at once.
    static constexpr int MaxAttributes{16};                                      //!< The number of vertex attributes, same as in OpenGL.

    struct Texture {
        ColorFormat format{ColorFormat::None};
        int width{};
        int height{};
        TextureWrap wrap{TextureWrap::Repeat};
        TextureFilter filter{TextureFilter::Linear};
        bool useMipmaps{true};                       //!< false if only the first level is used.
        ComPtr<ID3D11Resource> resource;             //!< The image, or empty if it has no contents yet.
        ComPtr<ID3D11ShaderResourceView> shaderView; //!< Used to read the image. Created when first needed.
        ComPtr<ID3D11RenderTargetView> targetView;   //!< Used to draw to the image. Created when first needed.
    };

    struct Sampler {
        TextureWrap wrap{TextureWrap::Repeat};
        TextureFilter filter{TextureFilter::Linear};
    };

    struct TextureUnit {
        uint32_t texture2D{};
        uint32_t texture3D{};
        uint32_t sampler{};
    };

    struct Framebuffer {
        std::map<AttachmentPoint, uint32_t> attachments;
        std::vector<AttachmentPoint> drawBuffers{AttachmentPoint::Color0};
    };

    struct Buffer {
        ComPtr<ID3D11Buffer> buffer;
        size_t capacity{};             //!< The size of the buffer in bytes, which can be larger than its contents.
        std::vector<uint32_t> indices; //!< A copy of the contents of index buffers.
    };

    struct VertexAttribute {
        bool enabled{false};
        uint32_t buffer{};
        int components{4};
        UINT stride{};
    };

    struct VertexArray {
        std::array<VertexAttribute, MaxAttributes> attributes;
        uint32_t indexBuffer{};
    };

    enum Stage
    {
        VertexStage,
        PixelStage,
        StageCount
    };

    /// The values of a group of uniforms.
    struct ConstantBuffer {
        Stage stage{};
        UINT slot{};
        std::vector<uint8_t> values;
        ComPtr<ID3D11Buffer> buffer;
        bool changed{true};
    };

    /// Where the value of a uniform is stored.
    struct Uniform {
        size_t constantBuffer{};
        size_t offset{};
        size_t size{};
        bool isFloat{};
        bool isInteger{};
    };

    /// A texture or sampler state used by a program.
    struct ResourceSlot {
        Stage stage{};
        UINT slot{};
        TextureType type{TextureType::None}; //!< The type of the texture, or None for a sampler state.
        std::string name;                    //!< The name of the uniform that selects the unit.
        int unit{};
    };

    struct Program {
        ComPtr<ID3D11VertexShader> vertexShader;
        ComPtr<ID3D11PixelShader> pixelShader;
        CompiledShaders::Code vertexShaderCode; //!< Needed to create the input layouts.
        std::vector<uint32_t> attributes;  //!< The vertex attributes used.
        std::vector<ConstantBuffer> constantBuffers;
        std::unordered_multimap<std::string, Uniform> uniforms;
        std::vector<ResourceSlot> resources;
        std::map<uint64_t, ComPtr<ID3D11InputLayout>> inputLayouts; //!< One for each combination of attribute sizes.
    };

    using Targets = std::array<Texture*, MaxColorBuffers>;

    /**
     * @brief Creates the image of a texture.
     * @return The image, or nullptr if it couldn't be created.
     */
    auto CreateImage(TextureType type, ColorFormat format, int width, int height, int depth,
                     bool mipmaps, const void* data) -> ComPtr<ID3D11Resource>;

    auto ShaderView(Texture& texture) -> ID3D11ShaderResourceView*;
    auto TargetView(Texture& texture) -> ID3D11RenderTargetView*;
    auto SamplerState(TextureWrap wrap, TextureFilter filter) -> ID3D11SamplerState*;

    /**
     * @brief Returns the textures the current framebuffer draws to, with nullptr for unused ones.
     */
    auto CurrentTargets() -> Targets;

    void CompileStage(Program& program, Stage stage, const std::string& source);

    void BindTargets(const Targets& targets);
    void UnbindTargets();
    void BindBlendState(const Targets& targets);
    void BindResources(const Program& program);
    void BindConstantBuffers(Program& program);
    auto BindAttributes(Program& program) -> bool;

    /**
     * @brief Creates the rasterizer state used for all drawing, if it doesn't exist yet.
     * @return False if it couldn't be created.
     */
    auto CreateRasterizerState() -> bool;

    /**
     * @brief Prepares everything for drawing, except for the indices and the topology.
     * @return true if there is anything to draw with and to.
     */
    auto PrepareDraw() -> bool;

    /**
     * @brief Draws shapes, translating those Direct3D doesn't have.
     * @param type The shapes to draw.
     * @param indices The vertices to use, or nullptr to use them in the order they're stored.
     * @param first The first vertex if there are no indices.
     * @param count The number of vertices.
     * @param indexBuffer A buffer with the same indices, or nullptr if there are none.
     */
    void DrawShapes(PrimitiveType type, const uint32_t* indices, uint32_t first, size_t count, ID3D11Buffer* indexBuffer);

    /**
     * @brief Makes sure a buffer has space for the given number of bytes.
     * @return false if the buffer couldn't be created.
     */
    auto Reserve(Buffer& buffer, UINT bindFlags, size_t size) -> bool;

    /**
     * @brief Replaces the start of a buffer.
     */
    void Write(const Buffer& buffer, size_t size, const void* data);

    /**
     * @brief Returns the buffer bound to the given binding point, or nullptr if there is none.
     */
    auto BoundBuffer(BufferType type) -> Buffer*;

    ComPtr<ID3D11Device> m_device;
    ComPtr<ID3D11DeviceContext> m_context;

    // Objects
    uint32_t m_lastId{};
    std::unordered_map<uint32_t, Texture> m_textures;
    std::unordered_map<uint32_t, Sampler> m_samplers;
    std::unordered_map<uint32_t, Framebuffer> m_framebuffers;
    std::unordered_map<uint32_t, Program> m_programs;
    std::unordered_map<uint32_t, Buffer> m_buffers;
    std::unordered_map<uint32_t, VertexArray> m_vertexArrays;

    // Settings
    std::unordered_map<int, TextureUnit> m_textureUnits;
    int m_currentUnit{};
    uint32_t m_readFramebuffer{};
    uint32_t m_drawFramebuffer{};
    uint32_t m_program{};
    uint32_t m_vertexBuffer{};
    uint32_t m_vertexArray{};
    std::array<std::array<float, 4>, MaxAttributes> m_attributeValues; //!< Used for the attributes not read from a buffer.
    std::array<bool, MaxColorBuffers> m_maskedBuffers{};
    D3D11_VIEWPORT m_viewport{};
    bool m_blending{false};
    int m_pointSize{1};
    std::array<BlendFunction, 4> m_blendFunctions{{BlendFunction::One, BlendFunction::Zero, BlendFunction::One, BlendFunction::Zero}};

    // Output
    ComPtr<ID3D11RenderTargetView> m_outputTarget; //!< The application's image.
    Texture m_output;                              //!< The contents of framebuffer 0.
    ComPtr<ID3D11VertexShader> m_outputVertexShader;
    ComPtr<ID3D11PixelShader> m_outputPixelShader;
    ComPtr<ID3D11PixelShader> m_outputPixelShaderSrgb; //!< Used if Direct3D converts the colors to sRGB.
    bool m_outputIsSrgb{false};                        //!< true if the application's image has an sRGB format.

    // Direct3D objects for the settings
    std::array<ID3D11RenderTargetView*, MaxColorBuffers> m_boundTargets{}; //!< The images currently drawn to.
    std::map<uint64_t, ComPtr<ID3D11BlendState>> m_blendStates;
    std::array<ComPtr<ID3D11SamplerState>, 8> m_samplerStates;
    ComPtr<ID3D11RasterizerState> m_rasterizerState;
    ComPtr<ID3D11Buffer> m_attributeValueBuffer; //!< Contains m_attributeValues.
    bool m_attributeValuesChanged{true};
    Buffer m_temporaryIndices;                                       //!< The indices of translated shapes.
    std::array<ComPtr<ID3D11ShaderResourceView>, 2> m_emptyTextures; //!< Read if no flat or volume texture is bound.
};

} // namespace Renderer
} // namespace libprojectM
