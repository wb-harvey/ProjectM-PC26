/**
 * @file render_window.h
 * @copyright 2003-2025 projectM Team
 * @brief Functions to render projectM visuals into a window, with Direct3D 11 or OpenGL. Windows only.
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

#ifdef __cplusplus
extern "C" {
#endif

/**
 * The ways to draw into a window.
 */
typedef enum
{
    PROJECTM_RENDERER_AUTOMATIC = 0,     //!< The first one that works, in the order below.
    PROJECTM_RENDERER_D3D11 = 1,         //!< Direct3D 11 on the graphics card.
    PROJECTM_RENDERER_OPENGL = 2,        //!< OpenGL 3.3.
    PROJECTM_RENDERER_D3D11_SOFTWARE = 3 //!< Direct3D 11 on the processor. Slow, but always available.
} projectm_renderer;

/**
 * @brief Creates a new projectM instance that draws into a window.
 *
 * projectM creates everything needed for this, and picks a renderer that works on this computer. If the graphics device
 * is lost while running, e.g. because its driver was updated, it's created again and the last preset is reloaded. If
 * that fails, or if it is lost again within a minute, the next renderer is used.
 *
 * Everything else may only be drawn into the window by other windows inside of it. Nothing else may use OpenGL or
 * Direct3D in this window.
 *
 * All functions of this instance must be called in the same thread, but the window can belong to another one. The OpenGL
 * context of the application stays current. The projectm_opengl_* functions can't be used with this instance, and
 * texture IDs returned by the texture load callback are ignored.
 *
 * Destroy the instance before the window.
 *
 * @param window The window handle (HWND).
 * @param renderer The renderer to use. If it's not PROJECTM_RENDERER_AUTOMATIC, no other one will be used.
 * @return A projectM handle for the newly created instance that must be used in subsequent API calls.
 *         NULL if no renderer works, or if the library was built without support for Direct3D 11.
 */
PROJECTM_EXPORT projectm_handle projectm_create_for_window(void* window, projectm_renderer renderer);

/**
 * @brief Renders a single frame. It is shown by the next call to projectm_window_present().
 *
 * The size of the frame is always the size of the window, there is no need to call projectm_set_window_size().
 *
 * If the graphics device was lost, this function replaces it first, which can take a moment.
 *
 * @param instance An instance created with projectm_create_for_window().
 * @return true if the frame was drawn. false if the window is minimized or there currently is no working renderer.
 *         Keep calling this function, it'll try again.
 */
PROJECTM_EXPORT bool projectm_window_render_frame(projectm_handle instance);

/**
 * @brief Copies the frame rendered last. Only works before it is shown with projectm_window_present().
 * @param instance An instance created with projectm_create_for_window().
 * @param pixels Receives the image, 4 bytes per pixel in the order blue, green, red, and 255. The top row comes first.
 * @param width The width of the image, which must be the width of the frame. See projectm_get_window_size().
 * @param height The height of the image, which must be the height of the frame.
 * @return true if the image was copied.
 */
PROJECTM_EXPORT bool projectm_window_read_frame(projectm_handle instance, void* pixels, size_t width, size_t height);

/**
 * @brief Shows the frame rendered last.
 * @param instance An instance created with projectm_create_for_window().
 * @param wait_for_screen If true, waits until the screen is ready for the next frame.
 * @return true if the frame was shown.
 */
PROJECTM_EXPORT bool projectm_window_present(projectm_handle instance, bool wait_for_screen);

/**
 * @brief Returns the renderer an instance is currently using.
 * @param instance The projectM instance handle.
 * @return The renderer. PROJECTM_RENDERER_AUTOMATIC if there currently is no working one.
 *         With projectm_create_with_d3d11_device(), this is always PROJECTM_RENDERER_D3D11.
 */
PROJECTM_EXPORT projectm_renderer projectm_get_renderer(projectm_handle instance);

#ifdef __cplusplus
} // extern "C"
#endif
