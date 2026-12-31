#include "ProjectMCWrapper.hpp"

#include "Renderer/Platform/GladLoader.hpp"

#include <projectM-4/projectM.h>

#include <Logging.hpp>

#include <Audio/AudioConstants.hpp>
#include <Renderer/Platform/GLResolver.hpp>

#include <projectM-4/parameters.h>
#include <projectM-4/render_d3d11.h>
#include <projectM-4/render_opengl.h>
#include <projectM-4/render_window.h>

#ifdef PROJECTM_ENABLE_D3D11
#include <Renderer/D3D11/CompiledShaders.hpp>
#include <Renderer/D3D11/D3D11Device.hpp>
#ifndef USE_GLES
#include <Renderer/OpenGL/OpenGLWindow.hpp>
#endif
#endif

#include <exception>

#include <cstring>
#include <sstream>

namespace libprojectM {

void projectMWrapper::PresetSwitchRequestedEvent(bool isHardCut) const
{
    if (m_presetSwitchRequestedEventCallback)
    {
        m_presetSwitchRequestedEventCallback(isHardCut, m_presetSwitchRequestedEventUserData);
    }
}

void projectMWrapper::PresetSwitchFailedEvent(const std::string& presetFilename,
                                              const std::string& failureMessage) const
{
    if (m_presetSwitchFailedEventCallback)
    {
        m_presetSwitchFailedEventCallback(presetFilename.c_str(),
                                          failureMessage.c_str(), m_presetSwitchFailedEventUserData);
    }
}

auto projectMWrapper::CreateForWindow(std::unique_ptr<Renderer::RendererSelector> selector) -> std::unique_ptr<projectMWrapper>
{
    std::unique_ptr<projectMWrapper> instance;
    auto device = selector->Select([&instance](Renderer::GraphicsDevice& newDevice) {
        Renderer::GraphicsDevice::Scope const scope(&newDevice);
        instance = std::make_unique<projectMWrapper>();
    });

    if (instance)
    {
        instance->m_output = Output::Window;
        instance->m_device = std::move(device);
        instance->m_rendererSelector = std::move(selector);
    }
    return instance;
}

void projectMWrapper::ReleaseDevice()
{
    if (!m_device)
    {
        return;
    }

    {
        Renderer::GraphicsDevice::Scope const scope(m_device.get());
        ReleaseGraphics();
    }
    m_device.reset();
}

auto projectMWrapper::RenderWindowFrame() -> bool
{
    if (m_device && m_device->IsLost())
    {
        ReleaseDevice();
    }

    if (!m_device)
    {
        m_device = m_rendererSelector->Select([this](Renderer::GraphicsDevice& newDevice) {
            Renderer::GraphicsDevice::Scope const scope(&newDevice);
            try
            {
                RestoreGraphics();
            }
            catch (...)
            {
                ReleaseGraphics();
                throw;
            }
        });
        if (!m_device)
        {
            return false;
        }
    }

    Renderer::GraphicsDevice::Scope const scope(m_device.get());

    auto const size = m_device->WindowSize();
    if (size.first <= 0 || size.second <= 0)
    {
        return false;
    }
    SetWindowSize(static_cast<uint32_t>(size.first), static_cast<uint32_t>(size.second));

    if (!m_device->BeginFrame(size.first, size.second))
    {
        return false;
    }
    RenderFrame();
    m_device->FinishFrame();
    return !m_device->IsLost();
}

} // namespace libprojectM

using libprojectM::Logging; // For the LOG_* macros

libprojectM::projectMWrapper* handle_to_instance(projectm_handle instance)
{
    return reinterpret_cast<libprojectM::projectMWrapper*>(instance);
}

/**
 * @brief Runs a function and keeps all exceptions inside of the library. Most applications can't catch them.
 */
template<class Function>
static void KeepExceptions(Function&& function) noexcept
{
    try
    {
        function();
    }
    catch (...)
    {
    }
}

/**
 * @brief Returns whether the projectm_opengl_* functions can be used, and logs an error if not.
 */
