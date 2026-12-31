#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <ProjectMCWrapper.hpp>
#include <Renderer/D3D11/D3D11Device.hpp>
#include <Renderer/RendererSelector.hpp>
#ifndef USE_GLES
#include <Renderer/OpenGL/OpenGLWindow.hpp>
#endif

#include <projectM-4/projectM.h>

#include <gtest/gtest.h>

#include <d3d11on12.h>
#include <d3d12.h>

#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace libprojectM;
using namespace libprojectM::Renderer;
using Microsoft::WRL::ComPtr;

namespace {

using Pixel = std::array<int, 4>;

constexpr int Width = 32;
constexpr int Height = 24;

/// A preset with a single color, or a color for each pixel.
auto MakePreset(const std::string& color) -> std::string
{
    return "MILKDROP_PRESET_VERSION=201\nPSVERSION=2\nPSVERSION_WARP=2\nPSVERSION_COMP=2\n[preset00]\n"
           "fWaveAlpha=0\nper_frame_1=wave_a=0;\n"
           "warp_1=`shader_body\nwarp_2=`{\nwarp_3=`ret = 0;\nwarp_4=`}\n"
           "comp_1=`shader_body\ncomp_2=`{\ncomp_3=`ret = " +
           color + ";\ncomp_4=`}\n";
}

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

/// Creates a software device.
auto CreateDevice(bool debug = false) -> ComPtr<ID3D11Device>
{
    ComPtr<ID3D11Device> device;
    auto const level = D3D_FEATURE_LEVEL_11_0;
    D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, debug ? D3D11_CREATE_DEVICE_DEBUG : 0, &level, 1,
                      D3D11_SDK_VERSION, &device, nullptr, nullptr);
    return device;
}

/// Counts the failed presets.
void CountFailure(const char*, const char*, void* count)
{
    ++*static_cast<int*>(count);
}

/// The render target of an application.
struct Target {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11RenderTargetView> view;

    explicit Target(ID3D11Device* targetDevice, DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM,
                    DXGI_FORMAT viewFormat = DXGI_FORMAT_UNKNOWN, int width = Width, int height = Height)
        : device(targetDevice)
    {
        device->GetImmediateContext(&context);
        D3D11_TEXTURE2D_DESC description{};
        description.Width = width;
        description.Height = height;
        description.MipLevels = 1;
        description.ArraySize = 1;
        description.Format = format;
        description.SampleDesc.Count = 1;
        description.BindFlags = D3D11_BIND_RENDER_TARGET;
        device->CreateTexture2D(&description, nullptr, &texture);
        if (texture)
        {
            D3D11_RENDER_TARGET_VIEW_DESC viewDescription{};
            viewDescription.Format = viewFormat;
            viewDescription.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
            device->CreateRenderTargetView(texture.Get(), viewFormat == DXGI_FORMAT_UNKNOWN ? nullptr : &viewDescription, &view);
        }
    }

    /// Returns the first four bytes of a pixel, counted from the top left corner.
    auto At(int x, int y) const -> Pixel
    {
        D3D11_TEXTURE2D_DESC description;
        texture->GetDesc(&description);
        description.Usage = D3D11_USAGE_STAGING;
        description.BindFlags = 0;
        description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ComPtr<ID3D11Texture2D> copy;
        device->CreateTexture2D(&description, nullptr, &copy);
        context->CopyResource(copy.Get(), texture.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context->Map(copy.Get(), 0, D3D11_MAP_READ, 0, &mapped)))
        {
            return {{-1, -1, -1, -1}};
        }
        auto const* const pixel = static_cast<const uint8_t*>(mapped.pData) + static_cast<size_t>(y) * mapped.RowPitch + static_cast<size_t>(x) * 4;
        Pixel const result{{pixel[0], pixel[1], pixel[2], pixel[3]}};
        context->Unmap(copy.Get(), 0);
        return result;
    }
};

/// Deletes the instance at the end of a test.
struct Instance {
    projectm_handle handle{};
    int failures{};

    explicit Instance(projectm_handle newHandle)
        : handle(newHandle)
    {
        if (handle != nullptr)
        {
            projectm_set_window_size(handle, Width, Height);
            projectm_set_preset_locked(handle, true);
            projectm_set_preset_switch_failed_event_callback(handle, CountFailure, &failures);
        }
    }

    ~Instance()
    {
        projectm_destroy(handle);
    }

    Instance(const Instance&) = delete;
    auto operator=(const Instance&) -> Instance& = delete;

