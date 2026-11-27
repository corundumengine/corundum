// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <corundum/audio/audio_backend.hpp>
#include <corundum/platform/gpu_context.hpp>
#include <corundum/platform/handle.hpp>
#include <corundum/platform/renderer.hpp>
#include <corundum/platform/window.hpp>

#include <expected>
#include <memory>
#include <string>
#include <string_view>

namespace corundum::core {
class ContentSource;
} // namespace corundum::core

// The engine's side of the operating system. Window and Renderer (window.hpp, renderer.hpp) are
// interfaces; GpuContext and TextureCache are classes the backend implements, shared by the game
// and the editors. create_platform() builds a window, GPU context, renderer and audio backend, and
// Engine::adopt_platform() takes them. The backends live in engine/src/platform/: glfw/ (GLFW and
// sokol_gfx, with the Metal and GL Core paths in metal/ and glcore/), sokol/ (sokol's
// implementation unit), miniaudio/ (audio) and null/ (a window and renderer that do nothing, for
// tests). No backend type appears in these headers.
namespace corundum::platform {

/** Opaque result of create_platform().
 *
 *  Holds a platform-specific Window, GpuContext, Renderer and AudioBackend
 *  behind the abstract interfaces so callers never need to include platform
 *  internals.
 *
 *  Fields are declared in destruction order: members are destroyed in reverse,
 *  so the renderer is released while the GPU device is still alive, and the GPU
 *  device while its window is still alive. Do not reorder.
 */
struct PlatformContext {
  Handle<Window> window;

  Handle<GpuContext> gpu;

  Handle<Renderer> renderer;

  std::unique_ptr<audio::AudioBackend> audio_backend;
};

/** Create a platform-specific Window only (no renderer or audio).
 *
 *  The window is fully initialised and ready for GPU context creation, but starts hidden so the
 *  OS never composites an unpainted surface while assets load. Call Window::show() once the first
 *  frame is ready.
 *
 *  @param width   Initial window width in pixels.
 *  @param height  Initial window height in pixels.
 *  @return Owning handle to the Window, or std::unexpected with an error message.
 */
[[nodiscard]] std::expected<Handle<Window>, std::string> create_window(unsigned width, unsigned height,
                                                                       std::string_view title);

/** Create a platform-specific Window, GPU context, Renderer and AudioBackend.
 *
 *  The window starts hidden; see create_window(). Call Window::show() once the first frame is
 *  ready.
 *
 *  @param content Source the renderer and audio backend read textures, fonts and sounds through.
 *  @param width   Initial window width in pixels.
 *  @param height  Initial window height in pixels.
 *  @param title   Initial window title.
 *  @return The bundle on success, or std::unexpected with an error message.
 *  @pre `content` outlives the returned PlatformContext.
 *  @post Window, gpu, renderer, and audio_backend are all valid (non-null) on success.
 */
[[nodiscard]] std::expected<PlatformContext, std::string>
create_platform(const core::ContentSource &content, unsigned width, unsigned height, std::string_view title);

} // namespace corundum::platform
