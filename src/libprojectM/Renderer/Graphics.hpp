/**
 * @file Graphics.hpp
 * @brief The interface between projectM's rendering code and the graphics API.
 *
 * Everything outside the implementation's own folder draws through this interface, and doesn't know which graphics
 * API is used. All images are stored with the bottom row first, and coordinates follow the OpenGL conventions.
 */
#pragma once

#include "Renderer/ColorFormat.hpp"
#include "Renderer/VertexBufferUsage.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace libprojectM {
namespace Renderer {

/**
 * @brief The kinds of textures.
 */
enum class TextureType : uint8_t
{
    None,      //!< No texture.
    Texture2D, //!< A flat image.
    Texture3D  //!< A volume texture.
};

/**
 * @brief What a texture shows outside the 0 to 1 range of its coordinates.
 */
enum class TextureWrap : uint8_t
{
    Repeat,     //!< The texture is repeated.
    ClampToEdge //!< The color of the nearest edge pixel.
};

/**
 * @brief How the pixels of a texture are filtered. Mipmaps are only used to make a texture smaller.
 */
enum class TextureFilter : uint8_t
{
    Nearest,       //!< The nearest pixel.
    Linear,        //!< Mixes the nearest pixels.
    NearestMipmap, //!< The nearest pixel in the nearest mipmap level.
    LinearMipmap   //!< Mixes the nearest pixels in the two nearest mipmap levels.
};

/**
 * @brief The factors colors are multiplied with when blending.
 */
enum class BlendFunction : int
{
    Zero,                     //!< Source or destination color is multiplied by 0, returning black
    One,                      //!< Source or destination color is multiplied by 1, keeping it unchanged
    SourceColor,              //!< Color is multiplied with source color
    OneMinusSourceColor,      //!< Color is multiplied with 1 - source color
    DestinationColor,         //!< Color is multiplied with destination color
    OneMinusDestinationColor, //!< Color is multiplied with 1 - destination color
    SourceAlpha,              //!< Color is multiplied with source alpha value
    OneMinusSourceAlpha,      //!< Color is multiplied with 1 - source alpha value
    DestinationAlpha,         //!< Color is multiplied with destination alpha value
    OneMinusDestinationAlpha, //!< Color is multiplied with 1 - destination alpha value
    ConstantColor,            //!< Color is multiplied with a constant color value
    OneMinusConstantColor,    //!< Color is multiplied with 1 - a constant color value
    ConstantAlpha,            //!< Color is multiplied with a constant alpha value
    OneMinusConstantAlpha,    //!< Color is multiplied with 1 - a constant alpha value
    SourceAlphaSaturate,      //!< Color is multiplied with min(source alpha, 1 - destination alpha)
    Source1Color,             //!< Color is multiplied with the second source color
    OneMinusSource1Color,     //!< Color is multiplied with 1 - the second source color
    Source1Alpha,             //!< Color is multiplied with the second source alpha value
    OneMinusSource1Alpha      //!< Color is multiplied with 1 - the second source alpha value
};

/**
 * @brief The shapes vertices are drawn as.
 */
enum class PrimitiveType : uint8_t
{
    Points,        //!< Renders each vertex as a single texel.
    Lines,         //!< Renders individual lines, one for each 2 vertices.
    LineStrip,     //!< Renders all vertices as a continuous line.
    LineLoop,      //!< Renders all vertices as a continuous line, plus an additional line from the last to first vertex.
    Triangles,     //!< Renders vertices as individual triangles, with three vertices/indices making up one triangle.
    TriangleStrip, //!< Renders vertices as a continuous strip of triangles, where 2 vertices are shared between each old and new triangle.
    TriangleFan    //!< Renders a fan of triangles, with the first vertex being used as the first vertex of all rendered triangles.
};

/**
 * @brief The kinds of data buffers.
 */
enum class BufferType : uint8_t
{
    Vertices, //!< Vertex attributes.
    Indices   //!< Vertex indices.
};

/**
 * @brief The framebuffer that is read from, drawn to, or both.
 */
enum class FramebufferTarget : uint8_t
{
    Read,       //!< The framebuffer read from.
    Draw,       //!< The framebuffer drawn to.
    ReadAndDraw //!< Both.
};

/**
 * @brief The places textures can be attached to a framebuffer.
 */
enum class AttachmentPoint : int
{
    Color0 = 0,        //!< The first color texture. Add an index to get the others.
    Depth = 100,       //!< The depth buffer.
    Stencil = 101,     //!< The stencil buffer.
    DepthStencil = 102 //!< A combined depth and stencil buffer.
};

/**
 * @brief The data types of shader uniforms.
 */
enum class UniformType : uint8_t
{
    Float,
    Float2,
    Float3,
    Float4,
    Int,
    Int2,
    Int3,
    Int4,
    Mat3x4,
    Mat4x4
};

/**
 * @brief The languages shaders can be written in.
 */
enum class ShaderLanguage : uint8_t
{
    GLSL, //!< OpenGL and OpenGL ES.
    HLSL  //!< Direct3D 11.
};

/**
 * @brief Everything projectM needs from a graphics API.
 *
 * Objects are identified by numbers, 0 is never a valid object. Framebuffer 0 is the window. Like in OpenGL, bound
 * objects and settings stay until they're changed, and are used by the next draw call.
 *
 * Only call this with the application's graphics context being current.
 */
class Graphics
{
public:
    virtual ~Graphics() = default;