    void Load(const std::string& color) const
    {
        projectm_load_preset_data(handle, MakePreset(color).c_str(), false);
    }
};

/// A device that only exists on paper.
class TestDevice : public GraphicsDevice
{
public:
    auto IsLost() -> bool override
    {
        return false;
    }

protected:
    auto GetGraphics() -> Graphics* override
    {
        return nullptr;
    }

    void Activate() override
    {
    }

    void Deactivate() override
    {
    }
};

/// A real window device that can be lost at any time.
template<class Base>
class LosableDevice : public Base
{
public:
    template<class... Arguments>
    explicit LosableDevice(std::shared_ptr<bool> lost, Arguments&&... arguments)
        : Base(std::forward<Arguments>(arguments)...)
        , m_lost(std::move(lost))
    {
    }

    auto IsLost() -> bool override
    {
        return *m_lost || Base::IsLost();
    }

private:
    std::shared_ptr<bool> m_lost;
};

} // namespace

// Selecting a renderer

class RendererSelectorTest : public ::testing::Test
{
protected:
    auto Create(RendererType type) -> RendererSelector
    {
        return RendererSelector([this](RendererType wanted) -> std::unique_ptr<GraphicsDevice> {
            m_tried.push_back(wanted);
            for (auto const broken : m_broken)
            {
                if (broken == wanted)
                {
                    throw std::runtime_error("broken");
                }
            }
            return std::make_unique<TestDevice>();
        },
                                type, [this]() { return m_now; });
    }

    /// Selects a renderer and returns it, or Automatic if there is none.
    auto Select(RendererSelector& selector) -> RendererType
    {
        m_tried.clear();
        auto const device = selector.Select([](GraphicsDevice&) {});
        EXPECT_EQ(device != nullptr, selector.Current() != RendererType::Automatic);
        return selector.Current();
    }

    using Types = std::vector<RendererType>;

    Types m_tried;
    Types m_broken;
    RendererSelector::TimePoint m_now{std::chrono::hours(1)};
};

TEST_F(RendererSelectorTest, UsesTheFirstOneThatWorks)
{
    auto selector = Create(RendererType::Automatic);
    EXPECT_EQ(Select(selector), RendererType::D3D11);

    m_broken = {RendererType::D3D11};
    auto second = Create(RendererType::Automatic);
    EXPECT_EQ(Select(second), RendererType::OpenGL);

    m_broken = {RendererType::D3D11, RendererType::OpenGL};
    auto third = Create(RendererType::Automatic);
    EXPECT_EQ(Select(third), RendererType::D3D11Software);
    EXPECT_EQ(m_tried, (Types{RendererType::D3D11, RendererType::OpenGL, RendererType::D3D11Software}));
}

TEST_F(RendererSelectorTest, UsesTheNextOneIfTheSetupFails)
{
    auto selector = Create(RendererType::Automatic);
    int setups{0};
    auto const device = selector.Select([&setups](GraphicsDevice&) {
        if (++setups == 1)
        {
            throw std::runtime_error("shader");
        }
    });
    EXPECT_NE(device, nullptr);
    EXPECT_EQ(selector.Current(), RendererType::OpenGL);
}

TEST_F(RendererSelectorTest, ChangesAfterTheSecondLossWithinAMinute)
{
    auto selector = Create(RendererType::Automatic);
    EXPECT_EQ(Select(selector), RendererType::D3D11);

    // Any call after a successful one means that the device was lost.
    m_now += std::chrono::hours(1);
    EXPECT_EQ(Select(selector), RendererType::D3D11);
    m_now += std::chrono::seconds(61);
    EXPECT_EQ(Select(selector), RendererType::D3D11);
    m_now += std::chrono::seconds(59);
    EXPECT_EQ(Select(selector), RendererType::OpenGL);
}

TEST_F(RendererSelectorTest, NeverUsesAnotherOneIfOneWasChosen)
{
    auto selector = Create(RendererType::D3D11);
    EXPECT_EQ(Select(selector), RendererType::D3D11);
    EXPECT_EQ(Select(selector), RendererType::D3D11);
    EXPECT_EQ(Select(selector), RendererType::D3D11);

    m_broken = {RendererType::D3D11};
    EXPECT_EQ(Select(selector), RendererType::Automatic);
    EXPECT_EQ(m_tried, Types{RendererType::D3D11});
}

