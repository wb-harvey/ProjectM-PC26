#include "Renderer/OpenGL/OpenGLGraphics.hpp"

#include "Renderer/OpenGL/OpenGL.h"
#include "Renderer/Shader.hpp"

#include <Logging.hpp>

#include <cstring>
#include <stdexcept>

// OpenGL ES might not define this constant in its headers, e.g. in the iOS and Emscripten SDKs.
#ifndef GL_STENCIL_INDEX
#define GL_STENCIL_INDEX 0x1901
#endif

namespace libprojectM {
namespace Renderer {

namespace {

struct PixelFormat {
    GLint internalFormat; //!< The format of the texture.
    GLenum format;        //!< The color channels of the data.
    GLenum type;          //!< The data type of each channel.
};

auto ToGL(ColorFormat format) -> PixelFormat
{
    switch (format)
    {
        case ColorFormat::R8:
            return {GL_RED, GL_RED, GL_UNSIGNED_BYTE};
        case ColorFormat::RG8:
            return {GL_RG, GL_RG, GL_UNSIGNED_BYTE};
        case ColorFormat::RGB8:
            return {GL_RGB, GL_RGB, GL_UNSIGNED_BYTE};
        case ColorFormat::None:
        default:
            // OpenGL reports an error, and the texture stays empty.
            return {0, 0, 0};
        case ColorFormat::RGBA8:
            return {GL_RGBA, GL_RGBA, GL_UNSIGNED_BYTE};
        case ColorFormat::BGRA8:
#ifndef USE_GLES
            return {GL_RGBA8, GL_BGRA, GL_UNSIGNED_BYTE};
#else
            // GLES only supports GL_RGB and GL_RGBA, so red and blue are swapped.
            return {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE};
#endif
        case ColorFormat::RGB10A2:
            return {GL_RGB10_A2, GL_RGBA, GL_UNSIGNED_INT_2_10_10_10_REV};
        case ColorFormat::R16F:
            return {GL_R16F, GL_RED, GL_FLOAT};
        case ColorFormat::RG16F:
            return {GL_RG16F, GL_RG, GL_FLOAT};
        case ColorFormat::RGBA16F:
            return {GL_RGBA16F, GL_RGBA, GL_FLOAT};
        case ColorFormat::RGBA32F:
            return {GL_RGBA32F, GL_RGBA, GL_FLOAT};
        case ColorFormat::Depth16:
            return {GL_DEPTH_COMPONENT16, GL_DEPTH_COMPONENT, GL_FLOAT};
        case ColorFormat::Stencil8:
            return {GL_STENCIL_INDEX8, GL_STENCIL_INDEX, GL_UNSIGNED_BYTE};
        case ColorFormat::Depth24Stencil8:
            return {GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8};
    }
}

auto ToGL(TextureType type) -> GLenum
{
    return type == TextureType::Texture3D ? GL_TEXTURE_3D : GL_TEXTURE_2D;
}

auto ToGL(TextureWrap wrap) -> GLint
{
    return wrap == TextureWrap::Repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE;
}

auto MinificationFilter(TextureFilter filter) -> GLint
{
    switch (filter)
    {
        case TextureFilter::Nearest:
            return GL_NEAREST;
        case TextureFilter::Linear:
        default:
            return GL_LINEAR;
        case TextureFilter::NearestMipmap:
            return GL_NEAREST_MIPMAP_NEAREST;
        case TextureFilter::LinearMipmap:
            return GL_LINEAR_MIPMAP_LINEAR;
    }
}

/// Mipmaps are only used to make a texture smaller.
auto MagnificationFilter(TextureFilter filter) -> GLint
{
    return filter == TextureFilter::Nearest || filter == TextureFilter::NearestMipmap ? GL_NEAREST : GL_LINEAR;
}

auto ToGL(BlendFunction function) -> GLenum
{
    switch (function)
    {
        case BlendFunction::Zero:
            return GL_ZERO;
        case BlendFunction::One:
        default:
            return GL_ONE;
        case BlendFunction::SourceColor:
            return GL_SRC_COLOR;
        case BlendFunction::OneMinusSourceColor:
            return GL_ONE_MINUS_SRC_COLOR;
        case BlendFunction::DestinationColor:
            return GL_DST_COLOR;
        case BlendFunction::OneMinusDestinationColor:
            return GL_ONE_MINUS_DST_COLOR;
        case BlendFunction::SourceAlpha:
            return GL_SRC_ALPHA;
        case BlendFunction::OneMinusSourceAlpha:
            return GL_ONE_MINUS_SRC_ALPHA;
        case BlendFunction::DestinationAlpha:
            return GL_DST_ALPHA;
        case BlendFunction::OneMinusDestinationAlpha:
            return GL_ONE_MINUS_DST_ALPHA;
        case BlendFunction::ConstantColor:
            return GL_CONSTANT_COLOR;
        case BlendFunction::OneMinusConstantColor:
            return GL_ONE_MINUS_CONSTANT_COLOR;
        case BlendFunction::ConstantAlpha:
            return GL_CONSTANT_ALPHA;
        case BlendFunction::OneMinusConstantAlpha:
            return GL_ONE_MINUS_CONSTANT_ALPHA;
        case BlendFunction::SourceAlphaSaturate:
            return GL_SRC_ALPHA_SATURATE;
    }
}

auto ToGL(PrimitiveType type) -> GLenum
{
    switch (type)
    {
        case PrimitiveType::Points:
            return GL_POINTS;
        case PrimitiveType::Lines:
        default:
            return GL_LINES;
        case PrimitiveType::LineLoop:
            return GL_LINE_LOOP;
        case PrimitiveType::LineStrip:
            return GL_LINE_STRIP;
        case PrimitiveType::Triangles:
            return GL_TRIANGLES;
        case PrimitiveType::TriangleStrip:
            return GL_TRIANGLE_STRIP;
        case PrimitiveType::TriangleFan:
            return GL_TRIANGLE_FAN;
    }
}

auto ToGL(BufferType type) -> GLenum
{
    return type == BufferType::Indices ? GL_ELEMENT_ARRAY_BUFFER : GL_ARRAY_BUFFER;
}

auto ToGL(VertexBufferUsage usage) -> GLenum
{
    switch (usage)
    {
        case VertexBufferUsage::StreamDraw:
        default:
            return GL_STREAM_DRAW;
        case VertexBufferUsage::StreamRead:
            return GL_STREAM_READ;
        case VertexBufferUsage::StreamCopy:
            return GL_STREAM_COPY;
        case VertexBufferUsage::StaticDraw:
            return GL_STATIC_DRAW;
        case VertexBufferUsage::StaticRead:
            return GL_STATIC_READ;
        case VertexBufferUsage::StaticCopy:
            return GL_STATIC_COPY;
        case VertexBufferUsage::DynamicDraw:
            return GL_DYNAMIC_DRAW;
        case VertexBufferUsage::DynamicRead:
            return GL_DYNAMIC_READ;
        case VertexBufferUsage::DynamicCopy:
            return GL_DYNAMIC_COPY;
    }
}

auto ToGL(FramebufferTarget target) -> GLenum
{
    switch (target)
    {
        case FramebufferTarget::Read:
            return GL_READ_FRAMEBUFFER;
        case FramebufferTarget::Draw:
            return GL_DRAW_FRAMEBUFFER;
        case FramebufferTarget::ReadAndDraw:
        default:
            return GL_FRAMEBUFFER;
    }
}

auto ToGL(AttachmentPoint point) -> GLenum
{
    switch (point)
    {
        case AttachmentPoint::Depth:
            return GL_DEPTH_ATTACHMENT;
        case AttachmentPoint::Stencil:
            return GL_STENCIL_ATTACHMENT;
        case AttachmentPoint::DepthStencil:
            return GL_DEPTH_STENCIL_ATTACHMENT;
        case AttachmentPoint::Color0:
        default:
            return GL_COLOR_ATTACHMENT0 + static_cast<GLenum>(point);
    }
}

/**
 * @brief Tells OpenGL that the rows of pixel data have no padding, until it goes out of scope.
 *
 * Pixel data passed to projectM is tightly packed, but the default unpack alignment is 4 bytes per row.
 * With 3-channel (or 1/2-channel) data and a width that isn't a multiple of 4, GL would expect padded rows,
 * skewing the image and reading past the end of the buffer.
 */
class TightlyPackedRows
{
public:
    TightlyPackedRows()
    {
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &m_previousAlignment);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    }

