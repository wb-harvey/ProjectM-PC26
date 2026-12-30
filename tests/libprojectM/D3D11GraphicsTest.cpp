#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <Audio/FrameAudioData.hpp>
#include <MilkdropStaticShaders.hpp>
#include <Renderer/CopyTexture.hpp>
#include <Renderer/D3D11/D3D11Graphics.hpp>
#include <Renderer/Framebuffer.hpp>
#include <Renderer/Mesh.hpp>
#include <Renderer/RenderContext.hpp>
#include <Renderer/Shader.hpp>
#include <Renderer/ShaderCache.hpp>
#include <Renderer/Texture.hpp>
#include <Renderer/TouchRenderer.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace libprojectM;
using namespace libprojectM::Renderer;
using Microsoft::WRL::ComPtr;

namespace {

using Pixel = std::array<int, 4>;

constexpr int Width = 32;
constexpr int Height = 24;

auto Near(const Pixel& actual, const Pixel& expected, int tolerance = 1) -> ::testing::AssertionResult
{
    for (size_t channel = 0; channel < 4; channel++)
    {
        if (std::abs(actual[channel] - expected[channel]) > tolerance)
        {
            return ::testing::AssertionFailure()
                   << "got " << actual[0] << " " << actual[1] << " " << actual[2] << " " << actual[3]
                   << ", expected " << expected[0] << " " << expected[1] << " " << expected[2] << " " << expected[3];
        }
    }
    return ::testing::AssertionSuccess();
}

} // namespace

/**
 * Draws with the software renderer of Windows into a small image. Rows are counted from the top of the finished
 * image, while all coordinates passed to the drawing functions start at the bottom.
 */
