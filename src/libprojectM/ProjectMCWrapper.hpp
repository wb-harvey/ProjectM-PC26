/*
 * projectM -- Milkdrop-esque visualisation SDK
 * Copyright (C)2003-2021 projectM Team
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 * See 'LICENSE.txt' included within this release
 *
 */

#pragma once

#include "ProjectM.hpp"

#include <Renderer/GraphicsDevice.hpp>
#include <Renderer/RendererSelector.hpp>

#include <projectM-4/projectM.h>

#include <memory>

namespace libprojectM {

class projectMWrapper : public ProjectM
{
public:
    /// The kinds of functions used to draw.
    enum class Output
    {
        OpenGL,      //!< projectm_opengl_*, with the context of the application.
        D3D11Device, //!< projectm_d3d11_*, with the device of the application.
        Window       //!< projectm_window_*
    };

    /**
     * @brief Creates an instance for a window.
     * @param selector Finds a renderer that works.
     * @return The instance, or nullptr if there is none.
     */
    static auto CreateForWindow(std::unique_ptr<Renderer::RendererSelector> selector) -> std::unique_ptr<projectMWrapper>;

    /**
     * @brief Frees everything that belongs to the graphics device, and the device itself.
     */
    void ReleaseDevice();

    /**
     * @brief Draws a frame for the window, and replaces a lost device before.
     */
    auto RenderWindowFrame() -> bool;

    void PresetSwitchFailedEvent(const std::string& presetFilename,
                                 const std::string& failureMessage) const override;
    void PresetSwitchRequestedEvent(bool isHardCut) const override;

    projectm_preset_switch_failed_event m_presetSwitchFailedEventCallback{nullptr};
    void* m_presetSwitchFailedEventUserData{nullptr};

    projectm_preset_switch_requested_event m_presetSwitchRequestedEventCallback{nullptr};
    void* m_presetSwitchRequestedEventUserData{nullptr};

    projectm_texture_load_event m_textureLoadEventCallback{nullptr};
    void* m_textureLoadEventUserData{nullptr};

    Output m_output{Output::OpenGL};
    std::unique_ptr<Renderer::GraphicsDevice> m_device;             //!< The device. Empty with OpenGL, or if there is none that works.
    std::unique_ptr<Renderer::RendererSelector> m_rendererSelector; //!< Finds a renderer for the window.
};

} // namespace libprojectM