    ~TightlyPackedRows()
    {
        glPixelStorei(GL_UNPACK_ALIGNMENT, m_previousAlignment);
    }

    TightlyPackedRows(const TightlyPackedRows&) = delete;
    auto operator=(const TightlyPackedRows&) -> TightlyPackedRows& = delete;

private:
    GLint m_previousAlignment{4};
};

void UploadTexture(GLenum target, const PixelFormat& format, int width, int height, int depth, const void* data)
{
    if (target == GL_TEXTURE_3D)
    {
        glTexImage3D(target, 0, format.internalFormat, width, height, depth, 0, format.format, format.type, data);
    }
    else
    {
        glTexImage2D(target, 0, format.internalFormat, width, height, 0, format.format, format.type, data);
    }
}

/**
 * @brief Owns an OpenGL shader object and deletes it when going out of scope.
 *
 * Shader objects are only needed until the program is linked. Holding them in this class makes sure
 * they are deleted on every path, including when compiling or linking throws.
 */
class ShaderObject
{
public:
    /**
     * @brief Compiles a single shader.
     * @throws ShaderException Thrown if compilation of the shader failed.
     * @param source The shader source.
     * @param type The shader type, e.g. GL_VERTEX_SHADER.
     */
    ShaderObject(const std::string& source, GLenum type)
        : m_shader(glCreateShader(type))
    {
        try
        {
            Compile(source, type);
        }
        catch (...)
        {
            glDeleteShader(m_shader);
            throw;
        }
    }