class D3D11GraphicsTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        // Direct3D checks all calls if its debugging tools are installed.
        auto const level = D3D_FEATURE_LEVEL_11_0;
        auto result = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_DEBUG, &level, 1,
                                        D3D11_SDK_VERSION, &m_device, nullptr, &m_context);
        if (SUCCEEDED(result))
        {
            m_device.As(&m_messages);
        }
        else
        {
            result = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, &level, 1,
                                       D3D11_SDK_VERSION, &m_device, nullptr, &m_context);
        }
        if (FAILED(result))
        {
            GTEST_SKIP() << "Direct3D 11 is not available.";
        }

        m_graphics = std::make_unique<D3D11Graphics>(m_device.Get());
        m_graphics->CheckRequirements();
        m_previousGraphics = Graphics::MakeCurrent(m_graphics.get());
        m_shaderCache = std::make_unique<ShaderCache>();
        CreateOutput(DXGI_FORMAT_R8G8B8A8_UNORM);
        m_graphics->SetViewport(0, 0, Width, Height);
    }

    void TearDown() override
    {
        if (!m_graphics)
        {
            return;
        }

        // These belong to this renderer.
        m_colorShader.reset();
        m_textureShader.reset();
        m_shaderCache.reset();
        Graphics::MakeCurrent(m_previousGraphics);
        m_graphics.reset();

        if (m_messages)
        {
            for (UINT64 index = 0; index < m_messages->GetNumStoredMessages(); index++)
            {
                SIZE_T size{};
                m_messages->GetMessage(index, nullptr, &size);
                std::vector<char> buffer(size);
                auto* const message = reinterpret_cast<D3D11_MESSAGE*>(buffer.data());
                m_messages->GetMessage(index, message, &size);
                if (message->Severity <= D3D11_MESSAGE_SEVERITY_WARNING)
                {
                    ADD_FAILURE() << message->pDescription;
                }
            }
        }
    }

    void CreateOutput(DXGI_FORMAT format)
    {
        D3D11_TEXTURE2D_DESC description{Width, Height, 1, 1, format, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET, 0, 0};
        m_output.Reset();
        m_outputView.Reset();
        ASSERT_TRUE(SUCCEEDED(m_device->CreateTexture2D(&description, nullptr, &m_output)));
        ASSERT_TRUE(SUCCEEDED(m_device->CreateRenderTargetView(m_output.Get(), nullptr, &m_outputView)));
        m_graphics->SetOutput(m_outputView.Get());
    }

    /// Finishes the frame and reads it.
    auto Read() -> std::vector<Pixel>
    {
        m_graphics->FinishFrame();

        D3D11_TEXTURE2D_DESC description;
        m_output->GetDesc(&description);
        description.Usage = D3D11_USAGE_STAGING;
        description.BindFlags = 0;
        description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ComPtr<ID3D11Texture2D> copy;
        m_device->CreateTexture2D(&description, nullptr, &copy);
        m_context->CopyResource(copy.Get(), m_output.Get());

        std::vector<Pixel> pixels(Width * Height);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(m_context->Map(copy.Get(), 0, D3D11_MAP_READ, 0, &mapped)))
        {
            for (int y = 0; y < Height; y++)
            {
                auto const* const row = static_cast<const uint8_t*>(mapped.pData) + static_cast<size_t>(y) * mapped.RowPitch;
                for (int x = 0; x < Width; x++)
                {
                    pixels[y * Width + x] = {{row[x * 4], row[x * 4 + 1], row[x * 4 + 2], row[x * 4 + 3]}};
                }
            }
            m_context->Unmap(copy.Get(), 0);
        }
        return pixels;
    }

    static auto At(const std::vector<Pixel>& pixels, int x, int y) -> const Pixel&
    {
        return pixels.at(y * Width + x);
    }

    static auto CountNotBlack(const std::vector<Pixel>& pixels) -> int
    {
        return static_cast<int>(std::count_if(pixels.begin(), pixels.end(), [](const Pixel& pixel) { return pixel[0] + pixel[1] + pixel[2] > 0; }));
    }

    /// Draws with a color, in coordinates from -1 to 1.
    void DrawShape(Mesh::PrimitiveType type, const std::vector<Point>& points, const Color& color, const std::vector<uint32_t>& indices = {})
    {
        if (!m_colorShader)
        {
            auto const shaders = MilkdropPreset::MilkdropStaticShaders::Get();
            m_colorShader = std::make_unique<Shader>();
            m_colorShader->CompileProgram(shaders->GetUntexturedDrawVertexShader(), shaders->GetUntexturedDrawFragmentShader());
        }

        Mesh mesh(VertexBufferUsage::StreamDraw, true, false);
        mesh.SetRenderPrimitiveType(type);
        mesh.SetVertexCount(static_cast<uint32_t>(points.size()));
        mesh.Vertices().Set(points);
        mesh.Colors().Set(std::vector<Color>(points.size(), color));
        mesh.Indices().Set(indices);
        mesh.Update();

        m_colorShader->Bind();
        m_colorShader->SetUniformMat4x4("vertex_transformation", glm::mat4x4(1.0f));
        mesh.Draw();
    }

    void DrawRectangle(float left, float bottom, float right, float top, const Color& color)
    {
        DrawShape(Mesh::PrimitiveType::TriangleStrip, {{left, top}, {right, top}, {left, bottom}, {right, bottom}}, color);
    }

    /// Fills the image with a texture. The coordinates go from 0 to the given number of repetitions.
    void DrawTexture(const Texture& texture, const Sampler::Ptr& sampler = {}, float repetitions = 1.0f, bool useAlpha = true)
    {
        if (!m_textureShader)
        {
            auto const shaders = MilkdropPreset::MilkdropStaticShaders::Get();
            m_textureShader = std::make_unique<Shader>();
            m_textureShader->CompileProgram(shaders->GetTexturedDrawVertexShader(), shaders->GetTexturedDrawFragmentShader());
        }

        Mesh mesh(VertexBufferUsage::StaticDraw, false, true);
        mesh.SetRenderPrimitiveType(Mesh::PrimitiveType::TriangleStrip);
        mesh.SetVertexCount(4);
        mesh.Vertices().Set({{-1.0f, 1.0f}, {1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, -1.0f}});
        mesh.UVs().Set({{0.0f, repetitions}, {repetitions, repetitions}, {0.0f, 0.0f}, {repetitions, 0.0f}});
        mesh.Update();
        m_graphics->SetVertexAttributeValue(1, 1.0f, 1.0f, 1.0f, 1.0f);

        m_textureShader->Bind();
        m_textureShader->SetUniformMat4x4("vertex_transformation", glm::mat4x4(1.0f));
        m_textureShader->SetUniformInt("texture_sampler", 3);
        m_textureShader->SetUniformFloat("texture_alpha", useAlpha ? 1.0f : 0.0f);
        texture.Bind(3, sampler);
        mesh.Draw();
        texture.Unbind(3);
        Sampler::Unbind(3);
    }

    ComPtr<ID3D11Device> m_device;
    ComPtr<ID3D11DeviceContext> m_context;
    ComPtr<ID3D11InfoQueue> m_messages;
    ComPtr<ID3D11Texture2D> m_output;
    ComPtr<ID3D11RenderTargetView> m_outputView;
    std::unique_ptr<D3D11Graphics> m_graphics;
    std::unique_ptr<Shader> m_colorShader;
    std::unique_ptr<Shader> m_textureShader;
    std::unique_ptr<ShaderCache> m_shaderCache;
    Graphics* m_previousGraphics{};
};

TEST(GraphicsTest, OpenGLIsTheDefault)
{
    EXPECT_EQ(Graphics::Get().Language(), ShaderLanguage::GLSL);
}

TEST_F(D3D11GraphicsTest, IsSelected)
{
    EXPECT_EQ(&Graphics::Get(), m_graphics.get());
    EXPECT_EQ(Graphics::Get().Language(), ShaderLanguage::HLSL);
}

TEST_F(D3D11GraphicsTest, OutputIsTheRightWayUp)
{
    m_graphics->Clear(0.0f, 0.0f, 1.0f, 1.0f);
    DrawRectangle(-1.0f, -1.0f, 0.0f, 0.0f, {1.0f, 0.0f, 0.0f, 1.0f}); // Bottom left

    auto const pixels = Read();
    EXPECT_TRUE(Near(At(pixels, 0, Height - 1), {{255, 0, 0, 255}}));
    EXPECT_TRUE(Near(At(pixels, Width / 2 - 1, Height / 2), {{255, 0, 0, 255}}));
    EXPECT_TRUE(Near(At(pixels, Width / 2, Height / 2), {{0, 0, 255, 255}}));
    EXPECT_TRUE(Near(At(pixels, 0, Height / 2 - 1), {{0, 0, 255, 255}}));
    EXPECT_TRUE(Near(At(pixels, 0, 0), {{0, 0, 255, 255}}));
}