TEST_F(RendererSelectorTest, WaitsBeforeTryingAgain)
{
    m_broken = {RendererType::D3D11, RendererType::OpenGL, RendererType::D3D11Software};
    auto selector = Create(RendererType::Automatic);
    EXPECT_EQ(Select(selector), RendererType::Automatic);
    EXPECT_EQ(m_tried.size(), 3u);

    m_broken.clear();
    m_now += std::chrono::milliseconds(900);
    EXPECT_EQ(Select(selector), RendererType::Automatic);
    EXPECT_TRUE(m_tried.empty());

    m_now += std::chrono::milliseconds(200);
    EXPECT_EQ(Select(selector), RendererType::D3D11);
}

// The application's device

class D3D11DeviceTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_device = CreateDevice(true);
        if (m_device)
        {
            m_device.As(&m_messages);
        }
        else
        {
            m_device = CreateDevice();
        }
        if (!m_device)
        {
            GTEST_SKIP() << "Direct3D 11 is not available.";
        }
        m_device->GetImmediateContext(&m_context);
    }

    void TearDown() override
    {
        for (UINT64 index = 0; m_messages && index < m_messages->GetNumStoredMessages(); index++)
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

    ComPtr<ID3D11Device> m_device;
    ComPtr<ID3D11DeviceContext> m_context;
    ComPtr<ID3D11InfoQueue> m_messages;
};

TEST_F(D3D11DeviceTest, DrawsIntoTheTarget)
{
    Instance const instance(projectm_create_with_d3d11_device(m_device.Get()));
    ASSERT_NE(instance.handle, nullptr);
    EXPECT_EQ(projectm_get_renderer(instance.handle), PROJECTM_RENDERER_D3D11);

    Target const target(m_device.Get());
    instance.Load("float3(1, 0.4, 0)");
    EXPECT_TRUE(projectm_d3d11_render_frame(instance.handle, target.view.Get()));
    EXPECT_TRUE(Near(target.At(3, 3), {{255, 102, 0, 255}}));

    // The top of the image is the top row of the texture.
    instance.Load("uv.y < 0.5 ? float3(1, 1, 1) : float3(0, 0, 1)");
    EXPECT_TRUE(projectm_d3d11_render_frame(instance.handle, target.view.Get()));
    EXPECT_TRUE(Near(target.At(3, 3), {{255, 255, 255, 255}}));
    EXPECT_TRUE(Near(target.At(3, Height - 3), {{0, 0, 255, 255}}));
    EXPECT_EQ(instance.failures, 0);

    // These belong to other kinds of instances, and do nothing.
    projectm_opengl_render_frame(instance.handle);
    projectm_opengl_burn_texture(instance.handle, 1, 0, 0, 10, 10);
    EXPECT_FALSE(projectm_window_render_frame(instance.handle));
    EXPECT_FALSE(projectm_window_present(instance.handle, false));
}

TEST_F(D3D11DeviceTest, RefusesUnusableDevicesAndTargets)
{
    EXPECT_EQ(projectm_create_with_d3d11_device(nullptr), nullptr);

    ComPtr<ID3D11Device> oldDevice;
    auto const level = D3D_FEATURE_LEVEL_10_0;
    D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, &level, 1, D3D11_SDK_VERSION, &oldDevice, nullptr, nullptr);
    ASSERT_NE(oldDevice, nullptr);
    EXPECT_EQ(projectm_create_with_d3d11_device(oldDevice.Get()), nullptr);

    Instance const instance(projectm_create_with_d3d11_device(m_device.Get()));
    ASSERT_NE(instance.handle, nullptr);
    EXPECT_FALSE(projectm_d3d11_render_frame(instance.handle, nullptr));
    EXPECT_FALSE(projectm_d3d11_render_frame(instance.handle, Target(CreateDevice().Get()).view.Get()));
    EXPECT_FALSE(projectm_d3d11_render_frame(instance.handle, Target(m_device.Get(), DXGI_FORMAT_R8G8B8A8_UINT).view.Get()));
    EXPECT_TRUE(projectm_d3d11_render_frame(instance.handle, Target(m_device.Get()).view.Get()));
}