static auto UsesOpenGLFunctions(const libprojectM::projectMWrapper& instance) -> bool
{
    if (instance.m_output == libprojectM::projectMWrapper::Output::OpenGL)
    {
        return true;
    }

    LOG_ERROR("The projectm_opengl_* functions can only be used with instances created with projectm_create() or projectm_create_with_opengl_load_proc().");
    return false;
}

PROJECTM_EXPORT char* projectm_alloc_string(unsigned int length)
{
    try
    {
        return new char[length]{};
    }
    catch (...)
    {
        return nullptr;
    }
}

PROJECTM_EXPORT char* projectm_alloc_string_from_std_string(const std::string& str)
{
    auto pointer = projectm_alloc_string(static_cast<uint32_t>(str.length() + 1));
    if (pointer)
    {
        memcpy(pointer, str.c_str(), str.length());
    }
    return pointer;
}

void projectm_free_string(const char* str)
{
    delete[] str;
}

projectm_handle projectm_create()
{
    return projectm_create_with_opengl_load_proc(nullptr, nullptr);
}

projectm_handle projectm_create_with_opengl_load_proc(void* (*load_proc)(const char*, void*), void* user_data)
{
    try
    {
        // Init resolver to discover gl function pointers (guarded internally, valid to call multiple times)
        // Note: only the initial load_proc will be used, parameters on subsequent calls are ignored
        if (!libprojectM::Renderer::Platform::GLResolver::Instance().Initialize(load_proc, user_data))
        {
            return nullptr;
        }

        // Check GL requirements and init GLAD (guarded internally, valid to call multiple times)
        if (!libprojectM::Renderer::Platform::GladLoader::Instance().Initialize())
        {
            return nullptr;
        }

        // create projectM
        libprojectM::Renderer::GraphicsDevice::Scope const scope(nullptr);
        auto* projectMInstance = new libprojectM::projectMWrapper();
        return reinterpret_cast<projectm_handle>(projectMInstance);
    }
    catch (const std::exception& e)
    {
        LOG_ERROR("projectm_create_with_opengl_load_proc caught exception:");
        LOG_ERROR(e.what());
        return nullptr;
    }
    catch (...)
    {
        LOG_ERROR("projectm_create_with_opengl_load_proc caught unknown exception");
        return nullptr;
    }
}

void projectm_destroy(projectm_handle instance)
{
    auto projectMInstance = handle_to_instance(instance);
    if (projectMInstance == nullptr)
    {
        return;
    }

    if (projectMInstance->m_output == libprojectM::projectMWrapper::Output::OpenGL)
    {
        libprojectM::Renderer::GraphicsDevice::Scope const scope(nullptr);
        delete projectMInstance;
    }
    else
    {
        KeepExceptions([&]() {
            projectMInstance->ReleaseDevice();
        });
        delete projectMInstance;
    }
}

void projectm_load_preset_file(projectm_handle instance, const char* filename,
                               bool smooth_transition)
{
    auto projectMInstance = handle_to_instance(instance);
    libprojectM::Renderer::GraphicsDevice::Scope const scope(projectMInstance->m_device.get());
    KeepExceptions([&]() {
        projectMInstance->LoadPresetFile(filename != nullptr ? filename : "", smooth_transition);
    });
}

void projectm_load_preset_data(projectm_handle instance, const char* data,
                               bool smooth_transition)
{
    auto projectMInstance = handle_to_instance(instance);
    libprojectM::Renderer::GraphicsDevice::Scope const scope(projectMInstance->m_device.get());
    KeepExceptions([&]() {
        std::stringstream presetDataStream(data != nullptr ? data : "");
        projectMInstance->LoadPresetData(presetDataStream, smooth_transition);
    });
}

void projectm_set_preset_switch_requested_event_callback(projectm_handle instance,
                                                         projectm_preset_switch_requested_event callback, void* user_data)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->m_presetSwitchRequestedEventCallback = callback;
    projectMInstance->m_presetSwitchRequestedEventUserData = user_data;
}