TEST_F(D3D11GraphicsTest, ViewportStartsAtTheBottom)
{
    m_graphics->Clear(0.0f, 0.0f, 0.0f, 1.0f);
    m_graphics->SetViewport(4, 2, 8, 6);
    DrawRectangle(-1.0f, -1.0f, 1.0f, 1.0f, {0.0f, 1.0f, 0.0f, 1.0f});

    auto const pixels = Read();
    EXPECT_EQ(CountNotBlack(pixels), 8 * 6);
    EXPECT_TRUE(Near(At(pixels, 4, Height - 3), {{0, 255, 0, 255}}));
    EXPECT_TRUE(Near(At(pixels, 11, Height - 8), {{0, 255, 0, 255}}));
}

TEST_F(D3D11GraphicsTest, OutputColorBits)
{
    EXPECT_EQ(m_graphics->FramebufferColorBits(0), 8);
    CreateOutput(DXGI_FORMAT_R10G10B10A2_UNORM);
    EXPECT_EQ(m_graphics->FramebufferColorBits(0), 10);
    CreateOutput(DXGI_FORMAT_R16G16B16A16_FLOAT);
    EXPECT_EQ(m_graphics->FramebufferColorBits(0), 16);
}

TEST_F(D3D11GraphicsTest, TextureFormats)
{
    uint8_t const bytes[4] = {51, 102, 153, 204};
    float const floats[4] = {0.2f, 0.4f, 0.6f, 0.8f};
    uint32_t const packed = 205u | 409u << 10 | 614u << 20 | 2u << 30;

    struct Case {
        ColorFormat format;
        const void* data;
        Pixel expected;
    };
    for (auto const& test : std::vector<Case>{
             {ColorFormat::R8, bytes, {{51, 0, 0, 255}}},
             {ColorFormat::RG8, bytes, {{51, 102, 0, 255}}},
             {ColorFormat::RGB8, bytes, {{51, 102, 153, 255}}},
             {ColorFormat::RGBA8, bytes, {{51, 102, 153, 204}}},
             {ColorFormat::BGRA8, bytes, {{153, 102, 51, 204}}},
             {ColorFormat::RGB10A2, &packed, {{51, 102, 153, 170}}},
             {ColorFormat::R16F, floats, {{51, 0, 0, 255}}},
             {ColorFormat::RG16F, floats, {{51, 102, 0, 255}}},
             {ColorFormat::RGBA16F, floats, {{51, 102, 153, 204}}},
             {ColorFormat::RGBA32F, floats, {{51, 102, 153, 204}}}})
    {
        Texture const texture("test", test.data, TextureType::Texture2D, 1, 1, 0, test.format, false);
        DrawTexture(texture);
        EXPECT_TRUE(Near(At(Read(), 5, 5), test.expected)) << "format " << static_cast<int>(test.format);
    }
}

TEST_F(D3D11GraphicsTest, FirstTextureRowIsTheBottom)
{
    // Three bytes per pixel and an odd width, without padding.
    uint8_t const data[] = {255, 0, 0, 0, 255, 0, 0, 0, 255,
                            10, 10, 10, 20, 20, 20, 30, 30, 30};
    Texture const texture("test", data, TextureType::Texture2D, 3, 2, 0, ColorFormat::RGB8, false);
    texture.SetSampling(TextureWrap::ClampToEdge, TextureFilter::Nearest);
    DrawTexture(texture);

    auto const pixels = Read();
    EXPECT_TRUE(Near(At(pixels, 1, Height - 1), {{255, 0, 0, 255}}));
    EXPECT_TRUE(Near(At(pixels, Width / 2, Height - 1), {{0, 255, 0, 255}}));
    EXPECT_TRUE(Near(At(pixels, Width - 1, Height - 1), {{0, 0, 255, 255}}));
    EXPECT_TRUE(Near(At(pixels, 1, 0), {{10, 10, 10, 255}}));
    EXPECT_TRUE(Near(At(pixels, Width - 1, 0), {{30, 30, 30, 255}}));
}

TEST_F(D3D11GraphicsTest, UpdatesPartOfATexture)
{
    std::vector<uint8_t> const black(4 * 4 * 3, 0);
    Texture const texture("test", black.data(), TextureType::Texture2D, 4, 4, 0, ColorFormat::RGB8, false);
    texture.SetSampling(TextureWrap::ClampToEdge, TextureFilter::Nearest);
    uint8_t const data[] = {255, 0, 0, 0, 255, 0};
    texture.UpdateRegion(1, 3, 2, 1, data);
    texture.UpdateRegion(3, 3, 2, 1, data); // Doesn't fit
    DrawTexture(texture);

    auto const pixels = Read();
    EXPECT_EQ(CountNotBlack(pixels), 2 * (Width / 4) * (Height / 4));
    EXPECT_TRUE(Near(At(pixels, 9, 0), {{255, 0, 0, 255}}));
    EXPECT_TRUE(Near(At(pixels, 17, 0), {{0, 255, 0, 255}}));
}