    ~ShaderObject()
    {
        glDeleteShader(m_shader);
    }

    ShaderObject(const ShaderObject&) = delete;
    auto operator=(const ShaderObject&) -> ShaderObject& = delete;

    /**
     * @brief Returns the shader object's name.
     */
    auto Get() const -> GLuint
    {
        return m_shader;
    }

private:
    void Compile(const std::string& source, GLenum type) const
    {
        const auto* shaderSourceCStr = source.c_str();
        glShaderSource(m_shader, 1, &shaderSourceCStr, nullptr);
        glCompileShader(m_shader);

        GLint shaderCompiled{};
        glGetShaderiv(m_shader, GL_COMPILE_STATUS, &shaderCompiled);
        if (shaderCompiled == GL_TRUE)
        {
            return;
        }

        GLint infoLogLength{};
        glGetShaderiv(m_shader, GL_INFO_LOG_LENGTH, &infoLogLength);
        std::vector<char> message(infoLogLength + 1);
        glGetShaderInfoLog(m_shader, infoLogLength, nullptr, message.data());

        std::string compileError = "[Shader] Error compiling " + std::string(type == GL_VERTEX_SHADER ? "vertex" : "fragment") + " shader: " + std::string(message.data());
        LOG_ERROR(compileError);
        LOG_DEBUG("[Shader] Failed source: " + source);
        throw ShaderException(compileError);
    }