void projectm_set_preset_switch_failed_event_callback(projectm_handle instance,
                                                      projectm_preset_switch_failed_event callback, void* user_data)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->m_presetSwitchFailedEventCallback = callback;
    projectMInstance->m_presetSwitchFailedEventUserData = user_data;
}

void projectm_set_texture_load_event_callback(projectm_handle instance,
                                              projectm_texture_load_event callback, void* user_data)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->m_textureLoadEventCallback = callback;
    projectMInstance->m_textureLoadEventUserData = user_data;

    if (callback != nullptr)
    {
        // Create a wrapper lambda that bridges C callback to C++ callback
        projectMInstance->SetTextureLoadCallback(
            [projectMInstance](const std::string& textureName, libprojectM::Renderer::TextureLoadData& data) {
                if (projectMInstance->m_textureLoadEventCallback)
                {
                    projectm_texture_load_data cData{};
                    projectMInstance->m_textureLoadEventCallback(
                        textureName.c_str(), &cData, projectMInstance->m_textureLoadEventUserData);

                    // Copy data from C structure to C++ structure
                    data.data = cData.data;
                    data.width = cData.width;
                    data.height = cData.height;
                    data.channels = cData.channels;
                    data.textureId = cData.texture_id;

                    if (data.textureId != 0 && projectMInstance->m_output != libprojectM::projectMWrapper::Output::OpenGL)
                    {
                        LOG_ERROR("The texture load callback returned a texture ID, which only works with the application's OpenGL context.");
                        data.textureId = 0;
                    }
                }
            });
    }
    else
    {
        projectMInstance->SetTextureLoadCallback(nullptr);
    }
}

void projectm_set_texture_search_paths(projectm_handle instance,
                                       const char** texture_search_paths,
                                       size_t count)
{
    auto projectMInstance = handle_to_instance(instance);
    libprojectM::Renderer::GraphicsDevice::Scope const scope(projectMInstance->m_device.get());

    KeepExceptions([&]() {
        std::vector<std::string> texturePaths;

        for (size_t index = 0; index < count; index++)
        {
            if (texture_search_paths[index] != nullptr)
            {
                texturePaths.emplace_back(texture_search_paths[index]);
            }
        }

        projectMInstance->SetTexturePaths(texturePaths);
    });
}

void projectm_reset_textures(projectm_handle instance)
{
    auto projectMInstance = handle_to_instance(instance);
    libprojectM::Renderer::GraphicsDevice::Scope const scope(projectMInstance->m_device.get());
    KeepExceptions([&]() {
        projectMInstance->ResetTextures();
    });
}

void projectm_get_version_components(int* major, int* minor, int* patch)
{
    if (major != nullptr)
    {
        *major = PROJECTM_VERSION_MAJOR;
    }
    if (minor != nullptr)
    {
        *minor = PROJECTM_VERSION_MINOR;
    }
    if (patch != nullptr)
    {
        *patch = PROJECTM_VERSION_PATCH;
    }
}

char* projectm_get_version_string()
{
    auto versionLength = strlen(PROJECTM_VERSION_STRING);
    auto buffer = projectm_alloc_string(static_cast<uint32_t>(versionLength + 1));
    strncpy(buffer, PROJECTM_VERSION_STRING, versionLength + 1);
    return buffer;
}

char* projectm_get_vcs_version_string()
{
    auto versionLength = strlen(PROJECTM_VERSION_VCS);
    auto buffer = projectm_alloc_string(static_cast<uint32_t>(versionLength + 1));
    strncpy(buffer, PROJECTM_VERSION_VCS, versionLength + 1);
    return buffer;
}

void projectm_opengl_render_frame(projectm_handle instance)
{
    auto projectMInstance = handle_to_instance(instance);
    if (!UsesOpenGLFunctions(*projectMInstance))
    {
        return;
    }

    libprojectM::Renderer::GraphicsDevice::Scope const scope(projectMInstance->m_device.get());
    KeepExceptions([&]() {
        projectMInstance->RenderFrame();
    });
}