TEST_F(D3D11GraphicsTest, SamplersReplaceTheTextureSettings)
{
    uint8_t const data[] = {0, 0, 0, 255, 200, 200, 200, 255};
    Texture const texture("test", data, TextureType::Texture2D, 2, 1, 0, ColorFormat::RGBA8, false);

    texture.SetSampling(TextureWrap::Repeat, TextureFilter::Nearest);
    DrawTexture(texture, {}, 2.0f);
    auto pixels = Read();
    EXPECT_TRUE(Near(At(pixels, 1, 5), {{0, 0, 0, 255}}));
    EXPECT_TRUE(Near(At(pixels, 9, 5), {{200, 200, 200, 255}}));
    EXPECT_TRUE(Near(At(pixels, 17, 5), {{0, 0, 0, 255}}));

    auto const clamp = std::make_shared<Sampler>(TextureWrap::ClampToEdge, TextureFilter::Nearest);
    DrawTexture(texture, clamp, 2.0f);
    pixels = Read();
    EXPECT_TRUE(Near(At(pixels, 1, 5), {{0, 0, 0, 255}}));
    EXPECT_TRUE(Near(At(pixels, 17, 5), {{200, 200, 200, 255}}));

    auto const linear = std::make_shared<Sampler>(TextureWrap::ClampToEdge, TextureFilter::Linear);
    DrawTexture(texture, linear);
    pixels = Read();
    EXPECT_TRUE(Near(At(pixels, 0, 5), {{0, 0, 0, 255}}));
    EXPECT_TRUE(Near(At(pixels, 16, 5), {{106, 106, 106, 255}}, 3));
    EXPECT_TRUE(Near(At(pixels, 31, 5), {{200, 200, 200, 255}}));
}

TEST_F(D3D11GraphicsTest, Mipmaps)
{
    std::vector<uint8_t> data(256 * 256);
    for (size_t index = 0; index < data.size(); index++)
    {
        data[index] = (index % 256) % 2 == 0 ? 0 : 200;
    }
    Texture const texture("test", data.data(), TextureType::Texture2D, 256, 256, 0, ColorFormat::R8, false);
    auto const linear = std::make_shared<Sampler>(TextureWrap::Repeat, TextureFilter::LinearMipmap);
    auto const nearest = std::make_shared<Sampler>(TextureWrap::Repeat, TextureFilter::Nearest);

    texture.GenerateMipmaps();
    DrawTexture(texture, linear);
    EXPECT_TRUE(Near(At(Read(), 7, 7), {{100, 0, 0, 255}}, 2));

    // The first level is kept.
    DrawTexture(texture, nearest);
    auto const color = At(Read(), 7, 7)[0];
    EXPECT_TRUE(color == 0 || color == 200) << color;

    // Changed contents need new mipmaps.
    std::vector<uint8_t> const white(256 * 256, 255);
    texture.UpdateRegion(0, 0, 256, 256, white.data());
    texture.GenerateMipmaps();
    DrawTexture(texture, linear);
    EXPECT_TRUE(Near(At(Read(), 7, 7), {{255, 0, 0, 255}}));

    texture.UpdateRegion(0, 0, 256, 256, std::vector<uint8_t>(256 * 256, 0).data());
    texture.DisableMipmaps();
    DrawTexture(texture, linear);
    EXPECT_TRUE(Near(At(Read(), 7, 7), {{0, 0, 0, 255}}));
}

TEST_F(D3D11GraphicsTest, VolumeTextures)
{
    // Eight layers of 2x2 pixels, each with another color.
    std::vector<uint8_t> data;
    for (int layer = 0; layer < 8; layer++)
    {
        for (int pixel = 0; pixel < 4; pixel++)
        {
            data.insert(data.end(), {0, static_cast<uint8_t>(layer * 30), 255, 255});
        }
    }
    Texture const texture("test", data.data(), TextureType::Texture3D, 2, 2, 8, ColorFormat::BGRA8, false);

    Shader shader;
    shader.CompileProgram("float4 main(uint id : SV_VertexID) : SV_Position { return ClipPosition(float4(id == 1 ? 3.0 : -1.0, id == 2 ? 3.0 : -1.0, 0.0, 1.0)); }",
                          "Texture3D volume; SamplerState volume_state; float layer;"
                          "float4 main() : SV_Target { return volume.Sample(volume_state, float3(0.5, 0.5, layer)); }");
    shader.Bind();
    shader.SetUniformInt("volume", 1);
    for (int layer = 0; layer < 8; layer++)
    {
        shader.SetUniformFloat("layer", (static_cast<float>(layer) + 0.5f) / 8.0f);
        texture.Bind(1);
        m_graphics->Draw(PrimitiveType::Triangles, 0, 3);
        EXPECT_TRUE(Near(At(Read(), 5, 5), {{255, layer * 30, 0, 255}}));
    }

    // The third coordinate repeats, even if the others don't.
    auto const clamp = std::make_shared<Sampler>(TextureWrap::ClampToEdge, TextureFilter::Nearest);
    texture.Bind(1, clamp);
    shader.SetUniformFloat("layer", 1.0f + 2.5f / 8.0f);
    m_graphics->Draw(PrimitiveType::Triangles, 0, 3);
    EXPECT_TRUE(Near(At(Read(), 5, 5), {{255, 60, 0, 255}}));
}