    GLuint m_shader{}; //!< The owned shader object.
};

struct GlslVersion {
    int major{}; //!< Major OpenGL shading language version
    int minor{}; //!< Minor OpenGL shading language version
};

/**
 * @brief Parses the shading language version string returned from OpenGL.
 * If this function does not return a good version (e.g. "major" not >0), then OpenGL is probably
 * not properly initialized or the context not made current.
 * @return The parsed version, or {0,0} if the version could not be parsed.
 */
auto GetShaderLanguageVersion() -> GlslVersion
{
    const char* shaderLanguageVersion = reinterpret_cast<const char*>(glGetString(GL_SHADING_LANGUAGE_VERSION));

    if (shaderLanguageVersion == nullptr)
    {
        return {};
    }

    std::string shaderLanguageVersionString(shaderLanguageVersion);

    // Some OpenGL implementations add non-standard-conforming text in front, e.g. WebGL, which returns "OpenGL ES GLSL ES 3.00 ..."
    // Find the first digit and start there.
    auto firstDigit = shaderLanguageVersionString.find_first_of("0123456789");
    if (firstDigit != std::string::npos && firstDigit != 0)
    {
        shaderLanguageVersionString = shaderLanguageVersionString.substr(firstDigit);
    }

    // Cut off the vendor-specific information, if any
    auto spacePos = shaderLanguageVersionString.find(' ');
    if (spacePos != std::string::npos)
    {
        shaderLanguageVersionString.resize(spacePos);
    }

    auto dotPos = shaderLanguageVersionString.find('.');
    if (dotPos == std::string::npos)
    {
        return {};
    }

    int versionMajor = std::stoi(shaderLanguageVersionString.substr(0, dotPos));
    int versionMinor = std::stoi(shaderLanguageVersionString.substr(dotPos + 1));

    return {versionMajor, versionMinor};
}

} // namespace

auto OpenGLGraphics::Language() const -> ShaderLanguage
{
    return ShaderLanguage::GLSL;
}

void OpenGLGraphics::CheckRequirements()
{
    auto const glslVersion = GetShaderLanguageVersion();

    if (glslVersion.major == 0)
    {
        std::string error = "Could not retrieve OpenGL shader language version. Is OpenGL available and the context initialized?";
        LOG_FATAL(error);
        throw std::runtime_error(error);
    }
#ifdef USE_GLES
    if (glslVersion.major < 3)
    {
        std::string error = "OpenGL ES shading language version 3.00 or higher is required, but the current context only provides version " + std::to_string(glslVersion.major) + "." + std::to_string(glslVersion.minor) + ".";
        LOG_FATAL(error);
        throw std::runtime_error(error);
    }
#else
    if (glslVersion.major < 3 || (glslVersion.major == 3 && glslVersion.minor < 30))
    {
        std::string error = "OpenGL shading language version 3.30 or higher is required, but the current context only provides version " + std::to_string(glslVersion.major) + "." + std::to_string(glslVersion.minor) + ".";
        LOG_FATAL(error);
        throw std::runtime_error(error);
    }
#endif
}

auto OpenGLGraphics::MaximumTextureSize() -> int
{
    GLint maximum{0};
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maximum);
    return maximum;
}

auto OpenGLGraphics::CanRenderToHalfFloat() -> bool
{
    // Always possible in OpenGL 3.3 and OpenGL ES 3.2. OpenGL ES 3.0 and 3.1 can only render to them with
    // the EXT_color_buffer_float or EXT_color_buffer_half_float extension.
#ifdef USE_GLES
    if (GLAD_GL_ES_VERSION_3_2)
    {
        return true;
    }

    GLint extensionCount{};
    glGetIntegerv(GL_NUM_EXTENSIONS, &extensionCount);
    for (GLint index = 0; index < extensionCount; index++)
    {
        const auto* extension = reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS, static_cast<GLuint>(index)));
        if (extension != nullptr &&
            (std::strcmp(extension, "GL_EXT_color_buffer_float") == 0 ||
             std::strcmp(extension, "GL_EXT_color_buffer_half_float") == 0))
        {
            return true;
        }
    }

    return false;
#else
    return true;
#endif
}

auto OpenGLGraphics::CreateTexture() -> uint32_t
{
    GLuint texture{};
    glGenTextures(1, &texture);
    return texture;
}