TEST_F(D3D11DeviceTest, WritesTheSameColorsToAllFormats)
{
    Instance const instance(projectm_create_with_d3d11_device(m_device.Get()));
    ASSERT_NE(instance.handle, nullptr);
    projectm_set_window_size(instance.handle, 256, 4);
    instance.Load("float3((floor(uv.x * 256) + 0.0) / 255, 0.2, 0.6)");

    // Format of the texture, format of the view, blue comes first
    struct Format {
        DXGI_FORMAT texture;
        DXGI_FORMAT view;
        bool isBgra;
    };
    for (auto const& format : {Format{DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_FORMAT_UNKNOWN, false},
                               Format{DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_FORMAT_UNKNOWN, true},
                               Format{DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, DXGI_FORMAT_UNKNOWN, false},
                               Format{DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, DXGI_FORMAT_UNKNOWN, true},
                               Format{DXGI_FORMAT_R8G8B8A8_TYPELESS, DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, false},
                               Format{DXGI_FORMAT_B8G8R8A8_TYPELESS, DXGI_FORMAT_B8G8R8A8_UNORM, true}})
    {
        Target const target(m_device.Get(), format.texture, format.view, 256, 4);
        ASSERT_NE(target.view, nullptr);
        EXPECT_TRUE(projectm_d3d11_render_frame(instance.handle, target.view.Get()));
        for (int x = 0; x < 256; x += 3)
        {
            auto pixel = target.At(x, 1);
            if (format.isBgra)
            {
                std::swap(pixel[0], pixel[2]);
            }
            EXPECT_TRUE(Near(pixel, {{x, 51, 153, 255}})) << "Format " << format.texture << ", view " << format.view;
        }
    }
}