TEST_F(D3D11GraphicsTest, MissingTexturesAreOpaqueBlack)
{
    Texture const empty("test", 0, TextureType::Texture2D, 0, 0, false, false);
    m_graphics->Clear(1.0f, 1.0f, 1.0f, 0.0f);
    DrawTexture(empty);
    EXPECT_TRUE(Near(At(Read(), 5, 5), {{0, 0, 0, 255}}));
}

TEST_F(D3D11GraphicsTest, NewTexturesAreBlack)
{
    Framebuffer framebuffer;
    framebuffer.CreateColorAttachment(0, 0, ColorFormat::RGB8);
    framebuffer.CreateColorAttachment(0, 1, ColorFormat::RGBA8);
    framebuffer.SetSize(8, 8);

    DrawTexture(*framebuffer.GetColorAttachmentTexture(0, 0));
    EXPECT_TRUE(Near(At(Read(), 5, 5), {{0, 0, 0, 255}}));
    DrawTexture(*framebuffer.GetColorAttachmentTexture(0, 1));
    EXPECT_TRUE(Near(At(Read(), 5, 5), {{0, 0, 0, 0}}));
}

TEST_F(D3D11GraphicsTest, TexturesWithoutAlphaStayOpaque)
{
    Framebuffer framebuffer;
    framebuffer.CreateColorAttachment(0, 0, ColorFormat::RGB8);
    framebuffer.SetSize(Width, Height);
    framebuffer.Bind(0);

    m_graphics->Clear(0.2f, 0.2f, 0.2f, 0.0f);
    DrawRectangle(-1.0f, -1.0f, 0.0f, 1.0f, {0.4f, 0.4f, 0.4f, 0.25f});

    // Reading the alpha of the destination gives 1.
    m_graphics->SetBlending(true);
    m_graphics->SetBlendFunction(BlendFunction::DestinationAlpha, BlendFunction::Zero);
    DrawRectangle(-1.0f, 0.0f, 0.0f, 1.0f, {0.6f, 0.6f, 0.6f, 0.0f});
    m_graphics->SetBlending(false);
    Framebuffer::Unbind();

    DrawTexture(*framebuffer.GetColorAttachmentTexture(0, 0));
    auto const pixels = Read();
    EXPECT_TRUE(Near(At(pixels, 20, 5), {{51, 51, 51, 255}}));
    EXPECT_TRUE(Near(At(pixels, 5, 20), {{102, 102, 102, 255}}));
    EXPECT_TRUE(Near(At(pixels, 5, 5), {{153, 153, 153, 255}}));
}

TEST_F(D3D11GraphicsTest, BlendFunctions)
{
    std::array<float, 4> const source{{0.8f, 0.4f, 0.2f, 0.6f}};
    std::array<float, 4> const destination{{0.2f, 0.6f, 1.0f, 0.4f}};

    auto const factor = [&](BlendFunction function, size_t channel) -> float {
        switch (function)
        {
            case BlendFunction::Zero:
                return 0.0f;
            case BlendFunction::One:
                return 1.0f;
            case BlendFunction::SourceColor:
                return source[channel];
            case BlendFunction::OneMinusSourceColor:
                return 1.0f - source[channel];
            case BlendFunction::DestinationColor:
                return destination[channel];
            case BlendFunction::OneMinusDestinationColor:
                return 1.0f - destination[channel];
            case BlendFunction::SourceAlpha:
                return source[3];
            case BlendFunction::OneMinusSourceAlpha:
                return 1.0f - source[3];
            case BlendFunction::DestinationAlpha:
                return destination[3];
            case BlendFunction::OneMinusDestinationAlpha:
                return 1.0f - destination[3];
            default:
                return channel == 3 ? 1.0f : std::min(source[3], 1.0f - destination[3]);
        }
    };

    std::vector<BlendFunction> const functions{
        BlendFunction::Zero, BlendFunction::One, BlendFunction::SourceColor, BlendFunction::OneMinusSourceColor,
        BlendFunction::DestinationColor, BlendFunction::OneMinusDestinationColor, BlendFunction::SourceAlpha,
        BlendFunction::OneMinusSourceAlpha, BlendFunction::DestinationAlpha, BlendFunction::OneMinusDestinationAlpha,
        BlendFunction::SourceAlphaSaturate};

    m_graphics->SetBlending(true);
    for (auto const sourceFunction : functions)
    {
        for (auto const destinationFunction : functions)
        {
            m_graphics->Clear(destination[0], destination[1], destination[2], destination[3]);
            m_graphics->SetBlendFunction(sourceFunction, destinationFunction);
            DrawRectangle(-1.0f, -1.0f, 1.0f, 1.0f, {source[0], source[1], source[2], source[3]});

            Pixel expected{};
            for (size_t channel = 0; channel < 4; channel++)
            {
                auto const value = source[channel] * factor(sourceFunction, channel) + destination[channel] * factor(destinationFunction, channel);
                expected[channel] = static_cast<int>(std::lround(std::min(value, 1.0f) * 255.0f));
            }
            EXPECT_TRUE(Near(At(Read(), 5, 5), expected, 2)) << static_cast<int>(sourceFunction) << " " << static_cast<int>(destinationFunction);
        }
    }

    // Separate functions for alpha
    m_graphics->Clear(destination[0], destination[1], destination[2], destination[3]);
    m_graphics->SetBlendFunction(BlendFunction::Zero, BlendFunction::One, BlendFunction::One, BlendFunction::Zero);
    DrawRectangle(-1.0f, -1.0f, 1.0f, 1.0f, {source[0], source[1], source[2], source[3]});
    EXPECT_TRUE(Near(At(Read(), 5, 5), {{51, 153, 255, 153}}));
}