void OpenGLGraphics::DeleteTexture(uint32_t texture)
{
    glDeleteTextures(1, &texture);
}

void OpenGLGraphics::BindTexture(int unit, TextureType type, uint32_t texture)
{
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(ToGL(type), texture);
}

void OpenGLGraphics::SetTextureImage(uint32_t texture, TextureType type, ColorFormat format,
                                     int width, int height, int depth, const void* data)
{
    auto const target = ToGL(type);

    if (data != nullptr)
    {
        TightlyPackedRows const tightlyPackedRows;
        glBindTexture(target, texture);
        UploadTexture(target, ToGL(format), width, height, depth, data);
    }
    else
    {
        glBindTexture(target, texture);
        UploadTexture(target, ToGL(format), width, height, depth, nullptr);
    }
    glBindTexture(target, 0);
}

void OpenGLGraphics::UpdateTextureImage(uint32_t texture, ColorFormat format,
                                        int x, int y, int width, int height, const void* data)
{
    auto const pixelFormat = ToGL(format);

    TightlyPackedRows const tightlyPackedRows;
    BindTexture(0, TextureType::Texture2D, texture);
    glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, width, height, pixelFormat.format, pixelFormat.type, data);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void OpenGLGraphics::GenerateMipmaps(uint32_t texture, TextureType type)
{
    BindTexture(0, type, texture);
    glGenerateMipmap(ToGL(type));
    glBindTexture(ToGL(type), 0);
}

void OpenGLGraphics::DisableMipmaps(uint32_t texture, TextureType type)
{
    BindTexture(0, type, texture);
    glTexParameteri(ToGL(type), GL_TEXTURE_MAX_LEVEL, 0);
    glBindTexture(ToGL(type), 0);
}

void OpenGLGraphics::SetTextureSampling(uint32_t texture, TextureType type, TextureWrap wrap, TextureFilter filter)
{
    auto const target = ToGL(type);

    glBindTexture(target, texture);
    glTexParameteri(target, GL_TEXTURE_WRAP_S, ToGL(wrap));
    glTexParameteri(target, GL_TEXTURE_WRAP_T, ToGL(wrap));
    glTexParameteri(target, GL_TEXTURE_MIN_FILTER, MinificationFilter(filter));
    glTexParameteri(target, GL_TEXTURE_MAG_FILTER, MagnificationFilter(filter));
    glBindTexture(target, 0);
}

auto OpenGLGraphics::CreateSampler(TextureWrap wrap, TextureFilter filter) -> uint32_t
{
    GLuint sampler{};
    glGenSamplers(1, &sampler);
    SetSamplerFilter(sampler, filter);
    SetSamplerWrap(sampler, wrap);
    return sampler;
}

void OpenGLGraphics::DeleteSampler(uint32_t sampler)
{
    glDeleteSamplers(1, &sampler);
}

void OpenGLGraphics::SetSamplerWrap(uint32_t sampler, TextureWrap wrap)
{
    glSamplerParameteri(sampler, GL_TEXTURE_WRAP_S, ToGL(wrap));
    glSamplerParameteri(sampler, GL_TEXTURE_WRAP_T, ToGL(wrap));
}

void OpenGLGraphics::SetSamplerFilter(uint32_t sampler, TextureFilter filter)
{
    glSamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, MinificationFilter(filter));
    glSamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, MagnificationFilter(filter));
}

void OpenGLGraphics::BindSampler(int unit, uint32_t sampler)
{
    glBindSampler(static_cast<GLuint>(unit), sampler);
}

void OpenGLGraphics::CreateFramebuffers(int count, uint32_t* framebuffers)
{
    glGenFramebuffers(count, framebuffers);
}

void OpenGLGraphics::DeleteFramebuffers(int count, const uint32_t* framebuffers)
{
    glDeleteFramebuffers(count, framebuffers);
}

