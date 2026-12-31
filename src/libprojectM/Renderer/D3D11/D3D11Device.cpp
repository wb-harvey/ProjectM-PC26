#include "Renderer/D3D11/D3D11Device.hpp"

#include <Logging.hpp>

#include <cstdint>
#include <cstdio>
#include <stdexcept>

namespace libprojectM {
namespace Renderer {

namespace {

using Microsoft::WRL::ComPtr;

auto ErrorMessage(const char* action, HRESULT result) -> std::string
{
    char code[11];
    snprintf(code, sizeof(code), "0x%08lx", static_cast<unsigned long>(result));
    return std::string("Could not ") + action + ", error " + code + ".";
}

/**
 * @brief Throws an exception if a Direct3D call failed.
 */
void Check(HRESULT result, const char* action)
{
    if (FAILED(result))
    {
        throw std::runtime_error(ErrorMessage(action, result));
    }
}

/**
 * @brief Returns whether the error means that the device has to be replaced.
 */
auto IsLossError(HRESULT result) -> bool
{
    return result == DXGI_ERROR_DEVICE_REMOVED || result == DXGI_ERROR_DEVICE_RESET ||
           result == DXGI_ERROR_DEVICE_HUNG || result == DXGI_ERROR_DRIVER_INTERNAL_ERROR;
}

auto GetAdapter(ID3D11Device* device) -> ComPtr<IDXGIAdapter1>
{
    ComPtr<IDXGIDevice> dxgiDevice;
    ComPtr<IDXGIAdapter> adapter;
    ComPtr<IDXGIAdapter1> adapter1;
    Check(device->QueryInterface(IID_PPV_ARGS(&dxgiDevice)), "get the DXGI device");
    Check(dxgiDevice->GetAdapter(&adapter), "get the graphics card");
    Check(adapter.As(&adapter1), "get the graphics card");
    return adapter1;
}

/**
 * @brief Creates a device, loading Direct3D only if it's needed.
 */
auto CreateDevice(bool useSoftware) -> ComPtr<ID3D11Device>
{
    // Stays loaded, like the graphics driver.
    auto* const library = LoadLibraryExW(L"d3d11.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    auto const create = library != nullptr
                            ? reinterpret_cast<PFN_D3D11_CREATE_DEVICE>(GetProcAddress(library, "D3D11CreateDevice"))
                            : nullptr;
    if (create == nullptr)
    {
        throw std::runtime_error("Direct3D 11 is not installed.");
    }

    ComPtr<ID3D11Device> device;
    auto const featureLevel = D3D_FEATURE_LEVEL_11_0;
    Check(create(nullptr, useSoftware ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, &featureLevel, 1,
                 D3D11_SDK_VERSION, &device, nullptr, nullptr),
          "create a Direct3D 11 device");

    if (!useSoftware)
    {
        // Without a graphics driver, Windows also returns its software renderer as "hardware".
        DXGI_ADAPTER_DESC1 description{};
        Check(GetAdapter(device.Get())->GetDesc1(&description), "get the graphics card");
        if ((description.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0 ||
            (description.VendorId == 0x1414 && description.DeviceId == 0x8c))
        {
            throw std::runtime_error("There is no graphics card, or it has no driver.");
        }
    }

    return device;
}

} // namespace

// The application's device

D3D11Device::D3D11Device(ID3D11Device* device)
    : D3D11Device(device, true)
{
}

D3D11Device::D3D11Device(ID3D11Device* device, bool isShared)
    : m_device(device)
{
    if (m_device == nullptr)
    {
        throw std::runtime_error("No Direct3D 11 device was given.");
    }
    Check(m_device->GetDeviceRemovedReason(), "use the device, as it was lost");

    m_graphics = std::make_unique<D3D11Graphics>(device);
    m_graphics->CheckRequirements();

    ComPtr<ID3D11DeviceContext> context;
    m_device->GetImmediateContext(&context);
    Check(context.As(&m_context), "use the device, as Direct3D 11.1 is not installed");

    if (isShared)
    {
        ComPtr<ID3D11Device1> device1;
        Check(m_device.As(&device1), "use the device, as Direct3D 11.1 is not installed");
        auto const featureLevel = m_device->GetFeatureLevel();
        UINT const flags = (m_device->GetCreationFlags() & D3D11_CREATE_DEVICE_SINGLETHREADED) != 0
                               ? D3D11_1_CREATE_DEVICE_CONTEXT_STATE_SINGLETHREADED
                               : 0;
        Check(device1->CreateDeviceContextState(flags, &featureLevel, 1, D3D11_SDK_VERSION, __uuidof(ID3D11Device1), nullptr, &m_state),
              "create a context state");
    }
}

auto D3D11Device::IsLost() -> bool
{
    return m_graphics->IsLost();
}

auto D3D11Device::BeginFrame(ID3D11RenderTargetView* target) -> bool
{
    return target != nullptr && m_graphics->SetOutput(target);
}

void D3D11Device::FinishFrame()
{
    m_graphics->FinishFrame();
    m_graphics->ReleaseOutputTarget();
}

auto D3D11Device::GetGraphics() -> Graphics*
{
    return m_graphics.get();
}

void D3D11Device::Activate()
{
    if (m_state)
    {
        m_context->SwapDeviceContextState(m_state.Get(), &m_applicationState);
    }
}

void D3D11Device::Deactivate()
{
    if (m_applicationState)
    {
        m_context->SwapDeviceContextState(m_applicationState.Get(), nullptr);
        m_applicationState.Reset();
    }
}

// Windows

D3D11Window::D3D11Window(HWND window, bool useSoftware)
    : D3D11Device(CreateDevice(useSoftware).Get(), false)
    , m_window(window)
{
    ComPtr<IDXGIFactory> factory;
    Check(GetAdapter(m_device.Get())->GetParent(IID_PPV_ARGS(&factory)), "get the DXGI factory");

    // The newer "flip" modes are a bit faster, but OpenGL can't be used in the same window anymore after them.
    DXGI_SWAP_CHAIN_DESC description{};
    description.BufferDesc.Width = 1;
    description.BufferDesc.Height = 1;
    description.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    description.SampleDesc.Count = 1;
    description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    description.BufferCount = 1;
    description.OutputWindow = m_window;
    description.Windowed = TRUE;
    description.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    Check(factory->CreateSwapChain(m_device.Get(), &description, &m_swapChain), "create the swap chain for the window");

    // By default, up to three frames wait for the screen, and the picture lags behind the music.
    ComPtr<IDXGIDevice1> dxgiDevice;
    if (SUCCEEDED(m_device.As(&dxgiDevice)))
    {
        dxgiDevice->SetMaximumFrameLatency(1);
    }

    // Full screen is up to the application.
    factory->MakeWindowAssociation(m_window, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER);
}

D3D11Window::~D3D11Window()
{
    // Without this, Direct3D could keep the swap chain for a while.
    m_target.Reset();
    m_swapChain.Reset();
    m_context->ClearState();
    m_context->Flush();
}

auto D3D11Window::IsLost() -> bool
{
    return m_isLost || D3D11Device::IsLost();
}

auto D3D11Window::WindowSize() -> std::pair<int, int>
{
    RECT area{};
    GetClientRect(m_window, &area);
    return {area.right, area.bottom};
}

auto D3D11Window::BeginFrame(int width, int height) -> bool
{
    m_hasFrame = false;

    if (!m_target || width != m_width || height != m_height)
    {
        m_target.Reset();
        m_copy.Reset();
        m_context->OMSetRenderTargets(0, nullptr, nullptr);

        ComPtr<ID3D11Texture2D> image;
        auto result = m_swapChain->ResizeBuffers(1, static_cast<UINT>(width), static_cast<UINT>(height), DXGI_FORMAT_B8G8R8A8_UNORM, 0);
        if (SUCCEEDED(result))
        {
            result = m_swapChain->GetBuffer(0, IID_PPV_ARGS(&image));
        }
        if (SUCCEEDED(result))
        {
            result = m_device->CreateRenderTargetView(image.Get(), nullptr, &m_target);
        }
        if (FAILED(result))
        {
            m_isLost = m_isLost || IsLossError(result);
            LOG_ERROR("[D3D11Window] " + ErrorMessage("change the size of the image", result));
            return false;
        }
        m_width = width;
        m_height = height;
    }

    return D3D11Device::BeginFrame(m_target.Get());
}

void D3D11Window::FinishFrame()
{
    D3D11Device::FinishFrame();
    m_hasFrame = true;
}

auto D3D11Window::ReadFrame(int width, int height, void* pixels) -> bool
{
    if (!m_hasFrame || width != m_width || height != m_height)
    {
        return false;
    }

    ComPtr<ID3D11Texture2D> image;
    if (FAILED(m_swapChain->GetBuffer(0, IID_PPV_ARGS(&image))))
    {
        return false;
    }

    D3D11_TEXTURE2D_DESC description{};
    image->GetDesc(&description);
    description.Usage = D3D11_USAGE_STAGING;
    description.BindFlags = 0;
    description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    description.MiscFlags = 0;

    if (!m_copy && FAILED(m_device->CreateTexture2D(&description, nullptr, &m_copy)))
    {
        return false;
    }
    m_context->CopyResource(m_copy.Get(), image.Get());

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(m_context->Map(m_copy.Get(), 0, D3D11_MAP_READ, 0, &mapped)))
    {
        return false;
    }
    auto* target = static_cast<uint8_t*>(pixels);
    for (int y = 0; y < height; y++)
    {
        auto const* source = static_cast<const uint8_t*>(mapped.pData) + static_cast<size_t>(y) * mapped.RowPitch;
        for (int x = 0; x < width; x++)
        {
            target[0] = source[0];
            target[1] = source[1];
            target[2] = source[2];
            target[3] = 255;
            source += 4;
            target += 4;
        }
    }
    m_context->Unmap(m_copy.Get(), 0);
    return true;
}

auto D3D11Window::Present(bool waitForScreen) -> bool
{
    if (!m_hasFrame)
    {
        return false;
    }
    m_hasFrame = false;

    auto const result = m_swapChain->Present(waitForScreen ? 1 : 0, 0);
    if (FAILED(result))
    {
        m_isLost = m_isLost || IsLossError(result);
        LOG_ERROR("[D3D11Window] " + ErrorMessage("show the image", result));
        return false;
    }
    return true;
}

} // namespace Renderer
} // namespace libprojectM