void projectm_opengl_render_frame_fbo(projectm_handle instance, uint32_t framebuffer_object_id)
{
    auto projectMInstance = handle_to_instance(instance);
    if (!UsesOpenGLFunctions(*projectMInstance))
    {
        return;
    }

    libprojectM::Renderer::GraphicsDevice::Scope const scope(projectMInstance->m_device.get());
    KeepExceptions([&]() {
        projectMInstance->RenderFrame(framebuffer_object_id);
    });
}

void projectm_opengl_burn_texture(projectm_handle instance, uint32_t texture, int left, int top, int width, int height)
{
    auto projectMInstance = handle_to_instance(instance);
    if (!UsesOpenGLFunctions(*projectMInstance))
    {
        return;
    }

    libprojectM::Renderer::GraphicsDevice::Scope const scope(projectMInstance->m_device.get());
    projectMInstance->BurnInTexture(texture, left, top, width, height);
}

projectm_handle projectm_create_with_d3d11_device(ID3D11Device* device)
{
#ifdef PROJECTM_ENABLE_D3D11
    try
    {
        auto d3d11Device = std::make_unique<libprojectM::Renderer::D3D11Device>(device);
        std::unique_ptr<libprojectM::projectMWrapper> projectMInstance;
        {
            libprojectM::Renderer::GraphicsDevice::Scope const scope(d3d11Device.get());
            projectMInstance = std::make_unique<libprojectM::projectMWrapper>();
        }
        projectMInstance->m_output = libprojectM::projectMWrapper::Output::D3D11Device;
        projectMInstance->m_device = std::move(d3d11Device);
        return reinterpret_cast<projectm_handle>(projectMInstance.release());
    }
    catch (const std::exception& e)
    {
        LOG_ERROR(std::string("projectm_create_with_d3d11_device: ") + e.what());
    }
    catch (...)
    {
        LOG_ERROR("projectm_create_with_d3d11_device caught unknown exception");
    }
#else
    static_cast<void>(device);
    LOG_ERROR("This library was built without support for Direct3D 11.");
#endif
    return nullptr;
}

bool projectm_d3d11_render_frame(projectm_handle instance, ID3D11RenderTargetView* target)
{
    bool succeeded{false};
#ifdef PROJECTM_ENABLE_D3D11
    auto projectMInstance = handle_to_instance(instance);
    if (projectMInstance->m_output != libprojectM::projectMWrapper::Output::D3D11Device || !projectMInstance->m_device)
    {
        LOG_ERROR("projectm_d3d11_render_frame: The instance has no Direct3D 11 device of the application.");
        return false;
    }

    KeepExceptions([&]() {
        auto& device = static_cast<libprojectM::Renderer::D3D11Device&>(*projectMInstance->m_device);
        if (device.IsLost())
        {
            return;
        }

        libprojectM::Renderer::GraphicsDevice::Scope const scope(&device);
        if (device.BeginFrame(target))
        {
            projectMInstance->RenderFrame();
            device.FinishFrame();
            succeeded = !device.IsLost();
        }
    });
#else
    static_cast<void>(instance);
    static_cast<void>(target);
#endif
    return succeeded;
}

bool projectm_d3d11_set_device(projectm_handle instance, ID3D11Device* device)
{
    bool succeeded{false};
#ifdef PROJECTM_ENABLE_D3D11
    auto projectMInstance = handle_to_instance(instance);
    if (projectMInstance->m_output != libprojectM::projectMWrapper::Output::D3D11Device)
    {
        LOG_ERROR("projectm_d3d11_set_device: The instance wasn't created with projectm_create_with_d3d11_device().");
        return false;
    }

    KeepExceptions([&]() {
        projectMInstance->ReleaseDevice();
        try
        {
            projectMInstance->m_device = std::make_unique<libprojectM::Renderer::D3D11Device>(device);
            libprojectM::Renderer::GraphicsDevice::Scope const scope(projectMInstance->m_device.get());
            projectMInstance->RestoreGraphics();
            succeeded = true;
        }
        catch (const std::exception& e)
        {
            LOG_ERROR(std::string("projectm_d3d11_set_device: ") + e.what());
            projectMInstance->ReleaseDevice();
        }
    });
#else
    static_cast<void>(instance);
    static_cast<void>(device);
#endif
    return succeeded;
}

