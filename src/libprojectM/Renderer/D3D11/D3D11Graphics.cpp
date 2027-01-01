#include "Renderer/D3D11/D3D11Graphics.hpp"

#include "Renderer/Shader.hpp"

#include <Logging.hpp>

#include <DirectXPackedVector.h>
#include <d3d11shader.h>
#include <d3dcompiler.h>

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace libprojectM {
namespace Renderer {

namespace {

using Microsoft::WRL::ComPtr;

/// Added in front of all vertex shaders. Images are upside down, and depth starts at 0 instead of -1.
constexpr char vertexShaderHeader[] = R"(
float4 ClipPosition(float4 position)
{
    return float4(position.x, -position.y, (position.z + position.w) * 0.5, position.w);
}
#line 1
)";

/// Draws a triangle that covers the whole image.
constexpr char outputVertexShader[] = R"(
float4 main(uint vertex : SV_VertexID) : SV_Position
{
    return float4(vertex == 1 ? 3.0 : -1.0, vertex == 2 ? 3.0 : -1.0, 0.0, 1.0);
}
)";

constexpr char outputPixelShader[] = R"(
Texture2D image : register(t0);

float4 main(float4 position : SV_Position) : SV_Target
{
    uint width, height;
    image.GetDimensions(width, height);
    float4 color = image.Load(int3(position.x, height - 1 - uint(position.y), 0));
#ifdef CONVERT_FROM_SRGB
    color.rgb = color.rgb <= 0.04045 ? color.rgb / 12.92 : pow(abs(color.rgb + 0.055) / 1.055, 2.4);
#endif
    return color;
}
)";

/**
 * @brief The functions of the shader compiler, which is part of Windows since version 8.1.
 *
 * Loaded when needed, so projectM can still be used with OpenGL if it's missing.
 */
class ShaderCompiler
{
public:
    static auto Get() -> const ShaderCompiler&
    {
        static ShaderCompiler const compiler;
        return compiler;
    }

    auto Available() const -> bool
    {
        return Compile != nullptr && Reflect != nullptr;
    }

    decltype(&D3DCompile) Compile{};
    decltype(&D3DReflect) Reflect{};
    std::string version; //!< Different for each version of the compiler.

private:
    ShaderCompiler()
    {
        // Stays loaded, like the graphics driver.
        auto* const library = LoadLibraryExW(L"d3dcompiler_47.dll", nullptr,
                                             LOAD_LIBRARY_SEARCH_SYSTEM32 | LOAD_LIBRARY_SEARCH_APPLICATION_DIR);
        if (library != nullptr)
        {
            Compile = reinterpret_cast<decltype(&D3DCompile)>(GetProcAddress(library, "D3DCompile"));
            Reflect = reinterpret_cast<decltype(&D3DReflect)>(GetProcAddress(library, "D3DReflect"));

            auto const* const base = reinterpret_cast<const uint8_t*>(library);
            auto const* const header = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
            version = std::to_string(header->FileHeader.TimeDateStamp) + "-" + std::to_string(header->OptionalHeader.CheckSum);
        }
    }
};

/**
 * @brief Logs an error if a Direct3D call failed.
 * @return true if it succeeded.
 */
auto Succeeded(HRESULT result, const char* action) -> bool
{
    if (SUCCEEDED(result))
    {
        return true;
    }

    char code[11];
    snprintf(code, sizeof(code), "0x%08lx", static_cast<unsigned long>(result));
    LOG_ERROR(std::string("[D3D11Graphics] Could not ") + action + ", error " + code + ".");
    return false;
}

auto ToD3D(ColorFormat format) -> DXGI_FORMAT
{
    switch (format)
    {
        case ColorFormat::None:
        default:
            return DXGI_FORMAT_UNKNOWN;
        case ColorFormat::R8:
            return DXGI_FORMAT_R8_UNORM;
        case ColorFormat::RG8:
            return DXGI_FORMAT_R8G8_UNORM;
        case ColorFormat::RGB8: // There is no format with 24 bits. The alpha channel always stays 1.
        case ColorFormat::RGBA8:
        case ColorFormat::BGRA8:
            return DXGI_FORMAT_R8G8B8A8_UNORM;
        case ColorFormat::RGB10A2:
            return DXGI_FORMAT_R10G10B10A2_UNORM;
        case ColorFormat::R16F:
            return DXGI_FORMAT_R16_FLOAT;
        case ColorFormat::RG16F:
            return DXGI_FORMAT_R16G16_FLOAT;
        case ColorFormat::RGBA16F:
            return DXGI_FORMAT_R16G16B16A16_FLOAT;
        case ColorFormat::RGBA32F:
            return DXGI_FORMAT_R32G32B32A32_FLOAT;
        case ColorFormat::Depth16:
            return DXGI_FORMAT_D16_UNORM;
        case ColorFormat::Stencil8:
        case ColorFormat::Depth24Stencil8:
            return DXGI_FORMAT_D24_UNORM_S8_UINT;
    }
}

auto IsSrgbFormat(DXGI_FORMAT format) -> bool
{
    return format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB ||
           format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB ||
           format == DXGI_FORMAT_B8G8R8X8_UNORM_SRGB;
}

/**
 * @brief Returns whether colors from 0 to 1 can be written to images with this format.
 */
auto IsColorFormat(DXGI_FORMAT format) -> bool
{
    switch (format)
    {
        case DXGI_FORMAT_UNKNOWN:
        case DXGI_FORMAT_R32G32B32A32_UINT:
        case DXGI_FORMAT_R32G32B32A32_SINT:
        case DXGI_FORMAT_R32G32B32_UINT:
        case DXGI_FORMAT_R32G32B32_SINT:
        case DXGI_FORMAT_R16G16B16A16_UINT:
        case DXGI_FORMAT_R16G16B16A16_SINT:
        case DXGI_FORMAT_R32G32_UINT:
        case DXGI_FORMAT_R32G32_SINT:
        case DXGI_FORMAT_R10G10B10A2_UINT:
        case DXGI_FORMAT_R8G8B8A8_UINT:
        case DXGI_FORMAT_R8G8B8A8_SINT:
        case DXGI_FORMAT_R16G16_UINT:
        case DXGI_FORMAT_R16G16_SINT:
        case DXGI_FORMAT_R32_UINT:
        case DXGI_FORMAT_R32_SINT:
        case DXGI_FORMAT_R8G8_UINT:
        case DXGI_FORMAT_R8G8_SINT:
        case DXGI_FORMAT_R16_UINT:
        case DXGI_FORMAT_R16_SINT:
        case DXGI_FORMAT_R8_UINT:
        case DXGI_FORMAT_R8_SINT:
        case DXGI_FORMAT_R10G10B10_XR_BIAS_A2_UNORM: // Black isn't 0.
            return false;
        default:
            return true;
    }
}

auto IsDepthFormat(ColorFormat format) -> bool
{
    return format == ColorFormat::Depth16 || format == ColorFormat::Stencil8 || format == ColorFormat::Depth24Stencil8;
}

/**
 * @brief Returns the bytes per pixel of the stored images.
 */
auto PixelSize(ColorFormat format) -> size_t
{
    switch (format)
    {
        case ColorFormat::R8:
            return 1;
        case ColorFormat::RG8:
        case ColorFormat::R16F:
            return 2;
        case ColorFormat::RGBA16F:
            return 8;
        case ColorFormat::RGBA32F:
            return 16;
        default:
            return 4;
    }
}

/**
 * @brief Converts pixels to the format they're stored in.
 * @param format The format of the texture.
 * @param pixelCount The number of pixels.
 * @param data The pixels.
 * @param converted Receives the converted pixels if they're stored differently.
 * @return The pixels to store.
 */
auto ConvertPixels(ColorFormat format, size_t pixelCount, const void* data, std::vector<uint8_t>& converted) -> const void*
{
    auto const* source = static_cast<const uint8_t*>(data);

    switch (format)
    {
        case ColorFormat::RGB8:
            converted.resize(pixelCount * 4);
            for (size_t index = 0; index < pixelCount; index++)
            {
                converted[index * 4] = source[index * 3];
                converted[index * 4 + 1] = source[index * 3 + 1];
                converted[index * 4 + 2] = source[index * 3 + 2];
                converted[index * 4 + 3] = 255;
            }
            return converted.data();

        case ColorFormat::BGRA8:
            converted.resize(pixelCount * 4);
            for (size_t index = 0; index < pixelCount; index++)
            {
                converted[index * 4] = source[index * 4 + 2];
                converted[index * 4 + 1] = source[index * 4 + 1];
                converted[index * 4 + 2] = source[index * 4];
                converted[index * 4 + 3] = source[index * 4 + 3];
            }
            return converted.data();

        case ColorFormat::R16F:
        case ColorFormat::RG16F:
        case ColorFormat::RGBA16F: {
            using DirectX::PackedVector::HALF;
            converted.resize(pixelCount * PixelSize(format));
            DirectX::PackedVector::XMConvertFloatToHalfStream(reinterpret_cast<HALF*>(converted.data()), sizeof(HALF),
                                                              static_cast<const float*>(data), sizeof(float),
                                                              converted.size() / sizeof(HALF));
            return converted.data();
        }

        default:
            return data;
    }
}