void OpenGLGraphics::BindFramebuffer(FramebufferTarget target, uint32_t framebuffer)
{
    glBindFramebuffer(ToGL(target), framebuffer);
}

auto OpenGLGraphics::BoundFramebuffer(FramebufferTarget target) -> uint32_t
{
    GLint framebuffer{};
    glGetIntegerv(target == FramebufferTarget::Read ? GL_READ_FRAMEBUFFER_BINDING : GL_DRAW_FRAMEBUFFER_BINDING, &framebuffer);
    return static_cast<uint32_t>(framebuffer);
}

void OpenGLGraphics::AttachTexture(AttachmentPoint point, uint32_t texture)
{
    glFramebufferTexture2D(GL_FRAMEBUFFER, ToGL(point), GL_TEXTURE_2D, texture, 0);
}

void OpenGLGraphics::SetDrawBuffers(const std::vector<AttachmentPoint>& buffers)
{
    std::vector<GLenum> glBuffers;
    glBuffers.reserve(buffers.size());
    for (auto const point : buffers)
    {
        glBuffers.push_back(ToGL(point));
    }
    glDrawBuffers(static_cast<GLsizei>(glBuffers.size()), glBuffers.data());
}

void OpenGLGraphics::MaskDrawBuffer(int bufferIndex, bool masked)
{
    // Invert the flag, as "true" means the color channel *will* be written.
    auto glMasked = static_cast<GLboolean>(!masked);
#ifdef USE_GLES
    static_cast<void>(bufferIndex);
    glColorMask(glMasked, glMasked, glMasked, glMasked);
#else
    glColorMaski(static_cast<GLuint>(bufferIndex), glMasked, glMasked, glMasked, glMasked);
#endif
}

void OpenGLGraphics::Clear(float red, float green, float blue, float alpha)
{
    // The application might rely on its own color.
    GLfloat previousColor[4];
    glGetFloatv(GL_COLOR_CLEAR_VALUE, previousColor);
    glClearColor(red, green, blue, alpha);
    glClear(GL_COLOR_BUFFER_BIT);
    glClearColor(previousColor[0], previousColor[1], previousColor[2], previousColor[3]);
}

void OpenGLGraphics::BindOutputFramebuffer(uint32_t framebuffer)
{
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);

#ifdef USE_GLES
    // On WebGL2 / Chrome ANGLE, the default framebuffer's draw buffer must
    // be explicitly set to GL_BACK after preset rendering, which may leave
    // per-FBO draw buffer state that leaks into FBO 0 on some drivers.
    if (framebuffer == 0)
    {
        GLenum backBuf = GL_BACK;
        glDrawBuffers(1, &backBuf);
    }
#endif
}

auto OpenGLGraphics::FramebufferColorBits(uint32_t framebuffer) -> int
{
    auto const previousFramebuffer = BoundFramebuffer(FramebufferTarget::Draw);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);

    // The default framebuffer's color buffer has a different name in OpenGL and OpenGL ES.
#ifdef USE_GLES
    const GLenum defaultColorBuffer = GL_BACK;
#else
    const GLenum defaultColorBuffer = GL_BACK_LEFT;
#endif
    const GLenum attachment = framebuffer == 0 ? defaultColorBuffer : GL_COLOR_ATTACHMENT0;

    // The size can only be queried if there is a color buffer.
    GLint objectType{GL_NONE};
    GLint redBits{};
    glGetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, attachment, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &objectType);
    if (objectType != GL_NONE)
    {
        glGetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, attachment, GL_FRAMEBUFFER_ATTACHMENT_RED_SIZE, &redBits);
    }

    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, previousFramebuffer);

    return redBits > 8 ? redBits : 8;
}

auto OpenGLGraphics::CreateProgram() -> uint32_t
{
    return glCreateProgram();
}

void OpenGLGraphics::DeleteProgram(uint32_t program)
{
    glDeleteProgram(program);
}