bool projectm_d3d11_set_shader_cache_directory(const char* directory)
{
    bool succeeded{false};
#ifdef PROJECTM_ENABLE_D3D11
    KeepExceptions([&]() {
        std::string const name{directory != nullptr ? directory : ""};
        std::wstring wideName;
        if (!name.empty())
        {
            // Texts that aren't UTF-8 use the code page of the system.
            auto const length = static_cast<int>(name.size());
            UINT codePage{CP_UTF8};
            DWORD flags{MB_ERR_INVALID_CHARS};
            auto wideLength = MultiByteToWideChar(codePage, flags, name.data(), length, nullptr, 0);
            if (wideLength == 0)
            {
                codePage = CP_ACP;
                flags = 0;
                wideLength = MultiByteToWideChar(codePage, flags, name.data(), length, nullptr, 0);
            }
            wideName.resize(static_cast<size_t>(wideLength));
            MultiByteToWideChar(codePage, flags, name.data(), length, &wideName[0], wideLength);
        }

        succeeded = libprojectM::Renderer::CompiledShaders::Shared().SetFolder(std::move(wideName));
        if (!succeeded)
        {
            LOG_WARN("Can't save compiled shaders in this folder: " + name);
        }
    });
#else
    static_cast<void>(directory);
#endif
    return succeeded;
}

projectm_handle projectm_create_for_window(void* window, projectm_renderer renderer)
{
#ifdef PROJECTM_ENABLE_D3D11
    using libprojectM::Renderer::RendererType;

    auto* const windowHandle = static_cast<HWND>(window);
    if (IsWindow(windowHandle) == FALSE)
    {
        LOG_ERROR("projectm_create_for_window: The window doesn't exist.");
        return nullptr;
    }

    RendererType type{RendererType::Automatic};
    switch (renderer)
    {
        case PROJECTM_RENDERER_D3D11:
            type = RendererType::D3D11;
            break;
        case PROJECTM_RENDERER_OPENGL:
            type = RendererType::OpenGL;
            break;
        case PROJECTM_RENDERER_D3D11_SOFTWARE:
            type = RendererType::D3D11Software;
            break;
        default:
            break;
    }

    projectm_handle instance{};
    KeepExceptions([&]() {
        auto const createDevice = [windowHandle](RendererType wantedType) -> std::unique_ptr<libprojectM::Renderer::GraphicsDevice> {
            if (wantedType == RendererType::OpenGL)
            {
#ifdef USE_GLES
                return nullptr;
#else
                return std::make_unique<libprojectM::Renderer::OpenGLWindow>(windowHandle);
#endif
            }
            return std::make_unique<libprojectM::Renderer::D3D11Window>(windowHandle, wantedType == RendererType::D3D11Software);
        };
        instance = reinterpret_cast<projectm_handle>(
            libprojectM::projectMWrapper::CreateForWindow(std::make_unique<libprojectM::Renderer::RendererSelector>(createDevice, type)).release());
    });
    return instance;
#else
    static_cast<void>(window);
    static_cast<void>(renderer);
    LOG_ERROR("This library was built without support for Direct3D 11.");
    return nullptr;
#endif
}

bool projectm_window_render_frame(projectm_handle instance)
{
    auto projectMInstance = handle_to_instance(instance);
    bool succeeded{false};
    if (projectMInstance->m_output == libprojectM::projectMWrapper::Output::Window)
    {
        KeepExceptions([&]() {
            succeeded = projectMInstance->RenderWindowFrame();
        });
    }
    return succeeded;
}

bool projectm_window_read_frame(projectm_handle instance, void* pixels, size_t width, size_t height)
{
    auto projectMInstance = handle_to_instance(instance);
    bool succeeded{false};
    if (projectMInstance->m_output == libprojectM::projectMWrapper::Output::Window && projectMInstance->m_device && pixels != nullptr)
    {
        KeepExceptions([&]() {
            libprojectM::Renderer::GraphicsDevice::Scope const scope(projectMInstance->m_device.get());
            succeeded = projectMInstance->m_device->ReadFrame(static_cast<int>(width), static_cast<int>(height), pixels);
        });
    }
    return succeeded;
}