    /**
     * @brief Returns the graphics API the current thread uses. This is OpenGL if no other was selected.
     */
    static auto Get() -> Graphics&;

    /**
     * @brief Selects the graphics API the current thread uses.
     *
     * Objects belong to the graphics API they were created with, which has to be selected again before using or
     * deleting them.
     * @param graphics The graphics API, or nullptr to use OpenGL.
     * @return The previously selected one, or nullptr if it was OpenGL.
     */
    static auto MakeCurrent(Graphics* graphics) -> Graphics*;

    /**
     * @brief Returns the language of the shaders passed to CompileProgram().
     */
    virtual auto Language() const -> ShaderLanguage = 0;

    /**
     * @brief Checks if the graphics API is available, and new enough for projectM.
     * @throws std::runtime_error Thrown if it isn't. Contains the reason.
     */
    virtual void CheckRequirements() = 0;

    /**
     * @brief Returns true if the graphics device stopped working, and everything created with it is useless.
     */
    virtual auto IsLost() -> bool
    {
        return false;
    }

    /**
     * @brief Returns the largest width and height a texture can have.
     */
    virtual auto MaximumTextureSize() -> int = 0;

    /**
     * @brief Returns whether 16-bit floating-point textures can be rendered to.
     */
    virtual auto CanRenderToHalfFloat() -> bool = 0;

    // Textures

    /**
     * @brief Creates a texture. It has no contents and size until SetTextureImage() is called.
     */
    virtual auto CreateTexture() -> uint32_t = 0;

    virtual void DeleteTexture(uint32_t texture) = 0;

    /**
     * @brief Binds a texture to a texture unit.
     * @param unit The texture unit.
     * @param type The type of the texture.
     * @param texture The texture, or 0 to unbind the current one.
     */
    virtual void BindTexture(int unit, TextureType type, uint32_t texture) = 0;

    /**
     * @brief Sets the size, format and contents of a texture. Unbinds any texture of this type from the current unit.
     * @param texture The texture.
     * @param type The type of the texture.
     * @param format The pixel format, both of the texture and the data.
     * @param width The width in pixels.
     * @param height The height in pixels.
     * @param depth The depth in pixels. Only used for volume textures.
     * @param data The tightly packed pixels, or nullptr to leave the contents undefined.
     */
    virtual void SetTextureImage(uint32_t texture, TextureType type, ColorFormat format,
                                 int width, int height, int depth, const void* data) = 0;

