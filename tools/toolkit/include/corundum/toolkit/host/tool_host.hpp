// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <corundum/platform/texture_cache.hpp>
#include <corundum/platform/window.hpp>

#include <expected>
#include <functional>
#include <imgui.h>
#include <memory>
#include <string>
#include <string_view>

namespace corundum::platform {
class GpuContext;
}

// corundum::toolkit, the shared base of the editors. ToolHost (this header) owns the window, GPU
// context, texture cache and ImGui frame, and load_tool_config() (tool_config.hpp) reads
// tools.json. editor/ holds canvas pan and zoom, shortcuts and the undo stack; widgets/ holds the
// file browser, fonts, text buffer and theme. Editors use only the toolkit and the engine's public
// API, never a platform backend directly.
namespace corundum::toolkit::host {

/** Parameters for ToolHost creation. */
struct ToolHostDesc {
  int width;
  int height;
  std::string_view title;
};

/** RAII host owning the window, GPU context, texture cache, and ImGui/sokol_imgui lifecycle. */
class ToolHost {
public:
  [[nodiscard]] static std::expected<std::unique_ptr<ToolHost>, std::string> create(const ToolHostDesc &desc);
  ~ToolHost();

  ToolHost(const ToolHost &) = delete;
  ToolHost &operator=(const ToolHost &) = delete;
  ToolHost(ToolHost &&) = delete;
  ToolHost &operator=(ToolHost &&) = delete;

  /** Run the main loop, calling `frame_fn` each frame after ImGui new frame. */
  void run(const std::function<void()> &frame_fn);

  /** Request that the main loop exit after the current frame. */
  void request_close();

  /** Set the OS window title. */
  void set_title(std::string_view title);

  /** Access the platform window. */
  [[nodiscard]] platform::Window &window();

  /** Access the texture cache. */
  [[nodiscard]] platform::TextureCache &textures();

  /** Convert a texture ID to an ImTextureID for use with ImGui::Image. */
  [[nodiscard]] ImTextureID imgui_id(uint32_t texture_id);

  /** Create a checkerboard pattern texture (RGBA8, REPEAT wrap).
   *  @return TextureInfo on success, or std::unexpected with the reason.
   */
  [[nodiscard]] std::expected<platform::TextureInfo, std::string> make_checkerboard(unsigned w, unsigned h,
                                                                                    unsigned check_size = 8);

private:
  ToolHost();
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace corundum::toolkit::host