bool projectm_window_present(projectm_handle instance, bool wait_for_screen)
{
    auto projectMInstance = handle_to_instance(instance);
    bool succeeded{false};
    if (projectMInstance->m_output == libprojectM::projectMWrapper::Output::Window && projectMInstance->m_device)
    {
        KeepExceptions([&]() {
            libprojectM::Renderer::GraphicsDevice::Scope const scope(projectMInstance->m_device.get());
            succeeded = projectMInstance->m_device->Present(wait_for_screen);
        });
    }
    return succeeded;
}

projectm_renderer projectm_get_renderer(projectm_handle instance)
{
    using libprojectM::Renderer::RendererType;

    auto projectMInstance = handle_to_instance(instance);
    switch (projectMInstance->m_output)
    {
        case libprojectM::projectMWrapper::Output::OpenGL:
        default:
            return PROJECTM_RENDERER_OPENGL;
        case libprojectM::projectMWrapper::Output::D3D11Device:
            return PROJECTM_RENDERER_D3D11;
        case libprojectM::projectMWrapper::Output::Window:
            break;
    }

    switch (projectMInstance->m_device ? projectMInstance->m_rendererSelector->Current() : RendererType::Automatic)
    {
        case RendererType::D3D11:
            return PROJECTM_RENDERER_D3D11;
        case RendererType::OpenGL:
            return PROJECTM_RENDERER_OPENGL;
        case RendererType::D3D11Software:
            return PROJECTM_RENDERER_D3D11_SOFTWARE;
        default:
            return PROJECTM_RENDERER_AUTOMATIC;
    }
}

void projectm_set_frame_time(projectm_handle instance, double seconds_since_first_frame)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->SetFrameTime(seconds_since_first_frame);
}

double projectm_get_last_frame_time(projectm_handle instance)
{
    auto projectMInstance = handle_to_instance(instance);
    return projectMInstance->GetFrameTime();
}

void projectm_set_beat_sensitivity(projectm_handle instance, float sensitivity)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->SetBeatSensitivity(sensitivity);
}

float projectm_get_beat_sensitivity(projectm_handle instance)
{
    auto projectMInstance = handle_to_instance(instance);
    return projectMInstance->GetBeatSensitivity();
}

double projectm_get_hard_cut_duration(projectm_handle instance)
{
    auto projectMInstance = handle_to_instance(instance);
    return projectMInstance->HardCutDuration();
}

void projectm_set_hard_cut_duration(projectm_handle instance, double seconds)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->SetHardCutDuration(seconds);
}

bool projectm_get_hard_cut_enabled(projectm_handle instance)
{
    auto projectMInstance = handle_to_instance(instance);
    return projectMInstance->HardCutEnabled();
}

void projectm_set_hard_cut_enabled(projectm_handle instance, bool enabled)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->SetHardCutEnabled(enabled);
}

float projectm_get_hard_cut_sensitivity(projectm_handle instance)
{
    auto projectMInstance = handle_to_instance(instance);
    return projectMInstance->HardCutSensitivity();
}

void projectm_set_hard_cut_sensitivity(projectm_handle instance, float sensitivity)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->SetHardCutSensitivity(sensitivity);
}

double projectm_get_soft_cut_duration(projectm_handle instance)
{
    auto projectMInstance = handle_to_instance(instance);
    return projectMInstance->SoftCutDuration();
}

void projectm_set_soft_cut_duration(projectm_handle instance, double seconds)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->SetSoftCutDuration(seconds);
}

double projectm_get_preset_duration(projectm_handle instance)
{
    auto projectMInstance = handle_to_instance(instance);
    return projectMInstance->PresetDuration();
}

void projectm_set_preset_duration(projectm_handle instance, double seconds)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->SetPresetDuration(seconds);
}

void projectm_get_mesh_size(projectm_handle instance, size_t* width, size_t* height)
{
    uint32_t w, h;
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->MeshSize(w, h);
    *width = static_cast<size_t>(w);
    *height = static_cast<size_t>(h);
}