TEST_F(D3D11DeviceTest, KeepsTheSettingsOfTheApplication)
{
    Target const target(m_device.Get());
    Target const applicationTarget(m_device.Get());

    D3D11_VIEWPORT const viewport{1, 2, 3, 4, 0.25f, 0.5f};
    D3D11_RECT const scissor{5, 6, 7, 8};
    float const blendFactor[4] = {0.1f, 0.2f, 0.3f, 0.4f};

    D3D11_BUFFER_DESC bufferDescription{};
    bufferDescription.ByteWidth = 64;
    bufferDescription.BindFlags = D3D11_BIND_VERTEX_BUFFER | D3D11_BIND_INDEX_BUFFER;
    ComPtr<ID3D11Buffer> buffer;
    m_device->CreateBuffer(&bufferDescription, nullptr, &buffer);
    bufferDescription.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    ComPtr<ID3D11Buffer> constants;
    m_device->CreateBuffer(&bufferDescription, nullptr, &constants);

    D3D11_RASTERIZER_DESC rasterizerDescription{D3D11_FILL_WIREFRAME, D3D11_CULL_FRONT};
    ComPtr<ID3D11RasterizerState> rasterizer;
    m_device->CreateRasterizerState(&rasterizerDescription, &rasterizer);

    UINT const stride{8};
    UINT const offset{16};
    m_context->RSSetViewports(1, &viewport);
    m_context->RSSetScissorRects(1, &scissor);
    m_context->RSSetState(rasterizer.Get());
    m_context->OMSetRenderTargets(1, applicationTarget.view.GetAddressOf(), nullptr);
    m_context->OMSetBlendState(nullptr, blendFactor, 0x1234);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
    m_context->IASetVertexBuffers(0, 1, buffer.GetAddressOf(), &stride, &offset);
    m_context->IASetIndexBuffer(buffer.Get(), DXGI_FORMAT_R16_UINT, 4);
    m_context->PSSetConstantBuffers(0, 1, constants.GetAddressOf());

    auto const check = [&](const char* function) {
        SCOPED_TRACE(function);
        UINT count{1};
        D3D11_VIEWPORT viewportNow{};
        m_context->RSGetViewports(&count, &viewportNow);
        EXPECT_EQ(memcmp(&viewportNow, &viewport, sizeof(viewport)), 0);
        D3D11_RECT scissorNow{};
        count = 1;
        m_context->RSGetScissorRects(&count, &scissorNow);
        EXPECT_EQ(memcmp(&scissorNow, &scissor, sizeof(scissor)), 0);
        ComPtr<ID3D11RasterizerState> rasterizerNow;
        m_context->RSGetState(&rasterizerNow);
        EXPECT_EQ(rasterizerNow, rasterizer);
        ComPtr<ID3D11RenderTargetView> targetNow;
        m_context->OMGetRenderTargets(1, &targetNow, nullptr);
        EXPECT_EQ(targetNow, applicationTarget.view);
        ComPtr<ID3D11BlendState> blendNow;
        float factorNow[4]{};
        UINT maskNow{};
        m_context->OMGetBlendState(&blendNow, factorNow, &maskNow);
        EXPECT_EQ(blendNow, nullptr);
        EXPECT_EQ(memcmp(factorNow, blendFactor, sizeof(blendFactor)), 0);
        EXPECT_EQ(maskNow, 0x1234u);
        D3D11_PRIMITIVE_TOPOLOGY topologyNow{};
        m_context->IAGetPrimitiveTopology(&topologyNow);
        EXPECT_EQ(topologyNow, D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
        ComPtr<ID3D11Buffer> bufferNow;
        UINT strideNow{};
        UINT offsetNow{};
        m_context->IAGetVertexBuffers(0, 1, &bufferNow, &strideNow, &offsetNow);
        EXPECT_EQ(bufferNow, buffer);
        EXPECT_EQ(strideNow, stride);
        EXPECT_EQ(offsetNow, offset);
        DXGI_FORMAT formatNow{};
        m_context->IAGetIndexBuffer(bufferNow.ReleaseAndGetAddressOf(), &formatNow, &offsetNow);
        EXPECT_EQ(bufferNow, buffer);
        EXPECT_EQ(formatNow, DXGI_FORMAT_R16_UINT);
        m_context->PSGetConstantBuffers(0, 1, bufferNow.ReleaseAndGetAddressOf());
        EXPECT_EQ(bufferNow, constants);
        ComPtr<ID3D11PixelShader> shaderNow;
        m_context->PSGetShader(&shaderNow, nullptr, nullptr);
        EXPECT_EQ(shaderNow, nullptr);
        ComPtr<ID3D11ShaderResourceView> imageNow;
        m_context->PSGetShaderResources(0, 1, &imageNow);
        EXPECT_EQ(imageNow, nullptr);
    };

    auto* const handle = projectm_create_with_d3d11_device(m_device.Get());
    ASSERT_NE(handle, nullptr);
    check("create");
    projectm_set_window_size(handle, Width, Height);
    projectm_load_preset_data(handle, MakePreset("float3(0, 1, 0)").c_str(), true);
    check("load");
    projectm_d3d11_render_frame(handle, target.view.Get());
    check("render");
    projectm_reset_textures(handle);
    check("reset textures");
    projectm_d3d11_set_device(handle, m_device.Get());
    check("set device");
    projectm_destroy(handle);
    check("destroy");

    // Nothing holds on to the application's target. Two references: the view itself, and the one just added.
    target.view->AddRef();
    EXPECT_EQ(target.view->Release(), 1u);
}

TEST_F(D3D11DeviceTest, PresetsCanBeChangedInACallback)
{
    Instance const instance(projectm_create_with_d3d11_device(m_device.Get()));
    ASSERT_NE(instance.handle, nullptr);
    Target const target(m_device.Get());

    projectm_set_preset_locked(instance.handle, false);
    projectm_set_preset_duration(instance.handle, 1.0);
    projectm_set_easter_egg(instance.handle, 0.0f);
    projectm_set_preset_switch_requested_event_callback(
        instance.handle, [](bool, void* handle) {
            projectm_load_preset_data(static_cast<projectm_handle>(handle), MakePreset("float3(0, 0, 1)").c_str(), false);
        },
        instance.handle);

    projectm_set_frame_time(instance.handle, 1.0);
    projectm_load_preset_data(instance.handle, MakePreset("float3(1, 0, 0)").c_str(), false);
    projectm_d3d11_render_frame(instance.handle, target.view.Get());
    EXPECT_TRUE(Near(target.At(3, 3), {{255, 0, 0, 255}}));
    projectm_set_frame_time(instance.handle, 10.0);
    projectm_d3d11_render_frame(instance.handle, target.view.Get());
    projectm_d3d11_render_frame(instance.handle, target.view.Get());
    EXPECT_TRUE(Near(target.At(3, 3), {{0, 0, 255, 255}}));
}

TEST_F(D3D11DeviceTest, ContinuesWithAnotherDevice)
{
    // An orange image, 2 x 2 pixels
    std::string const folder = ::testing::TempDir() + "projectm_test_device_" + std::to_string(GetCurrentProcessId());
    std::string const path = folder + "/projectm_test_device.tga";
    CreateDirectoryA(folder.c_str(), nullptr);
    {
        std::ofstream file(path, std::ios::binary);
        char const header[18] = {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 2, 0, 24, 0};
        file.write(header, sizeof(header));
        for (int pixel = 0; pixel < 4; pixel++)
        {
            file.write("\x00\x66\xff", 3);
        }
    }

    {
        Instance const instance(projectm_create_with_d3d11_device(m_device.Get()));
        ASSERT_NE(instance.handle, nullptr);
        char const* const folders[] = {folder.c_str()};
        projectm_set_texture_search_paths(instance.handle, const_cast<const char**>(folders), 1);
        instance.Load("float3(0, 1, 0)");
        auto const sprite = projectm_sprite_create(instance.handle, "milkdrop",
                                                   "[img00]\nimg=projectm_test_device\ninit_1=blendmode=0;burn=0;sx=0.5;sy=0.5;\n");
        EXPECT_NE(sprite, 0u);

        auto const check = [&](ID3D11Device* device, const Pixel& color) {
            Target const target(device);
            EXPECT_TRUE(projectm_d3d11_render_frame(instance.handle, target.view.Get()));
            EXPECT_TRUE(Near(target.At(1, 1), color));
            EXPECT_TRUE(Near(target.At(Width / 2, Height / 2), {{255, 102, 0, 255}}));
        };
        check(m_device.Get(), {{0, 255, 0, 255}});

        auto const second = CreateDevice();
        ASSERT_TRUE(projectm_d3d11_set_device(instance.handle, second.Get()));
        check(second.Get(), {{0, 255, 0, 255}});
        uint32_t spriteNow{};
        ASSERT_EQ(projectm_sprite_get_sprite_count(instance.handle), 1u);
        projectm_sprite_get_sprite_ids(instance.handle, &spriteNow);
        EXPECT_EQ(spriteNow, sprite);

        // Everything can be called while there is no device.
        EXPECT_FALSE(projectm_d3d11_set_device(instance.handle, nullptr));
        EXPECT_FALSE(projectm_d3d11_render_frame(instance.handle, Target(m_device.Get()).view.Get()));
        EXPECT_EQ(projectm_sprite_create(instance.handle, "milkdrop", "[img00]\nimg=projectm_test_device\n"), 0u);
        projectm_reset_textures(instance.handle);
        projectm_set_texture_search_paths(instance.handle, const_cast<const char**>(folders), 1);
        projectm_sprite_set_var(instance.handle, sprite, "q1", 5.0);
        EXPECT_EQ(projectm_sprite_get_var(instance.handle, sprite, "q1"), 0.0);
        instance.Load("float3(1, 1, 1)");

        ASSERT_TRUE(projectm_d3d11_set_device(instance.handle, m_device.Get()));
        check(m_device.Get(), {{255, 255, 255, 255}});
        EXPECT_EQ(instance.failures, 0);
    }

    std::remove(path.c_str());
    RemoveDirectoryA(folder.c_str());
}

TEST_F(D3D11DeviceTest, SurvivesALostDevice)
{
    // A Direct3D 12 device can be removed on purpose, and takes the Direct3D 11 device on top of it with it.
    auto* const library = LoadLibraryW(L"d3d12.dll");
    auto const createDevice = library != nullptr ? reinterpret_cast<PFN_D3D12_CREATE_DEVICE>(GetProcAddress(library, "D3D12CreateDevice")) : nullptr;
    ComPtr<IDXGIFactory> factory;
    ComPtr<IDXGIAdapter> adapter;
    ComPtr<IDXGIDevice> dxgiDevice;
    m_device.As(&dxgiDevice);
    dxgiDevice->GetAdapter(&adapter);
    ComPtr<ID3D12Device5> device12;
    if (createDevice == nullptr || FAILED(createDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device12))))
    {
        GTEST_SKIP() << "Direct3D 12 is not available.";
    }
    D3D12_COMMAND_QUEUE_DESC const queueDescription{};
    ComPtr<ID3D12CommandQueue> queue;
    device12->CreateCommandQueue(&queueDescription, IID_PPV_ARGS(&queue));
    ComPtr<ID3D11Device> device;
    IUnknown* const queues[] = {queue.Get()};
    auto const level = D3D_FEATURE_LEVEL_11_0;
    if (FAILED(D3D11On12CreateDevice(device12.Get(), 0, &level, 1, queues, 1, 0, &device, nullptr, nullptr)))
    {
        GTEST_SKIP() << "Direct3D 11 can't use Direct3D 12.";
    }

    Instance const instance(projectm_create_with_d3d11_device(device.Get()));
    ASSERT_NE(instance.handle, nullptr);
    instance.Load("float3(1, 0, 0)");
    Target const target(device.Get());
    EXPECT_TRUE(projectm_d3d11_render_frame(instance.handle, target.view.Get()));
    EXPECT_TRUE(Near(target.At(3, 3), {{255, 0, 0, 255}}));

    device12->RemoveDevice();
    EXPECT_FALSE(projectm_d3d11_render_frame(instance.handle, target.view.Get()));
    EXPECT_TRUE(FAILED(device->GetDeviceRemovedReason()));

    // Not the fault of the preset.
    instance.Load("float3(0, 1, 1)");
    EXPECT_FALSE(projectm_d3d11_render_frame(instance.handle, target.view.Get()));
    projectm_reset_textures(instance.handle);
    EXPECT_EQ(instance.failures, 0);
    EXPECT_FALSE(projectm_d3d11_set_device(instance.handle, device.Get()));

    ASSERT_TRUE(projectm_d3d11_set_device(instance.handle, m_device.Get()));
    Target const newTarget(m_device.Get());
    EXPECT_TRUE(projectm_d3d11_render_frame(instance.handle, newTarget.view.Get()));
    EXPECT_TRUE(Near(newTarget.At(3, 3), {{0, 255, 255, 255}}));
    EXPECT_EQ(instance.failures, 0);
}