TEST_F(D3D11GraphicsTest, Shapes)
{
    Color const white{1.0f, 1.0f, 1.0f, 1.0f};
    auto const count = [&](Mesh::PrimitiveType type, const std::vector<Point>& points, const std::vector<uint32_t>& indices = {}) {
        m_graphics->Clear(0.0f, 0.0f, 0.0f, 1.0f);
        DrawShape(type, points, white, indices);
        return CountNotBlack(Read());
    };

    // Uses the centers of the pixels at 8, 23 and 6, 17.
    auto const x = [](int pixel) { return (static_cast<float>(pixel) + 0.5f) / Width * 2.0f - 1.0f; };
    auto const y = [](int pixel) { return (static_cast<float>(pixel) + 0.5f) / Height * 2.0f - 1.0f; };
    std::vector<Point> const corners{{x(8), y(6)}, {x(23), y(6)}, {x(23), y(17)}, {x(8), y(17)}};

    EXPECT_EQ(count(Mesh::PrimitiveType::Points, corners), 4);
    EXPECT_EQ(count(Mesh::PrimitiveType::LineLoop, corners), 2 * (15 + 11));
    EXPECT_EQ(count(Mesh::PrimitiveType::LineLoop, corners, {0, 1, 2}), count(Mesh::PrimitiveType::LineStrip, corners, {0, 1, 2, 0}));
    EXPECT_NEAR(count(Mesh::PrimitiveType::Lines, corners), 2 * 15, 1);
    EXPECT_NEAR(count(Mesh::PrimitiveType::LineStrip, corners), 15 + 11 + 15, 1);

    std::vector<Point> const area{{-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f}};
    int const areaSize = Width / 2 * Height / 2;
    EXPECT_EQ(count(Mesh::PrimitiveType::TriangleFan, area), areaSize);
    EXPECT_EQ(count(Mesh::PrimitiveType::TriangleStrip, area, {0, 1, 3, 2}), areaSize);
    EXPECT_EQ(count(Mesh::PrimitiveType::Triangles, area, {0, 1, 2, 2, 3, 0}), areaSize);
    EXPECT_NEAR(count(Mesh::PrimitiveType::Triangles, area, {0, 1, 2}), areaSize / 2, Width);

    // Not enough vertices
    EXPECT_EQ(count(Mesh::PrimitiveType::TriangleFan, {{0.0f, 0.0f}, {1.0f, 1.0f}}), 0);
    EXPECT_EQ(count(Mesh::PrimitiveType::LineLoop, {{0.0f, 0.0f}}), 0);
}

TEST_F(D3D11GraphicsTest, DrawsPartOfTheVertices)
{
    DrawRectangle(0.0f, 0.0f, 0.0f, 0.0f, {}); // Creates the shader
    m_graphics->Clear(0.0f, 0.0f, 0.0f, 1.0f);

    Mesh mesh(VertexBufferUsage::StreamDraw, false, false);
    mesh.SetVertexCount(4);
    mesh.Vertices().Set({{-0.9f, 0.05f}, {-0.4f, 0.05f}, {0.1f, 0.05f}, {0.6f, 0.05f}});
    mesh.Update();
    m_graphics->SetVertexAttributeValue(1, 0.0f, 1.0f, 0.0f, 1.0f);
    m_colorShader->Bind();
    mesh.DrawPoints(1, 2);

    auto const pixels = Read();
    EXPECT_EQ(CountNotBlack(pixels), 2);
    EXPECT_TRUE(Near(At(pixels, 9, Height / 2 - 1), {{0, 255, 0, 255}}));
    EXPECT_TRUE(Near(At(pixels, 17, Height / 2 - 1), {{0, 255, 0, 255}}));
}