auto ToD3D(BlendFunction function) -> D3D11_BLEND
{
    switch (function)
    {
        case BlendFunction::Zero:
            return D3D11_BLEND_ZERO;
        case BlendFunction::One:
        default:
            return D3D11_BLEND_ONE;
        case BlendFunction::SourceColor:
            return D3D11_BLEND_SRC_COLOR;
        case BlendFunction::OneMinusSourceColor:
            return D3D11_BLEND_INV_SRC_COLOR;
        case BlendFunction::DestinationColor:
            return D3D11_BLEND_DEST_COLOR;
        case BlendFunction::OneMinusDestinationColor:
            return D3D11_BLEND_INV_DEST_COLOR;
        case BlendFunction::SourceAlpha:
            return D3D11_BLEND_SRC_ALPHA;
        case BlendFunction::OneMinusSourceAlpha:
            return D3D11_BLEND_INV_SRC_ALPHA;
        case BlendFunction::DestinationAlpha:
            return D3D11_BLEND_DEST_ALPHA;
        case BlendFunction::OneMinusDestinationAlpha:
            return D3D11_BLEND_INV_DEST_ALPHA;
        case BlendFunction::ConstantColor:
        case BlendFunction::ConstantAlpha:
            // The constant is always 0, there is no function to change it.
            return D3D11_BLEND_BLEND_FACTOR;
        case BlendFunction::OneMinusConstantColor:
        case BlendFunction::OneMinusConstantAlpha:
            return D3D11_BLEND_INV_BLEND_FACTOR;
        case BlendFunction::SourceAlphaSaturate:
            return D3D11_BLEND_SRC_ALPHA_SAT;
        case BlendFunction::Source1Color:
            return D3D11_BLEND_SRC1_COLOR;
        case BlendFunction::OneMinusSource1Color:
            return D3D11_BLEND_INV_SRC1_COLOR;
        case BlendFunction::Source1Alpha:
            return D3D11_BLEND_SRC1_ALPHA;
        case BlendFunction::OneMinusSource1Alpha:
            return D3D11_BLEND_INV_SRC1_ALPHA;
    }
}

/**
 * @brief Returns the blend function to use for the alpha channel, which can't use those for colors.
 */
auto AlphaFunction(BlendFunction function) -> BlendFunction
{
    switch (function)
    {
        case BlendFunction::SourceColor:
            return BlendFunction::SourceAlpha;
        case BlendFunction::OneMinusSourceColor:
            return BlendFunction::OneMinusSourceAlpha;
        case BlendFunction::DestinationColor:
            return BlendFunction::DestinationAlpha;
        case BlendFunction::OneMinusDestinationColor:
            return BlendFunction::OneMinusDestinationAlpha;
        case BlendFunction::SourceAlphaSaturate:
            return BlendFunction::One;
        case BlendFunction::Source1Color:
            return BlendFunction::Source1Alpha;
        case BlendFunction::OneMinusSource1Color:
            return BlendFunction::OneMinusSource1Alpha;
        default:
            return function;
    }
}

/**
 * @brief Returns the number of bytes of a uniform value.
 */
auto UniformSize(UniformType type) -> size_t
{
    switch (type)
    {
        case UniformType::Float:
        case UniformType::Int:
        default:
            return 4;
        case UniformType::Float2:
        case UniformType::Int2:
            return 8;
        case UniformType::Float3:
        case UniformType::Int3:
            return 12;
        case UniformType::Float4:
        case UniformType::Int4:
            return 16;
        case UniformType::Mat3x4:
            return 48;
        case UniformType::Mat4x4:
            return 64;
    }
}

auto IsIntegerType(UniformType type) -> bool
{
    return type == UniformType::Int || type == UniformType::Int2 || type == UniformType::Int3 || type == UniformType::Int4;
}

/**
 * @brief Compiles a shader, unless this was already done before.
 * @throws ShaderException Thrown if it contains errors.
 */
auto CompileShader(const std::string& source, bool isVertexShader) -> CompiledShaders::Code
{
    auto const& compiler = ShaderCompiler::Get();
    if (!compiler.Available())
    {
        throw ShaderException("[Shader] The shader compiler d3dcompiler_47.dll is not available.");
    }

    // With strict math, the compiler doesn't assume that there are no infinite or invalid numbers.
    constexpr UINT flags{D3DCOMPILE_IEEE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3};
    auto const* const target = isVertexShader ? "vs_5_0" : "ps_5_0";

    auto& compiledShaders = CompiledShaders::Shared();
    CompiledShaders::Key const key(std::string(target) + " " + std::to_string(flags) + " " + compiler.version, source);
    if (auto compiledShader = compiledShaders.Get(key))
    {
        return compiledShader;
    }

    ComPtr<ID3DBlob> code;
    ComPtr<ID3DBlob> messages;
    auto const compile = [&](UINT compileFlags) {
        return compiler.Compile(source.data(), source.size(), nullptr, nullptr, nullptr, "main",
                                target, compileFlags, 0, code.ReleaseAndGetAddressOf(), messages.ReleaseAndGetAddressOf());
    };
    auto result = compile(flags);
    if (FAILED(result) && messages &&
        std::strstr(static_cast<const char*>(messages->GetBufferPointer()), "error X4029") != nullptr)
    {
        // "Infinite loop detected": the compiler also reports this for loops which end by setting a variable in a branch. It
        // accepts them if it doesn't replace branches with calculations.
        result = compile(flags | D3DCOMPILE_PREFER_FLOW_CONTROL);
    }
    if (SUCCEEDED(result))
    {
        auto const* const bytes = static_cast<const uint8_t*>(code->GetBufferPointer());
        auto compiledShader = std::make_shared<const std::vector<uint8_t>>(bytes, bytes + code->GetBufferSize());
        compiledShaders.Insert(key, compiledShader);
        return compiledShader;
    }

    std::string compileError = std::string("[Shader] Error compiling ") + (isVertexShader ? "vertex" : "fragment") + " shader: ";
    if (messages)
    {
        compileError += static_cast<const char*>(messages->GetBufferPointer());
    }
    LOG_ERROR(compileError);
    LOG_DEBUG("[Shader] Failed source: " + source);
    throw ShaderException(compileError);
}

/**
 * @brief Returns the object with the given ID, or nullptr if it doesn't exist.
 */
template<class T>
auto Find(std::unordered_map<uint32_t, T>& objects, uint32_t id) -> T*
{
    auto const object = objects.find(id);
    return object == objects.end() ? nullptr : &object->second;
}

} // namespace

D3D11Graphics::D3D11Graphics(ID3D11Device* device)
    : m_device(device)
{
    if (m_device == nullptr)
    {
        throw std::runtime_error("No Direct3D 11 device was given.");
    }

    m_device->GetImmediateContext(&m_context);

    // These always exist, even if nothing is bound.
    m_framebuffers[0] = {};
    m_vertexArrays[0] = {};

    for (auto& value : m_attributeValues)
    {
        value = {{0.0f, 0.0f, 0.0f, 1.0f}};
    }
}

auto D3D11Graphics::Language() const -> ShaderLanguage
{
    return ShaderLanguage::HLSL;
}

void D3D11Graphics::CheckRequirements()
{
    std::string error;

    if (m_device->GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0)
    {
        error = "Direct3D feature level 11.0 or higher is required.";
    }
    else if (!ShaderCompiler::Get().Available())
    {
        error = "The shader compiler d3dcompiler_47.dll could not be loaded.";
    }

    if (!error.empty())
    {
        LOG_FATAL(error);
        throw std::runtime_error(error);
    }
}

auto D3D11Graphics::IsLost() -> bool
{
    return FAILED(m_device->GetDeviceRemovedReason());
}

auto D3D11Graphics::MaximumTextureSize() -> int
{
    return D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION;
}

auto D3D11Graphics::CanRenderToHalfFloat() -> bool
{
    return true;
}

// Output