    /**
     * @brief Replaces a part of a flat texture. Unbinds any texture from the first unit.
     * @param texture The texture.
     * @param format The pixel format the texture was created with.
     * @param x The first column.
     * @param y The first row.
     * @param width The number of columns.
     * @param height The number of rows.
     * @param data The tightly packed pixels.
     */
    virtual void UpdateTextureImage(uint32_t texture, ColorFormat format,
                                    int x, int y, int width, int height, const void* data) = 0;

    /**
     * @brief Calculates all mipmap levels from the first one. Unbinds any texture of this type from the first unit.
     */
    virtual void GenerateMipmaps(uint32_t texture, TextureType type) = 0;

    /**
     * @brief Makes a texture complete without mipmaps. Unbinds any texture of this type from the first unit.
     */
    virtual void DisableMipmaps(uint32_t texture, TextureType type) = 0;

    /**
     * @brief Sets how a texture is read if no sampler is bound. Unbinds any texture of this type from the current unit.
     */
    virtual void SetTextureSampling(uint32_t texture, TextureType type, TextureWrap wrap, TextureFilter filter) = 0;

    // Samplers

    virtual auto CreateSampler(TextureWrap wrap, TextureFilter filter) -> uint32_t = 0;

    virtual void DeleteSampler(uint32_t sampler) = 0;

    virtual void SetSamplerWrap(uint32_t sampler, TextureWrap wrap) = 0;

    virtual void SetSamplerFilter(uint32_t sampler, TextureFilter filter) = 0;

    /**
     * @brief Binds a sampler to a texture unit.
     * @param unit The texture unit.
     * @param sampler The sampler, or 0 to use the settings of the texture.
     */
    virtual void BindSampler(int unit, uint32_t sampler) = 0;

    // Framebuffers

    virtual void CreateFramebuffers(int count, uint32_t* framebuffers) = 0;

    virtual void DeleteFramebuffers(int count, const uint32_t* framebuffers) = 0;

    virtual void BindFramebuffer(FramebufferTarget target, uint32_t framebuffer) = 0;

    /**
     * @brief Returns the framebuffer that is currently read from or drawn to.
     * @param target Either Read or Draw.
     */
    virtual auto BoundFramebuffer(FramebufferTarget target) -> uint32_t = 0;

    /**
     * @brief Attaches a flat texture to the framebuffer that is drawn to.
     * @param point The place to attach it to.
     * @param texture The texture, or 0 to detach the current one.
     */
    virtual void AttachTexture(AttachmentPoint point, uint32_t texture) = 0;

    /**
     * @brief Selects the attachments of the current framebuffer that are drawn to.
     */
    virtual void SetDrawBuffers(const std::vector<AttachmentPoint>& buffers) = 0;

    /**
     * @brief Enables or disables drawing to a color buffer.
     * @param bufferIndex The color buffer. OpenGL ES always changes all of them.
     * @param masked true to leave the buffer unchanged, false to draw to it.
     */
    virtual void MaskDrawBuffer(int bufferIndex, bool masked) = 0;

    /**
     * @brief Fills the current framebuffer with a color.
     */
    virtual void Clear(float red, float green, float blue, float alpha) = 0;

    /**
     * @brief Binds a framebuffer of the application, or the window, for drawing the finished image.
     */
    virtual void BindOutputFramebuffer(uint32_t framebuffer) = 0;

    /**
     * @brief Returns the bits per color channel of a framebuffer's first color buffer.
     * @param framebuffer The framebuffer, or 0 for the window.
     * @return The number of red bits, or 8 if it can't be determined.
     */
    virtual auto FramebufferColorBits(uint32_t framebuffer) -> int = 0;

    // Shaders

    /**
     * @brief Creates an empty shader program.
     */
    virtual auto CreateProgram() -> uint32_t = 0;

    virtual void DeleteProgram(uint32_t program) = 0;

    /**
     * @brief Compiles a vertex and fragment shader into a program.
     * @throws ShaderException Thrown if compilation of a shader or program linking failed.
     */
    virtual void CompileProgram(uint32_t program, const std::string& vertexShaderSource, const std::string& fragmentShaderSource) = 0;