// Windows

class WindowTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        // Never shown.
        m_window = CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, 0, 0, Width, Height, nullptr, nullptr, nullptr, nullptr);
        ASSERT_NE(m_window, nullptr);
    }

    void TearDown() override
    {
        DestroyWindow(m_window);
    }

    /// Returns a pixel of the frame, or -1 if there is no frame with this size.
    static auto At(projectm_handle instance, int width, int height, int x, int y) -> Pixel
    {
        std::vector<uint8_t> pixels(static_cast<size_t>(width) * height * 4);
        if (!projectm_window_read_frame(instance, pixels.data(), width, height))
        {
            return {{-1, -1, -1, -1}};
        }
        auto const* const pixel = pixels.data() + (static_cast<size_t>(y) * width + x) * 4;
        return {{pixel[2], pixel[1], pixel[0], pixel[3]}};
    }

    HWND m_window{};
};

TEST_F(WindowTest, DrawsWithEachRenderer)
{
    EXPECT_EQ(projectm_create_for_window(nullptr, PROJECTM_RENDERER_AUTOMATIC), nullptr);

    // Graphics cards and OpenGL aren't available everywhere. The same window is used for all of them.
    for (auto const renderer : {PROJECTM_RENDERER_D3D11, PROJECTM_RENDERER_OPENGL, PROJECTM_RENDERER_D3D11_SOFTWARE, PROJECTM_RENDERER_AUTOMATIC})
    {
        SCOPED_TRACE(renderer);
        SetWindowPos(m_window, nullptr, 0, 0, Width, Height, SWP_NOACTIVATE | SWP_NOZORDER);
        Instance const instance(projectm_create_for_window(m_window, renderer));
        if (instance.handle == nullptr)
        {
            EXPECT_TRUE(renderer == PROJECTM_RENDERER_D3D11 || renderer == PROJECTM_RENDERER_OPENGL);
            continue;
        }
        if (renderer != PROJECTM_RENDERER_AUTOMATIC)
        {
            EXPECT_EQ(projectm_get_renderer(instance.handle), renderer);
        }
        else
        {
            EXPECT_NE(projectm_get_renderer(instance.handle), PROJECTM_RENDERER_AUTOMATIC);
        }

        instance.Load("uv.y < 0.5 ? float3(1, 0.4, 0) : float3(0, 0, 1)");
        EXPECT_FALSE(projectm_window_present(instance.handle, false));
        EXPECT_TRUE(projectm_window_render_frame(instance.handle));
        EXPECT_TRUE(Near(At(instance.handle, Width, Height, 3, 3), {{255, 102, 0, 255}}));
        EXPECT_TRUE(Near(At(instance.handle, Width, Height, 3, Height - 3), {{0, 0, 255, 255}}));
        EXPECT_EQ(At(instance.handle, Width + 1, Height, 3, 3)[0], -1);
        EXPECT_TRUE(projectm_window_present(instance.handle, false));
        EXPECT_EQ(At(instance.handle, Width, Height, 3, 3)[0], -1);

        // The frame always has the size of the window.
        SetWindowPos(m_window, nullptr, 0, 0, 50, 40, SWP_NOACTIVATE | SWP_NOZORDER);
        EXPECT_TRUE(projectm_window_render_frame(instance.handle));
        size_t width{};
        size_t height{};
        projectm_get_window_size(instance.handle, &width, &height);
        EXPECT_EQ(width, 50u);
        EXPECT_EQ(height, 40u);
        EXPECT_TRUE(Near(At(instance.handle, 50, 40, 45, 3), {{255, 102, 0, 255}}));
        EXPECT_TRUE(projectm_window_present(instance.handle, true));

        SetWindowPos(m_window, nullptr, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOZORDER);
        EXPECT_FALSE(projectm_window_render_frame(instance.handle));
        EXPECT_FALSE(projectm_window_present(instance.handle, false));
        EXPECT_EQ(instance.failures, 0);
        EXPECT_EQ(wglGetCurrentContext(), nullptr);
    }
}