auto D3D11Graphics::SetOutput(ID3D11RenderTargetView* target) -> bool
{
    // The application might have changed the render targets since the last frame.
    UnbindTargets();

    m_outputTarget = target;
    if (target == nullptr)
    {
        m_output = {};
        return true;
    }

    ComPtr<ID3D11Device> device;
    target->GetDevice(&device);
    if (device != m_device)
    {
        LOG_ERROR("[D3D11Graphics] The render target belongs to another device.");
        m_outputTarget.Reset();
        return false;
    }

    ComPtr<ID3D11Resource> resource;
    ComPtr<ID3D11Texture2D> texture;
    target->GetResource(&resource);
    if (!Succeeded(resource.As(&texture), "use the render target, as it isn't a flat texture"))
    {
        m_outputTarget.Reset();
        return false;
    }

    D3D11_TEXTURE2D_DESC textureDescription;
    texture->GetDesc(&textureDescription);

    D3D11_RENDER_TARGET_VIEW_DESC viewDescription;
    target->GetDesc(&viewDescription);

    if (!IsColorFormat(viewDescription.Format))
    {
        LOG_ERROR("[D3D11Graphics] The render target has an unsupported format: " + std::to_string(viewDescription.Format));
        m_outputTarget.Reset();
        return false;
    }
    m_outputIsSrgb = IsSrgbFormat(viewDescription.Format);

    UINT mipLevel{};
    if (viewDescription.ViewDimension == D3D11_RTV_DIMENSION_TEXTURE2D)
    {
        mipLevel = viewDescription.Texture2D.MipSlice;
    }
    else if (viewDescription.ViewDimension == D3D11_RTV_DIMENSION_TEXTURE2DARRAY)
    {
        mipLevel = viewDescription.Texture2DArray.MipSlice;
    }

    auto const width = static_cast<int>(std::max(1u, textureDescription.Width >> mipLevel));
    auto const height = static_cast<int>(std::max(1u, textureDescription.Height >> mipLevel));

    ColorFormat format{};
    switch (viewDescription.Format)
    {
        case DXGI_FORMAT_R10G10B10A2_UNORM:
            format = ColorFormat::RGB10A2;
            break;
        case DXGI_FORMAT_R16G16B16A16_FLOAT:
        case DXGI_FORMAT_R16G16B16A16_UNORM:
        case DXGI_FORMAT_R11G11B10_FLOAT:
        case DXGI_FORMAT_R32G32B32A32_FLOAT:
            format = ColorFormat::RGBA16F;
            break;
        default:
            format = ColorFormat::RGBA8;
            break;
    }

    if (m_output.resource && m_output.width == width && m_output.height == height && m_output.format == format)
    {
        return true;
    }

    m_output = {};
    m_output.format = format;
    m_output.width = width;
    m_output.height = height;
    m_output.resource = CreateImage(TextureType::Texture2D, format, width, height, 1, false, nullptr);
    return m_output.resource != nullptr;
}

void D3D11Graphics::ReleaseOutputTarget()
{
    UnbindTargets();
    m_outputTarget.Reset();
}

void D3D11Graphics::FinishFrame()
{
    auto* const image = ShaderView(m_output);
    if (!m_outputTarget || image == nullptr || !CreateRasterizerState())
    {
        return;
    }

    if (!m_outputPixelShader)
    {
        auto const vertexShaderCode = CompileShader(outputVertexShader, true);
        auto const pixelShaderCode = CompileShader(outputPixelShader, false);
        auto const srgbShaderCode = CompileShader(std::string("#define CONVERT_FROM_SRGB\n") + outputPixelShader, false);
        if (!Succeeded(m_device->CreateVertexShader(vertexShaderCode->data(), vertexShaderCode->size(),
                                                    nullptr, &m_outputVertexShader),
                       "create the output vertex shader") ||
            !Succeeded(m_device->CreatePixelShader(srgbShaderCode->data(), srgbShaderCode->size(),
                                                   nullptr, &m_outputPixelShaderSrgb),
                       "create the output pixel shader") ||
            !Succeeded(m_device->CreatePixelShader(pixelShaderCode->data(), pixelShaderCode->size(),
                                                   nullptr, &m_outputPixelShader),
                       "create the output pixel shader"))
        {
            return;
        }
    }

    UnbindTargets();

    D3D11_VIEWPORT const viewport{0.0f, 0.0f, static_cast<float>(m_output.width), static_cast<float>(m_output.height), 0.0f, 1.0f};
    ID3D11ShaderResourceView* const noImage{};

    m_context->IASetInputLayout(nullptr);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->VSSetShader(m_outputVertexShader.Get(), nullptr, 0);
    m_context->GSSetShader(nullptr, nullptr, 0);
    m_context->HSSetShader(nullptr, nullptr, 0);
    m_context->DSSetShader(nullptr, nullptr, 0);
    m_context->PSSetShader(m_outputIsSrgb ? m_outputPixelShaderSrgb.Get() : m_outputPixelShader.Get(), nullptr, 0);
    m_context->PSSetShaderResources(0, 1, &image);
    m_context->RSSetState(m_rasterizerState.Get());
    m_context->RSSetViewports(1, &viewport);
    m_context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
    m_context->OMSetDepthStencilState(nullptr, 0);
    m_context->OMSetRenderTargets(1, m_outputTarget.GetAddressOf(), nullptr);
    m_context->Draw(3, 0);

    m_context->PSSetShaderResources(0, 1, &noImage);
    UnbindTargets();
}

// Textures

auto D3D11Graphics::CreateImage(TextureType type, ColorFormat format, int width, int height, int depth,
                                bool mipmaps, const void* data) -> ComPtr<ID3D11Resource>
{
    if (format == ColorFormat::None || width <= 0 || height <= 0)
    {
        return {};
    }

    if (IsDepthFormat(format))
    {
        // Can't be filled from memory.
        mipmaps = false;
        data = nullptr;
    }

    UINT const bindFlags = IsDepthFormat(format)
                               ? D3D11_BIND_DEPTH_STENCIL
                               : D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    UINT const miscFlags = mipmaps ? D3D11_RESOURCE_MISC_GENERATE_MIPS : 0;
    UINT const mipLevels = mipmaps ? 0 : 1;

    ComPtr<ID3D11Resource> image;
    size_t pixelCount = static_cast<size_t>(width) * static_cast<size_t>(height);

    if (type == TextureType::Texture3D)
    {
        if (depth <= 0)
        {
            return {};
        }
        pixelCount *= static_cast<size_t>(depth);

        D3D11_TEXTURE3D_DESC description{};
        description.Width = static_cast<UINT>(width);
        description.Height = static_cast<UINT>(height);
        description.Depth = static_cast<UINT>(depth);
        description.MipLevels = mipLevels;
        description.Format = ToD3D(format);
        description.Usage = D3D11_USAGE_DEFAULT;
        description.BindFlags = bindFlags;
        description.MiscFlags = miscFlags;

        ComPtr<ID3D11Texture3D> texture;
        if (!Succeeded(m_device->CreateTexture3D(&description, nullptr, &texture), "create a volume texture"))
        {
            return {};
        }
        image = texture;
    }
    else
    {
        D3D11_TEXTURE2D_DESC description{};
        description.Width = static_cast<UINT>(width);
        description.Height = static_cast<UINT>(height);
        description.MipLevels = mipLevels;
        description.ArraySize = 1;
        description.Format = ToD3D(format);
        description.SampleDesc.Count = 1;
        description.Usage = D3D11_USAGE_DEFAULT;
        description.BindFlags = bindFlags;
        description.MiscFlags = miscFlags;

        ComPtr<ID3D11Texture2D> texture;
        if (!Succeeded(m_device->CreateTexture2D(&description, nullptr, &texture), "create a texture"))
        {
            return {};
        }
        image = texture;
    }

    if (data != nullptr)
    {
        std::vector<uint8_t> converted;
        auto const* const pixels = ConvertPixels(format, pixelCount, data, converted);
        auto const rowSize = static_cast<UINT>(static_cast<size_t>(width) * PixelSize(format));
        m_context->UpdateSubresource(image.Get(), 0, nullptr, pixels, rowSize, rowSize * static_cast<UINT>(height));
    }
    else if (format == ColorFormat::RGB8)
    {
        // New images are filled with zeros, but this one must be opaque.
        ComPtr<ID3D11RenderTargetView> view;
        if (Succeeded(m_device->CreateRenderTargetView(image.Get(), nullptr, &view), "create a render target view"))
        {
            float const black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
            m_context->ClearRenderTargetView(view.Get(), black);
        }
    }

    return image;
}