void OpenGLGraphics::CompileProgram(uint32_t program, const std::string& vertexShaderSource, const std::string& fragmentShaderSource)
{
    // The shader objects are deleted when leaving this function, also if the fragment shader
    // fails to compile or linking fails, as they are no longer needed after linking.
    const ShaderObject vertexShader(vertexShaderSource, GL_VERTEX_SHADER);
    const ShaderObject fragmentShader(fragmentShaderSource, GL_FRAGMENT_SHADER);

    glAttachShader(program, vertexShader.Get());
    glAttachShader(program, fragmentShader.Get());

    glLinkProgram(program);

    glDetachShader(program, vertexShader.Get());
    glDetachShader(program, fragmentShader.Get());

    GLint programLinked;
    glGetProgramiv(program, GL_LINK_STATUS, &programLinked);
    if (programLinked == GL_TRUE)
    {
        return;
    }

    GLint infoLogLength{};
    glGetProgramiv(program, GL_INFO_LOG_LENGTH, &infoLogLength);
    std::vector<char> message(infoLogLength + 1);
    glGetProgramInfoLog(program, infoLogLength, nullptr, message.data());

    std::string linkError = "[Shader] Error linking compiled shader program: " + std::string(message.data());
    LOG_ERROR(linkError);
    LOG_DEBUG("[Shader] Vertex shader source: " + vertexShaderSource);
    LOG_DEBUG("[Shader] Fragment shader source: " + fragmentShaderSource);
    throw ShaderException(linkError);
}

auto OpenGLGraphics::ValidateProgram(uint32_t program, std::string& validationMessage) -> bool
{
    GLint result{GL_FALSE};
    GLint infoLogLength{};

    glValidateProgram(program);

    glGetProgramiv(program, GL_VALIDATE_STATUS, &result);
    glGetProgramiv(program, GL_INFO_LOG_LENGTH, &infoLogLength);
    if (infoLogLength > 0)
    {
        std::vector<char> validationErrorMessage(infoLogLength + 1);
        glGetProgramInfoLog(program, infoLogLength, nullptr, validationErrorMessage.data());
        validationMessage = std::string(validationErrorMessage.data());
    }

    return result != GL_FALSE;
}

void OpenGLGraphics::UseProgram(uint32_t program)
{
    glUseProgram(program);
}

void OpenGLGraphics::SetUniform(uint32_t program, const char* name, UniformType type, const void* values)
{
    auto const location = glGetUniformLocation(program, name);
    if (location < 0)
    {
        return;
    }

    auto const* const floats = static_cast<const GLfloat*>(values);
    auto const* const integers = static_cast<const GLint*>(values);
    switch (type)
    {
        case UniformType::Float:
            glUniform1fv(location, 1, floats);
            break;
        case UniformType::Float2:
            glUniform2fv(location, 1, floats);
            break;
        case UniformType::Float3:
            glUniform3fv(location, 1, floats);
            break;
        case UniformType::Float4:
            glUniform4fv(location, 1, floats);
            break;
        case UniformType::Int:
            glUniform1iv(location, 1, integers);
            break;
        case UniformType::Int2:
            glUniform2iv(location, 1, integers);
            break;
        case UniformType::Int3:
            glUniform3iv(location, 1, integers);
            break;
        case UniformType::Int4:
            glUniform4iv(location, 1, integers);
            break;
        case UniformType::Mat3x4:
            glUniformMatrix3x4fv(location, 1, GL_FALSE, floats);
            break;
        case UniformType::Mat4x4:
            glUniformMatrix4fv(location, 1, GL_FALSE, floats);
            break;
    }
}

auto OpenGLGraphics::CreateBuffer() -> uint32_t
{
    GLuint buffer{};
    glGenBuffers(1, &buffer);
    return buffer;
}

void OpenGLGraphics::DeleteBuffer(uint32_t buffer)
{
    glDeleteBuffers(1, &buffer);
}

void OpenGLGraphics::BindBuffer(BufferType type, uint32_t buffer)
{
    glBindBuffer(ToGL(type), buffer);
}