void projectm_set_texel_offset(projectm_handle instance, float offset_X, float offset_y)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->SetTexelOffsets(offset_X, offset_y);
}

void projectm_get_texel_offset(projectm_handle instance, float* offset_X, float* offset_y)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->TexelOffsets(*offset_X, *offset_y);
}

void projectm_set_mesh_size(projectm_handle instance, size_t width, size_t height)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->SetMeshSize(static_cast<uint32_t>(width), static_cast<uint32_t>(height));
}

int32_t projectm_get_fps(projectm_handle instance)
{
    auto projectMInstance = handle_to_instance(instance);
    return projectMInstance->TargetFramesPerSecond();
}

void projectm_set_fps(projectm_handle instance, int32_t fps)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->SetTargetFramesPerSecond(fps);
}

void projectm_set_aspect_correction(projectm_handle instance, bool enabled)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->SetAspectCorrection(enabled);
}

bool projectm_get_aspect_correction(projectm_handle instance)
{
    auto projectMInstance = handle_to_instance(instance);
    return projectMInstance->AspectCorrection();
}

void projectm_set_easter_egg(projectm_handle instance, float value)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->SetEasterEgg(value);
}

float projectm_get_easter_egg(projectm_handle instance)
{
    auto projectMInstance = handle_to_instance(instance);
    return projectMInstance->EasterEgg();
}

void projectm_touch(projectm_handle instance, float x, float y, int pressure, projectm_touch_type touch_type)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->Touch(x, y, pressure, touch_type);
}

void projectm_touch_drag(projectm_handle instance, float x, float y, int pressure)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->TouchDrag(x, y, pressure);
}

void projectm_touch_destroy(projectm_handle instance, float x, float y)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->TouchDestroy(x, y);
}

void projectm_touch_destroy_all(projectm_handle instance)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->TouchDestroyAll();
}

void projectm_set_mouse_state(projectm_handle instance, float x, float y, bool left_button_down)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->SetMouseState(x, y, left_button_down);
}

void projectm_touch_add(projectm_handle instance, int index, float x, float y, float size, float pressure)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->AddTouchPoint(index, x, y, size, pressure);
}

bool projectm_get_preset_locked(projectm_handle instance)
{
    auto projectMInstance = handle_to_instance(instance);
    return projectMInstance->PresetLocked();
}

void projectm_set_preset_locked(projectm_handle instance, bool lock)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->SetPresetLocked(lock);
}

void projectm_get_window_size(projectm_handle instance, size_t* width, size_t* height)
{
    auto projectMInstance = handle_to_instance(instance);
    *width = static_cast<size_t>(projectMInstance->WindowWidth());
    *height = static_cast<size_t>(projectMInstance->WindowHeight());
}

void projectm_set_window_size(projectm_handle instance, size_t width, size_t height)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->SetWindowSize(static_cast<uint32_t>(width), static_cast<uint32_t>(height));
}

void projectm_set_preset_start_clean(projectm_handle instance, bool enabled)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->SetPresetStartClean(enabled);
}

bool projectm_get_preset_start_clean(projectm_handle instance)
{
    auto projectMInstance = handle_to_instance(instance);
    return projectMInstance->PresetStartClean();
}

unsigned int projectm_pcm_get_max_samples()
{
    return libprojectM::Audio::AudioBufferSamples;
}

template<class BufferType>
static auto PcmAdd(projectm_handle instance, const BufferType* samples, unsigned int count, projectm_channels channels) -> void
{
    auto* projectMInstance = handle_to_instance(instance);

    projectMInstance->PCM().Add(samples, channels, count);
}

auto projectm_pcm_add_float(projectm_handle instance, const float* samples, unsigned int count, projectm_channels channels) -> void
{
    PcmAdd(instance, samples, count, channels);
}

auto projectm_pcm_add_int16(projectm_handle instance, const int16_t* samples, unsigned int count, projectm_channels channels) -> void
{
    PcmAdd(instance, samples, count, channels);
}