auto D3D11Graphics::ShaderView(Texture& texture) -> ID3D11ShaderResourceView*
{
    if (!texture.shaderView && texture.resource && !IsDepthFormat(texture.format))
    {
        D3D11_RESOURCE_DIMENSION dimension{};
        texture.resource->GetType(&dimension);

        // Volume and flat textures have the same members at the same place.
        D3D11_SHADER_RESOURCE_VIEW_DESC description{};
        description.Format = ToD3D(texture.format);
        if (dimension == D3D11_RESOURCE_DIMENSION_TEXTURE3D)
        {
            description.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE3D;
            description.Texture3D.MipLevels = texture.useMipmaps ? static_cast<UINT>(-1) : 1;
        }
        else
        {
            description.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
            description.Texture2D.MipLevels = texture.useMipmaps ? static_cast<UINT>(-1) : 1;
        }
        Succeeded(m_device->CreateShaderResourceView(texture.resource.Get(), &description, &texture.shaderView),
                  "create a shader resource view");
    }

    return texture.shaderView.Get();
}

auto D3D11Graphics::TargetView(Texture& texture) -> ID3D11RenderTargetView*
{
    if (!texture.targetView && texture.resource && !IsDepthFormat(texture.format))
    {
        // Without a description, this is the first mipmap level.
        Succeeded(m_device->CreateRenderTargetView(texture.resource.Get(), nullptr, &texture.targetView),
                  "create a render target view");
    }

    return texture.targetView.Get();
}

auto D3D11Graphics::CreateTexture() -> uint32_t
{
    m_textures[++m_lastId] = {};
    return m_lastId;
}

void D3D11Graphics::DeleteTexture(uint32_t texture)
{
    if (texture == 0)
    {
        return;
    }

    m_textures.erase(texture);
    for (auto& unit : m_textureUnits)
    {
        if (unit.second.texture2D == texture)
        {
            unit.second.texture2D = 0;
        }
        if (unit.second.texture3D == texture)
        {
            unit.second.texture3D = 0;
        }
    }
}

void D3D11Graphics::BindTexture(int unit, TextureType type, uint32_t texture)
{
    m_currentUnit = unit;
    auto& textureUnit = m_textureUnits[unit];
    (type == TextureType::Texture3D ? textureUnit.texture3D : textureUnit.texture2D) = texture;
}

void D3D11Graphics::SetTextureImage(uint32_t texture, TextureType type, ColorFormat format,
                                    int width, int height, int depth, const void* data)
{
    auto* const textureData = Find(m_textures, texture);
    if (textureData != nullptr)
    {
        textureData->format = format;
        textureData->width = width;
        textureData->height = height;
        textureData->shaderView.Reset();
        textureData->targetView.Reset();
        textureData->resource = CreateImage(type, format, width, height, depth, false, data);
    }

    BindTexture(m_currentUnit, type, 0);
}

void D3D11Graphics::UpdateTextureImage(uint32_t texture, ColorFormat format,
                                       int x, int y, int width, int height, const void* data)
{
    auto* const textureData = Find(m_textures, texture);
    if (textureData != nullptr && textureData->resource && textureData->format == format && !IsDepthFormat(format) &&
        data != nullptr && x >= 0 && y >= 0 && width > 0 && height > 0 &&
        x + width <= textureData->width && y + height <= textureData->height)
    {
        std::vector<uint8_t> converted;
        auto const* const pixels = ConvertPixels(format, static_cast<size_t>(width) * static_cast<size_t>(height), data, converted);
        D3D11_BOX const box{static_cast<UINT>(x), static_cast<UINT>(y), 0,
                            static_cast<UINT>(x + width), static_cast<UINT>(y + height), 1};
        m_context->UpdateSubresource(textureData->resource.Get(), 0, &box, pixels,
                                     static_cast<UINT>(static_cast<size_t>(width) * PixelSize(format)), 0);
    }

    BindTexture(0, TextureType::Texture2D, 0);
}

void D3D11Graphics::GenerateMipmaps(uint32_t texture, TextureType type)
{
    BindTexture(0, type, 0);

    auto* const textureData = Find(m_textures, texture);
    if (textureData == nullptr || !textureData->resource || IsDepthFormat(textureData->format))
    {
        return;
    }

    // Space for mipmaps can't be added to an existing image, so it's replaced the first time.
    UINT depth{1};
    UINT miscFlags{};
    if (type == TextureType::Texture3D)
    {
        ComPtr<ID3D11Texture3D> volume;
        if (FAILED(textureData->resource.As(&volume)))
        {
            return;
        }
        D3D11_TEXTURE3D_DESC description;
        volume->GetDesc(&description);
        depth = description.Depth;
        miscFlags = description.MiscFlags;
    }
    else
    {
        ComPtr<ID3D11Texture2D> image;
        if (FAILED(textureData->resource.As(&image)))
        {
            return;
        }
        D3D11_TEXTURE2D_DESC description;
        image->GetDesc(&description);
        miscFlags = description.MiscFlags;
    }

    // The image might be the one drawn to last.
    UnbindTargets();

    if ((miscFlags & D3D11_RESOURCE_MISC_GENERATE_MIPS) == 0)
    {
        auto const image = CreateImage(type, textureData->format, textureData->width, textureData->height,
                                       static_cast<int>(depth), true, nullptr);
        if (!image)
        {
            return;
        }
        m_context->CopySubresourceRegion(image.Get(), 0, 0, 0, 0, textureData->resource.Get(), 0, nullptr);
        textureData->resource = image;
        textureData->shaderView.Reset();
        textureData->targetView.Reset();
    }

    // This needs a view with all levels, even if they aren't used for drawing.
    ComPtr<ID3D11ShaderResourceView> view;
    if (textureData->useMipmaps)
    {
        view = ShaderView(*textureData);
    }
    else
    {
        Succeeded(m_device->CreateShaderResourceView(textureData->resource.Get(), nullptr, &view), "create a shader resource view");
    }
    if (view)
    {
        m_context->GenerateMips(view.Get());
    }
}

void D3D11Graphics::DisableMipmaps(uint32_t texture, TextureType type)
{
    BindTexture(0, type, 0);

    auto* const textureData = Find(m_textures, texture);
    if (textureData != nullptr && textureData->useMipmaps)
    {
        textureData->useMipmaps = false;
        textureData->shaderView.Reset();
    }
}

void D3D11Graphics::SetTextureSampling(uint32_t texture, TextureType type, TextureWrap wrap, TextureFilter filter)
{
    auto* const textureData = Find(m_textures, texture);
    if (textureData != nullptr)
    {
        textureData->wrap = wrap;
        textureData->filter = filter;
    }

    BindTexture(m_currentUnit, type, 0);
}

// Samplers

auto D3D11Graphics::SamplerState(TextureWrap wrap, TextureFilter filter) -> ID3D11SamplerState*
{
    auto& state = m_samplerStates[static_cast<size_t>(filter) * 2 + (wrap == TextureWrap::Repeat ? 1 : 0)];

    if (!state)
    {
        D3D11_SAMPLER_DESC description{};
        switch (filter)
        {
            case TextureFilter::Nearest:
            case TextureFilter::NearestMipmap:
                description.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
                break;
            case TextureFilter::Linear:
            default:
                description.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
                break;
            case TextureFilter::LinearMipmap:
                description.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
                break;
        }
        description.AddressU = wrap == TextureWrap::Repeat ? D3D11_TEXTURE_ADDRESS_WRAP : D3D11_TEXTURE_ADDRESS_CLAMP;
        description.AddressV = description.AddressU;
        // The same as in OpenGL, where the wrap mode of the third dimension is never set.
        description.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
        description.MaxAnisotropy = 1;
        description.ComparisonFunc = D3D11_COMPARISON_NEVER;
        description.MaxLOD = filter == TextureFilter::NearestMipmap || filter == TextureFilter::LinearMipmap ? D3D11_FLOAT32_MAX : 0.0f;
        Succeeded(m_device->CreateSamplerState(&description, &state), "create a sampler state");
    }

    return state.Get();
}

auto D3D11Graphics::CreateSampler(TextureWrap wrap, TextureFilter filter) -> uint32_t
{
    auto& sampler = m_samplers[++m_lastId];
    sampler.wrap = wrap;
    sampler.filter = filter;
    return m_lastId;
}

void D3D11Graphics::DeleteSampler(uint32_t sampler)
{
    m_samplers.erase(sampler);
    for (auto& unit : m_textureUnits)
    {
        if (unit.second.sampler == sampler)
        {
            unit.second.sampler = 0;
        }
    }
}

void D3D11Graphics::SetSamplerWrap(uint32_t sampler, TextureWrap wrap)
{
    auto* const samplerData = Find(m_samplers, sampler);
    if (samplerData != nullptr)
    {
        samplerData->wrap = wrap;
    }
}