TEST_F(WindowTest, ReplacesLostDevices)
{
    auto lost = std::make_shared<bool>(false);
    bool deviceFails{false};
    int devices{0};
    auto now = RendererSelector::TimePoint(std::chrono::hours(1));

    // Uses the software renderer instead of the graphics card, as that's always available.
    auto const createDevice = [&](RendererType type) -> std::unique_ptr<GraphicsDevice> {
        if (deviceFails)
        {
            throw std::runtime_error("no device");
        }
        devices++;
        *lost = false;
#ifndef USE_GLES
        if (type == RendererType::OpenGL)
        {
            return std::make_unique<LosableDevice<OpenGLWindow>>(lost, m_window);
        }
#endif
        return std::make_unique<LosableDevice<D3D11Window>>(lost, m_window, true);
    };

    auto wrapper = projectMWrapper::CreateForWindow(
        std::make_unique<RendererSelector>(createDevice, RendererType::Automatic, [&now]() { return now; }));
    Instance const instance(reinterpret_cast<projectm_handle>(wrapper.release()));
    ASSERT_NE(instance.handle, nullptr);
    EXPECT_EQ(projectm_get_renderer(instance.handle), PROJECTM_RENDERER_D3D11);
    projectm_set_beat_sensitivity(instance.handle, 1.5f);
    instance.Load("float3(0, 1, 0)");

    auto const check = [&](const Pixel& color) {
        EXPECT_TRUE(projectm_window_render_frame(instance.handle));
        EXPECT_TRUE(Near(At(instance.handle, Width, Height, 3, 3), color));
        EXPECT_TRUE(projectm_window_present(instance.handle, false));
        EXPECT_FLOAT_EQ(projectm_get_beat_sensitivity(instance.handle), 1.5f);
    };
    check({{0, 255, 0, 255}});
    EXPECT_EQ(devices, 1);

    // The first time, the same renderer is used again.
    *lost = true;
    check({{0, 255, 0, 255}});
    EXPECT_EQ(devices, 2);
    EXPECT_EQ(projectm_get_renderer(instance.handle), PROJECTM_RENDERER_D3D11);

    // The second time, the next one that works.
    now += std::chrono::seconds(30);
    *lost = true;
    check({{0, 255, 0, 255}});
    EXPECT_NE(projectm_get_renderer(instance.handle), PROJECTM_RENDERER_D3D11);
    instance.Load("float3(1, 0, 1)");
    check({{255, 0, 255, 255}});

    // Without any device, nothing is drawn, but everything can be called.
    deviceFails = true;
    *lost = true;
    EXPECT_FALSE(projectm_window_render_frame(instance.handle));
    EXPECT_FALSE(projectm_window_present(instance.handle, false));
    EXPECT_EQ(projectm_get_renderer(instance.handle), PROJECTM_RENDERER_AUTOMATIC);
    instance.Load("float3(1, 1, 0)");
    deviceFails = false;
    EXPECT_FALSE(projectm_window_render_frame(instance.handle));
    now += std::chrono::seconds(2);
    check({{255, 255, 0, 255}});
    EXPECT_EQ(instance.failures, 0);
}