TEST_F(D3D11GraphicsTest, MeshesCanChangeTheirSize)
{
    DrawRectangle(0.0f, 0.0f, 0.0f, 0.0f, {});
    m_colorShader->Bind();
    m_graphics->SetVertexAttributeValue(1, 1.0f, 1.0f, 1.0f, 1.0f);

    Mesh mesh(VertexBufferUsage::StreamDraw, false, false);
    mesh.SetRenderPrimitiveType(Mesh::PrimitiveType::Points);
    for (int const size : {3, 200, 7, 500, 32, 32, 1})
    {
        std::vector<Point> points(size);
        for (int index = 0; index < size; index++)
        {
            points[index] = {(static_cast<float>(index % Width) + 0.5f) / Width * 2.0f - 1.0f,
                             (static_cast<float>(index / Width) + 0.5f) / Height * 2.0f - 1.0f};
        }
        mesh.Vertices().Set(points);
        mesh.Indices().Resize(size);
        mesh.Indices().MakeContinuous();
        mesh.Update();

        m_graphics->Clear(0.0f, 0.0f, 0.0f, 1.0f);
        mesh.Draw();
        EXPECT_EQ(CountNotBlack(Read()), size);
    }
}

TEST_F(D3D11GraphicsTest, SeveralTargetsAndMasks)
{
    Framebuffer framebuffer;
    framebuffer.CreateColorAttachment(0, 0);
    framebuffer.CreateColorAttachment(0, 1);
    framebuffer.SetSize(Width, Height);
    framebuffer.Bind(0);

    Shader shader;
    shader.CompileProgram("float4 main(uint id : SV_VertexID) : SV_Position { return ClipPosition(float4(id == 1 ? 3.0 : -1.0, id == 2 ? 3.0 : -1.0, 0.0, 1.0)); }",
                          "float4 first, second;"
                          "void main(out float4 a : SV_Target0, out float4 b : SV_Target1) { a = first; b = second; }");
    auto const draw = [&](const glm::vec4& first, const glm::vec4& second) {
        shader.Bind();
        shader.SetUniformFloat4("first", first);
        shader.SetUniformFloat4("second", second);
        m_graphics->Draw(PrimitiveType::Triangles, 0, 3);
    };

    draw({1.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f, 1.0f});
    framebuffer.MaskDrawBuffer(1, true);
    draw({0.0f, 0.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 1.0f, 1.0f});
    m_graphics->Clear(1.0f, 1.0f, 0.0f, 1.0f);
    framebuffer.MaskDrawBuffer(1, false);
    Framebuffer::Unbind();

    DrawTexture(*framebuffer.GetColorAttachmentTexture(0, 0));
    EXPECT_TRUE(Near(At(Read(), 5, 5), {{255, 255, 0, 255}}));
    DrawTexture(*framebuffer.GetColorAttachmentTexture(0, 1));
    EXPECT_TRUE(Near(At(Read(), 5, 5), {{0, 255, 0, 255}}));
}

TEST_F(D3D11GraphicsTest, Uniforms)
{
    // Matrices keep their columns, and the values of both shaders are set.
    Shader shader;
    shader.CompileProgram("float scale; float4 main(uint id : SV_VertexID) : SV_Position { return ClipPosition(float4(id == 1 ? 3.0 : -1.0, id == 2 ? 3.0 : -1.0, 0.0, scale)); }",
                          "float4x3 narrow; float4x4 wide; int number; int4 numbers; bool enabled; float scale; float initial = 0.25; float2 pair;"
                          "float4 main() : SV_Target {"
                          "  float4 a = mul(narrow, float3(0, 1, 0));"
                          "  float4 b = mul(wide, float4(0, 0, 0, 1));"
                          "  return enabled ? float4(a.w, b.x, number * 0.1 + numbers.z * 0.1, scale * initial + pair.y) : 0; }");
    shader.Bind();
    glm::mat3x4 matrix3x4(0.0f);
    matrix3x4[1][3] = 0.2f;
    glm::mat4x4 matrix4x4(0.0f);
    matrix4x4[3][0] = 0.4f;
    shader.SetUniformMat3x4("narrow", matrix3x4);
    shader.SetUniformMat4x4("wide", matrix4x4);
    shader.SetUniformInt("number", 2);
    shader.SetUniformInt4("numbers", {0, 0, 4, 0});
    shader.SetUniformInt("enabled", 1);
    shader.SetUniformFloat("scale", 1.0f);
    shader.SetUniformFloat2("pair", {9.0f, 0.55f});
    shader.SetUniformInt("scale", 7);   // Has another type
    shader.SetUniformFloat("none", 1.0f); // Doesn't exist
    m_graphics->Draw(PrimitiveType::Triangles, 0, 3);
    EXPECT_TRUE(Near(At(Read(), 5, 5), {{51, 102, 153, 204}}));
}