void D3D11Graphics::SetSamplerFilter(uint32_t sampler, TextureFilter filter)
{
    auto* const samplerData = Find(m_samplers, sampler);
    if (samplerData != nullptr)
    {
        samplerData->filter = filter;
    }
}

void D3D11Graphics::BindSampler(int unit, uint32_t sampler)
{
    m_textureUnits[unit].sampler = sampler;
}

// Framebuffers

void D3D11Graphics::CreateFramebuffers(int count, uint32_t* framebuffers)
{
    for (int index = 0; index < count; index++)
    {
        m_framebuffers[++m_lastId] = {};
        framebuffers[index] = m_lastId;
    }
}

void D3D11Graphics::DeleteFramebuffers(int count, const uint32_t* framebuffers)
{
    for (int index = 0; index < count; index++)
    {
        auto const framebuffer = framebuffers[index];
        if (framebuffer == 0)
        {
            continue;
        }

        m_framebuffers.erase(framebuffer);
        if (m_readFramebuffer == framebuffer)
        {
            m_readFramebuffer = 0;
        }
        if (m_drawFramebuffer == framebuffer)
        {
            m_drawFramebuffer = 0;
        }
    }
}

void D3D11Graphics::BindFramebuffer(FramebufferTarget target, uint32_t framebuffer)
{
    if (target != FramebufferTarget::Draw)
    {
        m_readFramebuffer = framebuffer;
    }
    if (target != FramebufferTarget::Read)
    {
        m_drawFramebuffer = framebuffer;
    }
}

auto D3D11Graphics::BoundFramebuffer(FramebufferTarget target) -> uint32_t
{
    return target == FramebufferTarget::Read ? m_readFramebuffer : m_drawFramebuffer;
}

void D3D11Graphics::AttachTexture(AttachmentPoint point, uint32_t texture)
{
    auto* const framebuffer = Find(m_framebuffers, m_drawFramebuffer);
    if (framebuffer == nullptr || m_drawFramebuffer == 0)
    {
        return;
    }

    if (texture == 0)
    {
        framebuffer->attachments.erase(point);
    }
    else
    {
        framebuffer->attachments[point] = texture;
    }
}

void D3D11Graphics::SetDrawBuffers(const std::vector<AttachmentPoint>& buffers)
{
    auto* const framebuffer = Find(m_framebuffers, m_drawFramebuffer);
    if (framebuffer != nullptr && m_drawFramebuffer != 0)
    {
        framebuffer->drawBuffers = buffers;
    }
}

void D3D11Graphics::MaskDrawBuffer(int bufferIndex, bool masked)
{
    if (bufferIndex >= 0 && bufferIndex < MaxColorBuffers)
    {
        m_maskedBuffers[static_cast<size_t>(bufferIndex)] = masked;
    }
}

auto D3D11Graphics::CurrentTargets() -> Targets
{
    Targets targets{};

    if (m_drawFramebuffer == 0)
    {
        targets[0] = &m_output;
    }
    else if (auto* const framebuffer = Find(m_framebuffers, m_drawFramebuffer))
    {
        size_t index{};
        for (auto const point : framebuffer->drawBuffers)
        {
            if (index == targets.size() || point >= AttachmentPoint::Depth)
            {
                break;
            }

            auto const attachment = framebuffer->attachments.find(point);
            if (attachment != framebuffer->attachments.end())
            {
                targets[index] = Find(m_textures, attachment->second);
            }
            index++;
        }
    }

    for (auto& target : targets)
    {
        if (target != nullptr && TargetView(*target) == nullptr)
        {
            target = nullptr;
        }
    }

    return targets;
}

void D3D11Graphics::Clear(float red, float green, float blue, float alpha)
{
    auto const targets = CurrentTargets();
    for (size_t index = 0; index < targets.size(); index++)
    {
        if (targets[index] == nullptr || m_maskedBuffers[index])
        {
            continue;
        }

        float const color[4] = {red, green, blue, targets[index]->format == ColorFormat::RGB8 ? 1.0f : alpha};
        m_context->ClearRenderTargetView(TargetView(*targets[index]), color);
    }
}

void D3D11Graphics::BindOutputFramebuffer(uint32_t framebuffer)
{
    m_drawFramebuffer = framebuffer;
}

auto D3D11Graphics::FramebufferColorBits(uint32_t framebuffer) -> int
{
    ColorFormat format{ColorFormat::None};

    if (framebuffer == 0)
    {
        format = m_output.format;
    }
    else if (auto* const framebufferData = Find(m_framebuffers, framebuffer))
    {
        auto const attachment = framebufferData->attachments.find(AttachmentPoint::Color0);
        auto const* const texture = attachment != framebufferData->attachments.end() ? Find(m_textures, attachment->second) : nullptr;
        if (texture != nullptr)
        {
            format = texture->format;
        }
    }

    switch (format)
    {
        case ColorFormat::RGB10A2:
            return 10;
        case ColorFormat::R16F:
        case ColorFormat::RG16F:
        case ColorFormat::RGBA16F:
            return 16;
        case ColorFormat::RGBA32F:
            return 32;
        default:
            return 8;
    }
}

// Shaders

auto D3D11Graphics::CreateProgram() -> uint32_t
{
    m_programs[++m_lastId] = {};
    return m_lastId;
}

void D3D11Graphics::DeleteProgram(uint32_t program)
{
    m_programs.erase(program);
    if (m_program == program)
    {
        m_program = 0;
    }
}

void D3D11Graphics::CompileProgram(uint32_t program, const std::string& vertexShaderSource, const std::string& fragmentShaderSource)
{
    auto* const programData = Find(m_programs, program);
    if (programData == nullptr)
    {
        throw ShaderException("[Shader] The shader program doesn't exist.");
    }

    // Keeps the previous shaders if there is an error.
    Program newProgram;
    CompileStage(newProgram, VertexStage, vertexShaderHeader + vertexShaderSource);
    CompileStage(newProgram, PixelStage, fragmentShaderSource);
    *programData = std::move(newProgram);
}

void D3D11Graphics::CompileStage(Program& program, Stage stage, const std::string& source)
{
    auto const code = CompileShader(source, stage == VertexStage);

    auto const created = stage == VertexStage
                             ? m_device->CreateVertexShader(code->data(), code->size(), nullptr, &program.vertexShader)
                             : m_device->CreatePixelShader(code->data(), code->size(), nullptr, &program.pixelShader);
    ComPtr<ID3D11ShaderReflection> reflection;
    if (!Succeeded(created, "create a shader") ||
        !Succeeded(ShaderCompiler::Get().Reflect(code->data(), code->size(), IID_PPV_ARGS(&reflection)),
                   "examine a shader"))
    {
        throw ShaderException("[Shader] Could not create the compiled shader.");
    }

    D3D11_SHADER_DESC shader;
    reflection->GetDesc(&shader);

    if (stage == VertexStage)
    {
        program.vertexShaderCode = code;
        for (UINT index = 0; index < shader.InputParameters; index++)
        {
            D3D11_SIGNATURE_PARAMETER_DESC parameter;
            reflection->GetInputParameterDesc(index, &parameter);
            if (parameter.SystemValueType != D3D_NAME_UNDEFINED)
            {
                continue; // Not read from a buffer, e.g. the number of the vertex.
            }
            if (std::strcmp(parameter.SemanticName, "ATTRIBUTE") != 0 || parameter.SemanticIndex >= MaxAttributes)
            {
                throw ShaderException(std::string("[Shader] Unknown vertex attribute: ") + parameter.SemanticName + std::to_string(parameter.SemanticIndex));
            }
            program.attributes.push_back(parameter.SemanticIndex);
        }
    }

    for (UINT index = 0; index < shader.BoundResources; index++)
    {
        D3D11_SHADER_INPUT_BIND_DESC resource;
        reflection->GetResourceBindingDesc(index, &resource);

        if (resource.Type == D3D_SIT_TEXTURE || resource.Type == D3D_SIT_SAMPLER)
        {
            ResourceSlot slot;
            slot.stage = stage;
            slot.slot = resource.BindPoint;
            slot.name = resource.Name;
            if (resource.Type == D3D_SIT_TEXTURE)
            {
                slot.type = resource.Dimension == D3D_SRV_DIMENSION_TEXTURE3D ? TextureType::Texture3D : TextureType::Texture2D;
            }
            else
            {
                std::string const suffix{"_state"};
                if (slot.name.size() > suffix.size() && slot.name.compare(slot.name.size() - suffix.size(), suffix.size(), suffix) == 0)
                {
                    slot.name.resize(slot.name.size() - suffix.size());
                }
            }
            program.resources.push_back(std::move(slot));
        }
        else if (resource.Type == D3D_SIT_CBUFFER)
        {
            auto* const group = reflection->GetConstantBufferByName(resource.Name);
            D3D11_SHADER_BUFFER_DESC description;
            if (FAILED(group->GetDesc(&description)))
            {
                continue;
            }

            ConstantBuffer constantBuffer;
            constantBuffer.stage = stage;
            constantBuffer.slot = resource.BindPoint;
            constantBuffer.values.resize((static_cast<size_t>(description.Size) + 15) / 16 * 16);

            for (UINT variableIndex = 0; variableIndex < description.Variables; variableIndex++)
            {
                auto* const variable = group->GetVariableByIndex(variableIndex);
                D3D11_SHADER_VARIABLE_DESC variableDescription;
                D3D11_SHADER_TYPE_DESC variableType;
                if (FAILED(variable->GetDesc(&variableDescription)) || FAILED(variable->GetType()->GetDesc(&variableType)))
                {
                    continue;
                }

                if (variableDescription.DefaultValue != nullptr)
                {
                    std::memcpy(constantBuffer.values.data() + variableDescription.StartOffset, variableDescription.DefaultValue, variableDescription.Size);
                }

                // Like in OpenGL, a value is only used if it has the right type. Boolean uniforms accept all of them.
                Uniform uniform;
                uniform.constantBuffer = program.constantBuffers.size();
                uniform.offset = variableDescription.StartOffset;
                uniform.size = variableDescription.Size;
                uniform.isFloat = variableType.Type == D3D_SVT_FLOAT || variableType.Type == D3D_SVT_BOOL;
                uniform.isInteger = variableType.Type == D3D_SVT_INT || variableType.Type == D3D_SVT_BOOL;
                program.uniforms.emplace(variableDescription.Name, uniform);
            }

            D3D11_BUFFER_DESC bufferDescription{};
            bufferDescription.ByteWidth = static_cast<UINT>(constantBuffer.values.size());
            bufferDescription.Usage = D3D11_USAGE_DEFAULT;
            bufferDescription.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
            if (!Succeeded(m_device->CreateBuffer(&bufferDescription, nullptr, &constantBuffer.buffer), "create a constant buffer"))
            {
                throw ShaderException("[Shader] Could not create the buffer for the uniforms.");
            }
            program.constantBuffers.push_back(std::move(constantBuffer));
        }
    }
}