#ifndef USE_GLES
TEST_F(WindowTest, KeepsTheOpenGLContextOfTheApplication)
{
    auto* const other = CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, 0, 0, Width, Height, nullptr, nullptr, nullptr, nullptr);
    auto* const deviceContext = GetDC(other);
    PIXELFORMATDESCRIPTOR description{sizeof(description), 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER};
    SetPixelFormat(deviceContext, ChoosePixelFormat(deviceContext, &description), &description);
    auto* const context = wglCreateContext(deviceContext);
    if (context != nullptr && wglMakeCurrent(deviceContext, context) != FALSE)
    {
        {
            Instance const instance(projectm_create_for_window(m_window, PROJECTM_RENDERER_OPENGL));
            EXPECT_EQ(wglGetCurrentContext(), context);
            if (instance.handle != nullptr)
            {
                projectm_window_render_frame(instance.handle);
                projectm_window_present(instance.handle, false);
                EXPECT_EQ(wglGetCurrentContext(), context);
                EXPECT_EQ(wglGetCurrentDC(), deviceContext);
            }
        }
        EXPECT_EQ(wglGetCurrentContext(), context);
        wglMakeCurrent(nullptr, nullptr);
    }
    wglDeleteContext(context);
    ReleaseDC(other, deviceContext);
    DestroyWindow(other);
}
#endif