auto projectm_pcm_add_uint8(projectm_handle instance, const uint8_t* samples, unsigned int count, projectm_channels channels) -> void
{
    PcmAdd(instance, samples, count, channels);
}

void projectm_set_left_channel_levels(projectm_handle instance, bool enabled)
{
    auto projectMInstance = handle_to_instance(instance);
    projectMInstance->PCM().SetLeftChannelLevels(enabled);
}

bool projectm_get_left_channel_levels(projectm_handle instance)
{
    auto projectMInstance = handle_to_instance(instance);
    return projectMInstance->PCM().LeftChannelLevels();
}

auto projectm_write_debug_image_on_next_frame(projectm_handle, const char*) -> void
{
    // UNIMPLEMENTED
}

uint32_t projectm_sprite_create(projectm_handle instance, const char* type, const char* code)
{
    auto* projectMInstance = handle_to_instance(instance);
    libprojectM::Renderer::GraphicsDevice::Scope const scope(projectMInstance->m_device.get());

    return projectMInstance->AddUserSprite(type, code);
}

void projectm_sprite_destroy(projectm_handle instance, uint32_t sprite_id)
{
    auto* projectMInstance = handle_to_instance(instance);
    libprojectM::Renderer::GraphicsDevice::Scope const scope(projectMInstance->m_device.get());

    projectMInstance->DestroyUserSprite(sprite_id);
}

void projectm_sprite_destroy_all(projectm_handle instance)
{
    auto* projectMInstance = handle_to_instance(instance);
    libprojectM::Renderer::GraphicsDevice::Scope const scope(projectMInstance->m_device.get());

    projectMInstance->DestroyAllUserSprites();
}

uint32_t projectm_sprite_get_sprite_count(projectm_handle instance)
{
    auto* projectMInstance = handle_to_instance(instance);

    return projectMInstance->UserSpriteCount();
}

void projectm_sprite_get_sprite_ids(projectm_handle instance, uint32_t* sprite_ids)
{
    auto* projectMInstance = handle_to_instance(instance);

    auto spriteIdList = projectMInstance->UserSpriteIdentifiers();
    for (const auto& spriteId : spriteIdList)
    {
        *sprite_ids = spriteId;
        sprite_ids++;
    }
}

void projectm_sprite_set_max_sprites(projectm_handle instance, uint32_t max_sprites)
{
    auto* projectMInstance = handle_to_instance(instance);
    libprojectM::Renderer::GraphicsDevice::Scope const scope(projectMInstance->m_device.get());

    projectMInstance->SetUserSpriteLimit(max_sprites);
}

uint32_t projectm_sprite_get_max_sprites(projectm_handle instance)
{
    auto* projectMInstance = handle_to_instance(instance);

    return projectMInstance->UserSpriteLimit();
}

double projectm_sprite_get_var(projectm_handle instance, uint32_t sprite_id, const char* var_name)
{
    auto* projectMInstance = handle_to_instance(instance);

    return projectMInstance->UserSpriteGetVariableValue(sprite_id, var_name);
}

void projectm_sprite_set_var(projectm_handle instance, uint32_t sprite_id, const char* var_name, double value)
{
    auto* projectMInstance = handle_to_instance(instance);

    projectMInstance->UserSpriteSetVariableValue(sprite_id, var_name, value);
}
void projectm_set_log_callback(projectm_log_callback callback, bool current_thread_only, void* user_data)
{
    if (current_thread_only)
    {
        libprojectM::Logging::SetThreadCallback({reinterpret_cast<libprojectM::Logging::CallbackFunction>(callback), user_data});
    }
    else
    {
        libprojectM::Logging::SetGlobalCallback({reinterpret_cast<libprojectM::Logging::CallbackFunction>(callback), user_data});
    }
}

void projectm_set_log_level(projectm_log_level log_level, bool current_thread_only)
{
    if (current_thread_only)
    {
        libprojectM::Logging::SetThreadLogLevel(static_cast<libprojectM::Logging::LogLevel>(log_level));
    }
    else
    {
        libprojectM::Logging::SetGlobalLogLevel(static_cast<libprojectM::Logging::LogLevel>(log_level));
    }
}