void OpenGLGraphics::SetBufferData(BufferType type, size_t size, const void* data, VertexBufferUsage usage)
{
    glBufferData(ToGL(type), static_cast<GLsizeiptr>(size), data, ToGL(usage));
}

void OpenGLGraphics::UpdateBufferData(BufferType type, size_t size, const void* data)
{
    glBufferSubData(ToGL(type), 0, static_cast<GLsizeiptr>(size), data);
}

auto OpenGLGraphics::CreateVertexArray() -> uint32_t
{
    GLuint vertexArray{};
    glGenVertexArrays(1, &vertexArray);
    return vertexArray;
}

void OpenGLGraphics::DeleteVertexArray(uint32_t vertexArray)
{
    glDeleteVertexArrays(1, &vertexArray);
}

void OpenGLGraphics::BindVertexArray(uint32_t vertexArray)
{
    glBindVertexArray(vertexArray);
}

void OpenGLGraphics::SetVertexAttribute(uint32_t index, int components, size_t stride)
{
    glVertexAttribPointer(index, components, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(stride), nullptr);
}

void OpenGLGraphics::EnableVertexAttribute(uint32_t index, bool enable)
{
    if (enable)
    {
        glEnableVertexAttribArray(index);
    }
    else
    {
        glDisableVertexAttribArray(index);
    }
}

void OpenGLGraphics::SetVertexAttributeValue(uint32_t index, float x, float y, float z, float w)
{
    glVertexAttrib4f(index, x, y, z, w);
}

void OpenGLGraphics::SetViewport(int x, int y, int width, int height)
{
    glViewport(x, y, width, height);
}

void OpenGLGraphics::SetBlending(bool enable)
{
    if (enable)
    {
        glEnable(GL_BLEND);
    }
    else
    {
        glDisable(GL_BLEND);
    }
}

void OpenGLGraphics::SetBlendFunction(BlendFunction source, BlendFunction destination)
{
    glBlendFunc(ToGL(source), ToGL(destination));
}

void OpenGLGraphics::SetBlendFunction(BlendFunction source, BlendFunction destination,
                                      BlendFunction sourceAlpha, BlendFunction destinationAlpha)
{
    glBlendFuncSeparate(ToGL(source), ToGL(destination), ToGL(sourceAlpha), ToGL(destinationAlpha));
}

void OpenGLGraphics::SetLineSmoothing(bool enable)
{
#ifndef USE_GLES
    if (enable)
    {
        glEnable(GL_LINE_SMOOTH);
    }
    else
    {
        glDisable(GL_LINE_SMOOTH);
    }
#else
    static_cast<void>(enable);
#endif
}

void OpenGLGraphics::SetLineWidth(float width)
{
    glLineWidth(width);
}

void OpenGLGraphics::SetPointSize(int size)
{
#ifdef USE_GLES
    // Always set by the vertex shader.
    static_cast<void>(size);
#else
    // Desktop OpenGL ignores the size of the vertex shader, unless the application has enabled GL_PROGRAM_POINT_SIZE.
    glPointSize(static_cast<GLfloat>(size));
#endif
}

auto OpenGLGraphics::LineWidthRange() -> std::pair<float, float>
{
    GLfloat range[2] = {1.0f, 1.0f};
    glGetFloatv(GL_ALIASED_LINE_WIDTH_RANGE, range);
    return {range[0], range[1]};
}

void OpenGLGraphics::DrawIndexed(PrimitiveType type, size_t count)
{
    glDrawElements(ToGL(type), static_cast<GLsizei>(count), GL_UNSIGNED_INT, nullptr);
}

void OpenGLGraphics::Draw(PrimitiveType type, uint32_t first, uint32_t count)
{
    glDrawArrays(ToGL(type), static_cast<GLint>(first), static_cast<GLsizei>(count));
}

} // namespace Renderer
} // namespace libprojectM
