/**
 * @file D3D11Device.hpp
 * @brief Direct3D 11 devices, those of the application and those created for a window.
 */
#pragma once

#include "Renderer/D3D11/D3D11Graphics.hpp"
#include "Renderer/GraphicsDevice.hpp"

#include <d3d11_1.h>
#include <dxgi.h>

#include <memory>

namespace libprojectM {
namespace Renderer {

/**
 * @brief Draws with the application's device, without changing any of its settings.
 */
class D3D11Device : public GraphicsDevice
{
public:
    /**
     * @brief Constructor.
     * @param device The device.
     * @throws std::runtime_error Thrown if the device can't be used.
     */
    explicit D3D11Device(ID3D11Device* device);

    auto IsLost() -> bool override;

    /**
     * @brief Selects the render target for the next frame.
     * @return false if it can't be used.
     */
    auto BeginFrame(ID3D11RenderTargetView* target) -> bool;

    void FinishFrame() override;

protected:
    template<class T>
    using ComPtr = Microsoft::WRL::ComPtr<T>;

    /**
     * @brief Constructor.
     * @param device The device.
     * @param isShared false if nothing else uses the device, so there are no settings to save.
     */
    D3D11Device(ID3D11Device* device, bool isShared);

    auto GetGraphics() -> Graphics* override;
    void Activate() override;
    void Deactivate() override;

    ComPtr<ID3D11Device> m_device;
    ComPtr<ID3D11DeviceContext1> m_context;

private:
    ComPtr<ID3DDeviceContextState> m_state;            //!< projectM's settings, or empty if the device isn't shared.
    ComPtr<ID3DDeviceContextState> m_applicationState; //!< The settings of the application while m_state is active.
    std::unique_ptr<D3D11Graphics> m_graphics;
};

/**
 * @brief Draws into a window with a device of its own.
 */
class D3D11Window : public D3D11Device
{
public:
    /**
     * @brief Constructor.
     * @param window The window.
     * @param useSoftware true to draw with the software renderer of Windows, false to use a graphics card.
     * @throws std::runtime_error Thrown if there is no suitable device.
     */
    D3D11Window(HWND window, bool useSoftware);

    ~D3D11Window() override;

    auto IsLost() -> bool override;
    auto WindowSize() -> std::pair<int, int> override;
    auto BeginFrame(int width, int height) -> bool override;
    void FinishFrame() override;
    auto ReadFrame(int width, int height, void* pixels) -> bool override;
    auto Present(bool waitForScreen) -> bool override;

private:
    HWND m_window{};
    ComPtr<IDXGISwapChain> m_swapChain;
    ComPtr<ID3D11RenderTargetView> m_target;
    ComPtr<ID3D11Texture2D> m_copy; //!< Used to read the image. Created when first needed.
    int m_width{};
    int m_height{};
    bool m_isLost{false};      //!< true if showing a frame has failed because of the device.
    bool m_hasFrame{false};    //!< true if there is a frame that wasn't shown yet.
};

} // namespace Renderer
} // namespace libprojectM