auto D3D11Graphics::ValidateProgram(uint32_t program, std::string& validationMessage) -> bool
{
    auto* const programData = Find(m_programs, program);
    if (programData == nullptr || !programData->vertexShader || !programData->pixelShader)
    {
        validationMessage = "The shader program has not been compiled.";
        return false;
    }

    return true;
}

void D3D11Graphics::UseProgram(uint32_t program)
{
    m_program = program;
}

void D3D11Graphics::SetUniform(uint32_t program, const char* name, UniformType type, const void* values)
{
    auto* const programData = Find(m_programs, program);
    if (programData == nullptr)
    {
        return;
    }

    std::string const uniformName{name};

    // Can exist in both shaders.
    auto const uniforms = programData->uniforms.equal_range(uniformName);
    for (auto entry = uniforms.first; entry != uniforms.second; ++entry)
    {
        auto const& uniform = entry->second;
        if (!(IsIntegerType(type) ? uniform.isInteger : uniform.isFloat))
        {
            continue;
        }

        auto& constantBuffer = programData->constantBuffers[uniform.constantBuffer];
        auto* const destination = constantBuffer.values.data() + uniform.offset;
        auto const size = std::min(uniform.size, UniformSize(type));
        if (std::memcmp(destination, values, size) != 0)
        {
            std::memcpy(destination, values, size);
            constantBuffer.changed = true;
        }
    }

    if (type == UniformType::Int)
    {
        for (auto& resource : programData->resources)
        {
            if (resource.name == uniformName)
            {
                resource.unit = *static_cast<const int32_t*>(values);
            }
        }
    }
}

// Vertices

auto D3D11Graphics::Reserve(Buffer& buffer, UINT bindFlags, size_t size) -> bool
{
    if (buffer.buffer && size <= buffer.capacity)
    {
        return true;
    }

    // Waveforms change their size all the time, so leave some space.
    D3D11_BUFFER_DESC description{};
    description.ByteWidth = static_cast<UINT>((size + size / 4 + 255) / 256 * 256);
    description.Usage = D3D11_USAGE_DEFAULT;
    description.BindFlags = bindFlags;

    buffer.buffer.Reset();
    buffer.capacity = 0;
    if (!Succeeded(m_device->CreateBuffer(&description, nullptr, &buffer.buffer), "create a buffer"))
    {
        return false;
    }
    buffer.capacity = description.ByteWidth;
    return true;
}

void D3D11Graphics::Write(const Buffer& buffer, size_t size, const void* data)
{
    D3D11_BOX const box{0, 0, 0, static_cast<UINT>(size), 1, 1};
    m_context->UpdateSubresource(buffer.buffer.Get(), 0, &box, data, 0, 0);
}

auto D3D11Graphics::BoundBuffer(BufferType type) -> Buffer*
{
    if (type == BufferType::Vertices)
    {
        return Find(m_buffers, m_vertexBuffer);
    }

    auto* const vertexArray = Find(m_vertexArrays, m_vertexArray);
    return vertexArray != nullptr ? Find(m_buffers, vertexArray->indexBuffer) : nullptr;
}

auto D3D11Graphics::CreateBuffer() -> uint32_t
{
    m_buffers[++m_lastId] = {};
    return m_lastId;
}

void D3D11Graphics::DeleteBuffer(uint32_t buffer)
{
    m_buffers.erase(buffer);
    if (m_vertexBuffer == buffer)
    {
        m_vertexBuffer = 0;
    }
}

void D3D11Graphics::BindBuffer(BufferType type, uint32_t buffer)
{
    if (type == BufferType::Vertices)
    {
        m_vertexBuffer = buffer;
    }
    else if (auto* const vertexArray = Find(m_vertexArrays, m_vertexArray))
    {
        vertexArray->indexBuffer = buffer;
    }
}

void D3D11Graphics::SetBufferData(BufferType type, size_t size, const void* data, VertexBufferUsage usage)
{
    static_cast<void>(usage);

    auto* const buffer = BoundBuffer(type);
    if (buffer == nullptr)
    {
        return;
    }

    if (type == BufferType::Indices)
    {
        buffer->indices.assign(size / sizeof(uint32_t), 0);
    }

    if (size == 0 || !Reserve(*buffer, type == BufferType::Indices ? D3D11_BIND_INDEX_BUFFER : D3D11_BIND_VERTEX_BUFFER, size))
    {
        return;
    }

    if (data != nullptr)
    {
        UpdateBufferData(type, size, data);
    }
}

void D3D11Graphics::UpdateBufferData(BufferType type, size_t size, const void* data)
{
    auto* const buffer = BoundBuffer(type);
    if (buffer == nullptr || size == 0 || size > buffer->capacity)
    {
        return;
    }

    if (type == BufferType::Indices)
    {
        std::memcpy(buffer->indices.data(), data, std::min(size, buffer->indices.size() * sizeof(uint32_t)));
    }
    Write(*buffer, size, data);
}

auto D3D11Graphics::CreateVertexArray() -> uint32_t
{
    m_vertexArrays[++m_lastId] = {};
    return m_lastId;
}

void D3D11Graphics::DeleteVertexArray(uint32_t vertexArray)
{
    if (vertexArray == 0)
    {
        return;
    }

    m_vertexArrays.erase(vertexArray);
    if (m_vertexArray == vertexArray)
    {
        m_vertexArray = 0;
    }
}

void D3D11Graphics::BindVertexArray(uint32_t vertexArray)
{
    m_vertexArray = vertexArray;
}

void D3D11Graphics::SetVertexAttribute(uint32_t index, int components, size_t stride)
{
    auto* const vertexArray = Find(m_vertexArrays, m_vertexArray);
    if (vertexArray == nullptr || index >= MaxAttributes || components < 1 || components > 4)
    {
        return;
    }

    auto& attribute = vertexArray->attributes[index];
    attribute.buffer = m_vertexBuffer;
    attribute.components = components;
    attribute.stride = static_cast<UINT>(stride != 0 ? stride : static_cast<size_t>(components) * sizeof(float));
}

