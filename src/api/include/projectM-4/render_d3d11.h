/**
 * @file render_d3d11.h
 * @copyright 2003-2025 projectM Team
 * @brief Functions to render projectM visuals into an application's own Direct3D 11 render target.
 *
 * Use the functions in render_window.h instead to let projectM do all of this for a window.
 *
 * projectM -- Milkdrop-esque visualisation SDK
 * Copyright (C)2003-2024 projectM Team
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

#include "projectM-4/types.h"

struct ID3D11Device;
struct ID3D11RenderTargetView;

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Creates a new projectM instance that draws with the application's Direct3D 11 device.
 *
 * The device needs feature level 11.0 or higher. This works with a software (WARP) device as well.
 *
 * projectM uses the device's immediate context in all functions that draw, load, or free something. The application
 * must not use this context in another thread at the same time. All of the application's settings in the context, such
 * as shaders, textures and render targets, are the same after each function as they were before.
 *
 * In callbacks, projectM's own settings may be active. Don't draw anything in a callback.
 *
 * The projectm_opengl_* functions can't be used with this instance, and texture IDs returned by the texture load
 * callback are ignored.
 *
 * @param device The Direct3D 11 device. projectM keeps a reference to it.
 * @return A projectM handle for the newly created instance that must be used in subsequent API calls.
 *         NULL if the device can't be used, or if the library was built without support for Direct3D 11. The
 *         application can then use OpenGL and projectm_create() instead.
 */
PROJECTM_EXPORT projectm_handle projectm_create_with_d3d11_device(struct ID3D11Device* device);

/**
 * @brief Renders a single frame into a Direct3D 11 render target.
 *
 * The frame has the size set with projectm_set_window_size(), and is drawn into the lower left corner of the target.
 *
 * The target must be (one level of) a flat texture with a color format that isn't an integer format. Colors are written
 * as they are, for a screen with the usual sRGB colors. If the format of the view ends in _SRGB, they're converted, so
 * the texture receives the same values. Views with a floating-point format also receive the sRGB values, not linear
 * ones. If the format has more than 8 bits per channel, projectM uses more bits for its internal images too.
 *
 * projectM doesn't keep a reference to the target, so the application can resize its swap chain between two frames.
 *
 * @param instance An instance created with projectm_create_with_d3d11_device().
 * @param target The render target to draw to.
 * @return true if the frame was drawn. false if the target can't be used, or if the device was lost. In the second case,
 *         ID3D11Device::GetDeviceRemovedReason() returns an error. Create a new device, and pass it to
 *         projectm_d3d11_set_device().
 */
PROJECTM_EXPORT bool projectm_d3d11_render_frame(projectm_handle instance, struct ID3D11RenderTargetView* target);

/**
 * @brief Moves an instance to another Direct3D 11 device, usually because the previous one was lost.
 *
 * All settings and the audio data stay. The last preset is loaded again and starts from the beginning, and so do the
 * user sprites.
 *
 * @param instance An instance created with projectm_create_with_d3d11_device().
 * @param device The new device.
 * @return true if the new device can be used. If it can't, nothing is drawn until this function is called again with
 *         another device.
 */
PROJECTM_EXPORT bool projectm_d3d11_set_device(projectm_handle instance, struct ID3D11Device* device);

/**
 * @brief Sets a folder in which compiled Direct3D 11 shaders are saved, so presets used before load faster.
 *
 * Without calling this function, shaders are only kept in memory while the program is running. The setting is used for
 * all instances, also those created with projectm_create_for_window(), and has no effect on OpenGL. Call it before
 * creating the first instance, as this compiles several shaders.
 *
 * projectM keeps the size of the folder below 128 MB, and removes the files not used for the longest time. Several
 * programs can use the same folder at once. It can be deleted at any time while no program is using it.
 *
 * @param directory The folder, which is created if needed. It can be in UTF-8 or in the code page of the system.
 *                  NULL or an empty string stops using a folder. No files are deleted.
 * @return true if the folder can be used. false if no files can be written to it, or if the library was built without
 *         support for Direct3D 11.
 */
PROJECTM_EXPORT bool projectm_d3d11_set_shader_cache_directory(const char* directory);

#ifdef __cplusplus
} // extern "C"
#endif