TEST_F(D3D11GraphicsTest, ShaderErrorsAreReported)
{
    Shader shader;
    std::string message;
    EXPECT_FALSE(shader.Validate(message));
    EXPECT_FALSE(message.empty());

    std::string const vertexShader{"float4 main() : SV_Position { return 0; }"};
    std::string const fragmentShader{"float4 main() : SV_Target { return 1; }"};
    try
    {
        shader.CompileProgram(vertexShader, "\nfloat4 main() : SV_Target { return unknown; }");
        FAIL();
    }
    catch (const ShaderException& exception)
    {
        EXPECT_NE(exception.message().find("fragment"), std::string::npos);
        EXPECT_NE(exception.message().find("unknown"), std::string::npos);
    }
    EXPECT_THROW(shader.CompileProgram("nonsense", fragmentShader), ShaderException);
    EXPECT_THROW(shader.CompileProgram("float4 main(float4 p : POSITION) : SV_Position { return p; }", fragmentShader), ShaderException);

    shader.CompileProgram(vertexShader, fragmentShader);
    EXPECT_TRUE(shader.Validate(message));

    // Drawing without a program does nothing.
    Shader::Unbind();
    m_graphics->Clear(0.0f, 0.0f, 0.0f, 1.0f);
    m_graphics->Draw(PrimitiveType::Triangles, 0, 3);
    EXPECT_EQ(CountNotBlack(Read()), 0);
}

TEST_F(D3D11GraphicsTest, DeletedObjectsAreNotUsed)
{
    uint8_t const white[4] = {255, 255, 255, 255};
    auto texture = std::make_unique<Texture>("test", white, TextureType::Texture2D, 1, 1, 0, ColorFormat::RGBA8, false);
    DrawTexture(*texture);
    EXPECT_TRUE(Near(At(Read(), 5, 5), {{255, 255, 255, 255}}));

    texture->Bind(3);
    texture.reset();
    m_graphics->Draw(PrimitiveType::Triangles, 0, 3);
    m_graphics->DrawIndexed(PrimitiveType::Triangles, 3);

    uint32_t framebuffer{};
    m_graphics->CreateFramebuffers(1, &framebuffer);
    m_graphics->BindFramebuffer(FramebufferTarget::ReadAndDraw, framebuffer);
    EXPECT_EQ(m_graphics->BoundFramebuffer(FramebufferTarget::Read), framebuffer);
    m_graphics->AttachTexture(AttachmentPoint::Color0, 12345);
    m_graphics->Clear(0.0f, 0.0f, 0.0f, 0.0f);
    m_graphics->Draw(PrimitiveType::Triangles, 0, 3);
    m_graphics->DeleteFramebuffers(1, &framebuffer);
    EXPECT_EQ(m_graphics->BoundFramebuffer(FramebufferTarget::Draw), 0u);
}

TEST_F(D3D11GraphicsTest, CopiesTextures)
{
    uint8_t const data[] = {255, 0, 0, 255, 0, 255, 0, 255,
                            0, 0, 255, 255, 255, 255, 255, 255};
    auto const texture = std::make_shared<Texture>("test", data, TextureType::Texture2D, 2, 2, 0, ColorFormat::RGBA8, false);
    CopyTexture copy;

    auto const expectCorners = [&](const Pixel& topLeft, const Pixel& topRight, const Pixel& bottomLeft, const Pixel& bottomRight) {
        auto const pixels = Read();
        EXPECT_TRUE(Near(At(pixels, 0, 0), topLeft));
        EXPECT_TRUE(Near(At(pixels, Width - 1, 0), topRight));
        EXPECT_TRUE(Near(At(pixels, 0, Height - 1), bottomLeft));
        EXPECT_TRUE(Near(At(pixels, Width - 1, Height - 1), bottomRight));
    };
    Pixel const red{{255, 0, 0, 255}};
    Pixel const green{{0, 255, 0, 255}};
    Pixel const blue{{0, 0, 255, 255}};
    Pixel const white{{255, 255, 255, 255}};

    copy.Draw(*m_shaderCache, texture, false, false);
    expectCorners(blue, white, red, green);
    copy.Draw(*m_shaderCache, texture, true, false);
    expectCorners(red, green, blue, white);
    copy.Draw(*m_shaderCache, texture, false, true);
    expectCorners(white, blue, green, red);

    // Into its own texture
    m_graphics->SetViewport(0, 0, 2, 2);
    copy.Draw(*m_shaderCache, texture, nullptr, true, true);
    m_graphics->SetViewport(0, 0, Width, Height);
    CopyTexture output;
    output.Draw(*m_shaderCache, copy.Texture(), false, false);
    expectCorners(green, red, white, blue);
}

TEST_F(D3D11GraphicsTest, DrawsTouches)
{
    TouchRenderer touches;
    touches.AddTouch(1, 0.5f, 0.5f, 0.5f, 1.0f); // Green
    Audio::FrameAudioData audioData{};
    RenderContext renderContext;
    renderContext.viewportSizeX = Width;
    renderContext.viewportSizeY = Height;
    renderContext.shaderCache = m_shaderCache.get();

    m_graphics->Clear(0.0f, 0.0f, 0.0f, 1.0f);
    touches.Draw(audioData, renderContext);

    auto const pixels = Read();
    EXPECT_GT(CountNotBlack(pixels), 3);
    for (auto const& pixel : pixels)
    {
        EXPECT_TRUE(pixel[0] == 0 && pixel[2] == 0);
    }
}