void D3D11Graphics::EnableVertexAttribute(uint32_t index, bool enable)
{
    auto* const vertexArray = Find(m_vertexArrays, m_vertexArray);
    if (vertexArray != nullptr && index < MaxAttributes)
    {
        vertexArray->attributes[index].enabled = enable;
    }
}

void D3D11Graphics::SetVertexAttributeValue(uint32_t index, float x, float y, float z, float w)
{
    if (index < MaxAttributes)
    {
        m_attributeValues[index] = {{x, y, z, w}};
        m_attributeValuesChanged = true;
    }
}

// Drawing

void D3D11Graphics::SetViewport(int x, int y, int width, int height)
{
    m_viewport = {static_cast<float>(x), static_cast<float>(y), static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f};
}

void D3D11Graphics::SetBlending(bool enable)
{
    m_blending = enable;
}

void D3D11Graphics::SetBlendFunction(BlendFunction source, BlendFunction destination)
{
    SetBlendFunction(source, destination, source, destination);
}

void D3D11Graphics::SetBlendFunction(BlendFunction source, BlendFunction destination,
                                     BlendFunction sourceAlpha, BlendFunction destinationAlpha)
{
    m_blendFunctions = {{source, destination, AlphaFunction(sourceAlpha), AlphaFunction(destinationAlpha)}};
}

void D3D11Graphics::SetLineSmoothing(bool enable)
{
    // Milkdrop has no smooth lines, and most OpenGL drivers ignore this setting.
    static_cast<void>(enable);
}

void D3D11Graphics::SetLineWidth(float width)
{
    // Lines are always one pixel wide.
    static_cast<void>(width);
}

void D3D11Graphics::SetPointSize(int size)
{
    m_pointSize = std::max(size, 1);
}

auto D3D11Graphics::LineWidthRange() -> std::pair<float, float>
{
    return {1.0f, 1.0f};
}

void D3D11Graphics::BindTargets(const Targets& targets)
{
    std::array<ID3D11RenderTargetView*, MaxColorBuffers> views{};
    UINT count{};
    for (size_t index = 0; index < targets.size(); index++)
    {
        if (targets[index] != nullptr)
        {
            views[index] = TargetView(*targets[index]);
            count = static_cast<UINT>(index + 1);
        }
    }

    if (views == m_boundTargets)
    {
        return;
    }

    // An image can't be read and drawn to at the same time, so forget the textures of the previous draw call.
    std::array<ID3D11ShaderResourceView*, 32> const noTextures{};
    m_context->VSSetShaderResources(0, static_cast<UINT>(noTextures.size()), noTextures.data());
    m_context->PSSetShaderResources(0, static_cast<UINT>(noTextures.size()), noTextures.data());

    m_context->OMSetRenderTargets(count, views.data(), nullptr);
    m_boundTargets = views;
}

void D3D11Graphics::UnbindTargets()
{
    m_context->OMSetRenderTargets(0, nullptr, nullptr);
    m_boundTargets = {};
}