    /**
     * @brief Validates that a program can run in the current state.
     * @param program The program.
     * @param validationMessage Receives the message of the graphics API, if there is any.
     * @return true if the program can run.
     */
    virtual auto ValidateProgram(uint32_t program, std::string& validationMessage) -> bool = 0;

    /**
     * @brief Selects the program to draw with, or none if it's 0.
     */
    virtual void UseProgram(uint32_t program) = 0;

    /**
     * @brief Sets a uniform of the program in use. Does nothing if the program has no such uniform.
     * @param program The program in use.
     * @param name The name of the uniform.
     * @param type The type of the uniform.
     * @param values The values. Matrices are stored column by column.
     */
    virtual void SetUniform(uint32_t program, const char* name, UniformType type, const void* values) = 0;

    // Vertices

    virtual auto CreateBuffer() -> uint32_t = 0;

    virtual void DeleteBuffer(uint32_t buffer) = 0;

    /**
     * @brief Binds a data buffer. Index buffers are remembered by the bound vertex array.
     */
    virtual void BindBuffer(BufferType type, uint32_t buffer) = 0;

    /**
     * @brief Creates the bound buffer's storage and fills it.
     */
    virtual void SetBufferData(BufferType type, size_t size, const void* data, VertexBufferUsage usage) = 0;

    /**
     * @brief Replaces the contents of the bound buffer, starting with the first byte.
     */
    virtual void UpdateBufferData(BufferType type, size_t size, const void* data) = 0;

    /**
     * @brief Creates an object that remembers the vertex attributes and the index buffer of a mesh.
     */
    virtual auto CreateVertexArray() -> uint32_t = 0;

    virtual void DeleteVertexArray(uint32_t vertexArray) = 0;

    virtual void BindVertexArray(uint32_t vertexArray) = 0;

    /**
     * @brief Reads a vertex attribute from the bound vertex buffer.
     * @param index The attribute's index, its "location" in the vertex shader.
     * @param components The number of floats per vertex.
     * @param stride The number of bytes from one vertex to the next.
     */
    virtual void SetVertexAttribute(uint32_t index, int components, size_t stride) = 0;

    /**
     * @brief Sets whether an attribute is read from a buffer, or has the same value for all vertices.
     */
    virtual void EnableVertexAttribute(uint32_t index, bool enable) = 0;

    /**
     * @brief Sets the value of an attribute that isn't read from a buffer.
     */
    virtual void SetVertexAttributeValue(uint32_t index, float x, float y, float z, float w) = 0;

    // Drawing

    virtual void SetViewport(int x, int y, int width, int height) = 0;

    virtual void SetBlending(bool enable) = 0;

    /**
     * @brief Sets the blending factors, used for both the colors and alpha.
     */
    virtual void SetBlendFunction(BlendFunction source, BlendFunction destination) = 0;

    /**
     * @brief Sets the blending factors separately for the colors and alpha.
     */
    virtual void SetBlendFunction(BlendFunction source, BlendFunction destination,
                                  BlendFunction sourceAlpha, BlendFunction destinationAlpha) = 0;

    /**
     * @brief Sets whether the edges of lines are smooth. Not available in OpenGL ES, and ignored by some drivers.
     */
    virtual void SetLineSmoothing(bool enable) = 0;

    virtual void SetLineWidth(float width) = 0;

    /**
     * @brief Sets the size of points in pixels. OpenGL ES uses the size set by the vertex shader instead.
     */
    virtual void SetPointSize(int size) = 0;

    /**
     * @brief Returns the smallest and largest possible width of lines that aren't smooth.
     */
    virtual auto LineWidthRange() -> std::pair<float, float> = 0;

    /**
     * @brief Draws vertices in the order given by the bound index buffer.
     * @param type The shapes to draw.
     * @param count The number of indices.
     */
    virtual void DrawIndexed(PrimitiveType type, size_t count) = 0;

    /**
     * @brief Draws vertices in the order they're stored.
     */
    virtual void Draw(PrimitiveType type, uint32_t first, uint32_t count) = 0;
};

} // namespace Renderer
} // namespace libprojectM