void D3D11Graphics::BindBlendState(const Targets& targets)
{
    std::array<UINT8, MaxColorBuffers> writeMasks{};
    uint64_t key = m_blending ? 1 : 0;
    if (m_blending)
    {
        for (auto const function : m_blendFunctions)
        {
            key = key << 5 | static_cast<uint64_t>(function);
        }
    }
    for (size_t index = 0; index < targets.size(); index++)
    {
        if (!m_maskedBuffers[index])
        {
            auto const isOpaque = targets[index] != nullptr && targets[index]->format == ColorFormat::RGB8;
            writeMasks[index] = isOpaque ? D3D11_COLOR_WRITE_ENABLE_ALL & ~D3D11_COLOR_WRITE_ENABLE_ALPHA : D3D11_COLOR_WRITE_ENABLE_ALL;
        }
        key = key << 4 | writeMasks[index];
    }

    auto& state = m_blendStates[key];
    if (!state)
    {
        D3D11_BLEND_DESC description{};
        description.IndependentBlendEnable = TRUE;
        for (size_t index = 0; index < targets.size(); index++)
        {
            auto& target = description.RenderTarget[index];
            target.BlendEnable = m_blending ? TRUE : FALSE;
            target.SrcBlend = ToD3D(m_blendFunctions[0]);
            target.DestBlend = ToD3D(m_blendFunctions[1]);
            target.BlendOp = D3D11_BLEND_OP_ADD;
            target.SrcBlendAlpha = ToD3D(m_blendFunctions[2]);
            target.DestBlendAlpha = ToD3D(m_blendFunctions[3]);
            target.BlendOpAlpha = D3D11_BLEND_OP_ADD;
            target.RenderTargetWriteMask = writeMasks[index];
        }
        Succeeded(m_device->CreateBlendState(&description, &state), "create a blend state");
    }

    float const constantColor[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    m_context->OMSetBlendState(state.Get(), constantColor, 0xffffffff);
}

void D3D11Graphics::BindResources(const Program& program)
{
    for (auto const& resource : program.resources)
    {
        TextureUnit unit;
        auto const boundUnit = m_textureUnits.find(resource.unit);
        if (boundUnit != m_textureUnits.end())
        {
            unit = boundUnit->second;
        }

        if (resource.type != TextureType::None)
        {
            auto const isVolume = resource.type == TextureType::Texture3D;
            auto* const texture = Find(m_textures, isVolume ? unit.texture3D : unit.texture2D);
            auto* view = texture != nullptr ? ShaderView(*texture) : nullptr;
            if (view == nullptr)
            {
                // Direct3D would return transparent black, but it's opaque in OpenGL.
                auto& emptyTexture = m_emptyTextures[isVolume ? 1 : 0];
                if (!emptyTexture)
                {
                    uint8_t const black[4] = {0, 0, 0, 255};
                    auto const image = CreateImage(resource.type, ColorFormat::RGBA8, 1, 1, 1, false, black);
                    if (image)
                    {
                        Succeeded(m_device->CreateShaderResourceView(image.Get(), nullptr, &emptyTexture), "create a shader resource view");
                    }
                }
                view = emptyTexture.Get();
            }

            if (resource.stage == VertexStage)
            {
                m_context->VSSetShaderResources(resource.slot, 1, &view);
            }
            else
            {
                m_context->PSSetShaderResources(resource.slot, 1, &view);
            }
        }
        else
        {
            auto wrap = TextureWrap::Repeat;
            auto filter = TextureFilter::Linear;
            if (auto const* const sampler = Find(m_samplers, unit.sampler))
            {
                wrap = sampler->wrap;
                filter = sampler->filter;
            }
            else
            {
                // Without a sampler, the texture has its own settings. Only the program knows which of the two is used.
                auto const texture = std::find_if(program.resources.begin(), program.resources.end(), [&resource](const ResourceSlot& other) {
                    return other.type != TextureType::None && other.stage == resource.stage && other.name == resource.name;
                });
                auto const isVolume = texture != program.resources.end() && texture->type == TextureType::Texture3D;
                if (auto const* const textureData = Find(m_textures, isVolume ? unit.texture3D : unit.texture2D))
                {
                    wrap = textureData->wrap;
                    filter = textureData->filter;
                }
            }

            auto* const state = SamplerState(wrap, filter);
            if (resource.stage == VertexStage)
            {
                m_context->VSSetSamplers(resource.slot, 1, &state);
            }
            else
            {
                m_context->PSSetSamplers(resource.slot, 1, &state);
            }
        }
    }
}

void D3D11Graphics::BindConstantBuffers(Program& program)
{
    for (auto& constantBuffer : program.constantBuffers)
    {
        if (constantBuffer.changed)
        {
            m_context->UpdateSubresource(constantBuffer.buffer.Get(), 0, nullptr, constantBuffer.values.data(), 0, 0);
            constantBuffer.changed = false;
        }

        if (constantBuffer.stage == VertexStage)
        {
            m_context->VSSetConstantBuffers(constantBuffer.slot, 1, constantBuffer.buffer.GetAddressOf());
        }
        else
        {
            m_context->PSSetConstantBuffers(constantBuffer.slot, 1, constantBuffer.buffer.GetAddressOf());
        }
    }
}

auto D3D11Graphics::BindAttributes(Program& program) -> bool
{
    static constexpr DXGI_FORMAT formats[] = {DXGI_FORMAT_R32_FLOAT, DXGI_FORMAT_R32G32_FLOAT,
                                              DXGI_FORMAT_R32G32B32_FLOAT, DXGI_FORMAT_R32G32B32A32_FLOAT};

    auto const* const vertexArray = Find(m_vertexArrays, m_vertexArray);
    if (vertexArray == nullptr)
    {
        return false;
    }

    std::array<ID3D11Buffer*, MaxAttributes> buffers{};
    std::array<UINT, MaxAttributes> strides{};
    std::array<UINT, MaxAttributes> offsets{};
    std::array<int, MaxAttributes> components{};
    uint64_t key{};
    bool usesValues{false};

    for (auto const index : program.attributes)
    {
        auto const& attribute = vertexArray->attributes[index];
        auto const* const buffer = attribute.enabled ? Find(m_buffers, attribute.buffer) : nullptr;
        if (buffer != nullptr && buffer->buffer)
        {
            buffers[index] = buffer->buffer.Get();
            strides[index] = attribute.stride;
            components[index] = attribute.components;
        }
        else
        {
            // All vertices read the same value.
            offsets[index] = index * static_cast<UINT>(sizeof(m_attributeValues[0]));
            components[index] = 4;
            usesValues = true;
        }
        key |= static_cast<uint64_t>(components[index]) << (index * 3);
    }

    if (usesValues)
    {
        if (!m_attributeValueBuffer)
        {
            D3D11_BUFFER_DESC description{};
            description.ByteWidth = sizeof(m_attributeValues);
            description.Usage = D3D11_USAGE_DEFAULT;
            description.BindFlags = D3D11_BIND_VERTEX_BUFFER;
            if (!Succeeded(m_device->CreateBuffer(&description, nullptr, &m_attributeValueBuffer), "create a buffer"))
            {
                return false;
            }
        }
        if (m_attributeValuesChanged)
        {
            m_context->UpdateSubresource(m_attributeValueBuffer.Get(), 0, nullptr, m_attributeValues.data(), 0, 0);
            m_attributeValuesChanged = false;
        }
        for (auto const index : program.attributes)
        {
            if (buffers[index] == nullptr)
            {
                buffers[index] = m_attributeValueBuffer.Get();
            }
        }
    }

    if (!program.attributes.empty())
    {
        auto& layout = program.inputLayouts[key];
        if (!layout)
        {
            std::vector<D3D11_INPUT_ELEMENT_DESC> elements;
            for (auto const index : program.attributes)
            {
                elements.push_back({"ATTRIBUTE", index, formats[components[index] - 1], index, 0, D3D11_INPUT_PER_VERTEX_DATA, 0});
            }
            if (!Succeeded(m_device->CreateInputLayout(elements.data(), static_cast<UINT>(elements.size()),
                                                       program.vertexShaderCode->data(),
                                                       program.vertexShaderCode->size(), &layout),
                           "create an input layout"))
            {
                return false;
            }
        }
        m_context->IASetInputLayout(layout.Get());
        m_context->IASetVertexBuffers(0, MaxAttributes, buffers.data(), strides.data(), offsets.data());
    }
    else
    {
        m_context->IASetInputLayout(nullptr);
    }

    return true;
}

auto D3D11Graphics::CreateRasterizerState() -> bool
{
    if (m_rasterizerState)
    {
        return true;
    }

    // Unlike the default state, this one also draws the back of triangles.
    D3D11_RASTERIZER_DESC description{};
    description.FillMode = D3D11_FILL_SOLID;
    description.CullMode = D3D11_CULL_NONE;
    description.DepthClipEnable = TRUE;
    return Succeeded(m_device->CreateRasterizerState(&description, &m_rasterizerState), "create the rasterizer state");
}

auto D3D11Graphics::PrepareDraw() -> bool
{
    auto* const program = Find(m_programs, m_program);
    if (program == nullptr || !program->vertexShader || !program->pixelShader)
    {
        return false;
    }

    auto const targets = CurrentTargets();
    if (std::all_of(targets.begin(), targets.end(), [](const Texture* target) { return target == nullptr; }))
    {
        return false;
    }

    if (!BindAttributes(*program))
    {
        return false;
    }

    if (!CreateRasterizerState())
    {
        return false;
    }

    BindTargets(targets);
    BindBlendState(targets);
    BindResources(*program);
    BindConstantBuffers(*program);

    m_context->VSSetShader(program->vertexShader.Get(), nullptr, 0);
    m_context->HSSetShader(nullptr, nullptr, 0);
    m_context->DSSetShader(nullptr, nullptr, 0);
    m_context->GSSetShader(nullptr, nullptr, 0);
    m_context->PSSetShader(program->pixelShader.Get(), nullptr, 0);
    m_context->RSSetState(m_rasterizerState.Get());
    m_context->RSSetViewports(1, &m_viewport);
    m_context->OMSetDepthStencilState(nullptr, 0);

    return true;
}

void D3D11Graphics::DrawShapes(PrimitiveType type, const uint32_t* indices, uint32_t first, size_t count, ID3D11Buffer* indexBuffer)
{
    auto topology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    size_t minimumCount{};
    switch (type)
    {
        case PrimitiveType::Points:
            topology = D3D11_PRIMITIVE_TOPOLOGY_POINTLIST;
            minimumCount = 1;
            break;
        case PrimitiveType::Lines:
            topology = D3D11_PRIMITIVE_TOPOLOGY_LINELIST;
            minimumCount = 2;
            break;
        case PrimitiveType::LineStrip:
        case PrimitiveType::LineLoop:
            topology = D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP;
            minimumCount = 2;
            break;
        case PrimitiveType::Triangles:
        case PrimitiveType::TriangleFan:
            topology = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
            minimumCount = 3;
            break;
        case PrimitiveType::TriangleStrip:
            topology = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;
            minimumCount = 3;
            break;
    }

    if (count < minimumCount || !PrepareDraw())
    {
        return;
    }

    m_context->IASetPrimitiveTopology(topology);

    // Direct3D has no line loops and triangle fans.
    if (type == PrimitiveType::LineLoop || type == PrimitiveType::TriangleFan)
    {
        auto const vertex = [&](size_t index) {
            return indices != nullptr ? indices[index] : first + static_cast<uint32_t>(index);
        };

        auto& translated = m_temporaryIndices.indices;
        translated.clear();
        if (type == PrimitiveType::LineLoop)
        {
            for (size_t index = 0; index < count; index++)
            {
                translated.push_back(vertex(index));
            }
            translated.push_back(vertex(0));
        }
        else
        {
            for (size_t index = 2; index < count; index++)
            {
                translated.push_back(vertex(0));
                translated.push_back(vertex(index - 1));
                translated.push_back(vertex(index));
            }
        }

        auto const size = translated.size() * sizeof(uint32_t);
        if (!Reserve(m_temporaryIndices, D3D11_BIND_INDEX_BUFFER, size))
        {
            return;
        }
        Write(m_temporaryIndices, size, translated.data());

        m_context->IASetIndexBuffer(m_temporaryIndices.buffer.Get(), DXGI_FORMAT_R32_UINT, 0);
        m_context->DrawIndexed(static_cast<UINT>(translated.size()), 0, 0);
        return;
    }

    if (indexBuffer != nullptr)
    {
        m_context->IASetIndexBuffer(indexBuffer, DXGI_FORMAT_R32_UINT, 0);
    }

    auto const draw = [&]() {
        if (indexBuffer != nullptr)
        {
            m_context->DrawIndexed(static_cast<UINT>(count), 0, 0);
        }
        else
        {
            m_context->Draw(static_cast<UINT>(count), first);
        }
    };

    if (type != PrimitiveType::Points)
    {
        draw();
        return;
    }

    // Points always cover one pixel, so larger ones are drawn once for each of their pixels.
    //
    // Between two pixels, a point belongs to the left one in Direct3D and to the right one in OpenGL. Thick lines are
    // moved by half a pixel, so this happens often. Move the points by the smallest distance Direct3D knows.
    float const start = static_cast<float>(1 - m_pointSize) * 0.5f;
    for (int y = 0; y < m_pointSize; y++)
    {
        for (int x = 0; x < m_pointSize; x++)
        {
            auto viewport = m_viewport;
            viewport.TopLeftX += start + static_cast<float>(x) + 1.0f / 256.0f;
            viewport.TopLeftY += start + static_cast<float>(y);
            m_context->RSSetViewports(1, &viewport);
            draw();
        }
    }
}

void D3D11Graphics::DrawIndexed(PrimitiveType type, size_t count)
{
    auto const* const buffer = BoundBuffer(BufferType::Indices);
    if (buffer == nullptr || !buffer->buffer)
    {
        return;
    }

    DrawShapes(type, buffer->indices.data(), 0, std::min(count, buffer->indices.size()), buffer->buffer.Get());
}

void D3D11Graphics::Draw(PrimitiveType type, uint32_t first, uint32_t count)
{
    DrawShapes(type, nullptr, first, count, nullptr);
}

} // namespace Renderer
} // namespace libprojectM
