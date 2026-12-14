// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "editor_state.hpp"
#include "input.hpp"
#include "layout.hpp"
#include "load.hpp"
#include "render_canvas.hpp"
#include "render_preview_panel.hpp"
#include "render_side_panel.hpp"
#include "render_status_bar.hpp"
#include "save.hpp"
#include <algorithm>
#include <corundum/platform/texture_cache.hpp>
#include <corundum/toolkit/editor/canvas_controller.hpp>
#include <corundum/toolkit/host/tool_config.hpp>
#include <corundum/toolkit/host/tool_host.hpp>
#include <corundum/toolkit/widgets/dialog.hpp>
#include <corundum/toolkit/widgets/file_browser.hpp>
#include <corundum/toolkit/widgets/fonts.hpp>
#include <corundum/toolkit/widgets/imgui_packing.hpp>
#include <corundum/toolkit/widgets/scoped.hpp>
#include <corundum/toolkit/widgets/ui_theme.hpp>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <format>
#include <imgui.h>
#include <optional>
#include <print>
#include <string>
#include <utility>

using corundum::toolkit::widgets::apply_default_theme;
using corundum::toolkit::widgets::dialog_buttons;
using corundum::toolkit::widgets::DialogChoice;
using corundum::toolkit::widgets::error_popup;
using corundum::toolkit::widgets::imgui_flags;
using corundum::toolkit::widgets::load_theme;
using corundum::toolkit::widgets::load_tool_fonts;
using corundum::toolkit::widgets::ScopedChild;
using corundum::toolkit::widgets::ScopedFixedWindow;
using corundum::toolkit::widgets::ScopedMenu;
using corundum::toolkit::widgets::ScopedPopupModal;
using corundum::toolkit::widgets::ScopedWindowMenuBar;
using corundum::toolkit::widgets::ThemeColors;
using tools::spritesmith::CanvasContext;
using tools::spritesmith::EditorState;

// Helpers

namespace {

/** Replaces `texture` with the image at `state.image_path`, and records that path in `attempted_path` whether or not
 *  it loads, so the frame loop tries a path that fails once rather than every frame. A failed load raises the Error
 *  popup.
 *  @post `texture` is empty (width 0) when the path is empty or the load fails, so nothing draws a destroyed texture.
 */
void reload_texture(corundum::toolkit::host::ToolHost &host, EditorState &state,
                    corundum::platform::TextureInfo &texture, std::optional<std::string> &attempted_path) {
  host.textures().destroy(texture.id);
  texture = {};
  attempted_path = state.image_path;
  if (state.image_path.empty())
    return;

  auto loaded_texture = host.textures().load(state.image_path);
  if (!loaded_texture) {
    state.last_io_error = std::format("Cannot load image '{}': {}", state.image_path, loaded_texture.error());
    state.show_io_error_popup = true;
    std::println(stderr, "[Spritesmith] {}", state.last_io_error);
    return;
  }
  texture = *loaded_texture;
  state.image_pixel_w = static_cast<int>(texture.width);
  state.image_pixel_h = static_cast<int>(texture.height);

  if (state.mode == tools::spritesmith::SheetMode::SpriteSheet && state.columns == 0 && state.frame_width > 0) {
    const int step_x = state.frame_width + state.spacing_x;
    const int step_y = state.frame_height + state.spacing_y;
    state.columns = (state.image_pixel_w - state.offset_x + state.spacing_x) / step_x;
    state.rows = (state.image_pixel_h - state.offset_y + state.spacing_y) / step_y;
  }
}

/** Opens the sheet at `path`, or raises the Error popup when it can't. On success `attempted_path` is reset, so the
 *  frame loop loads the new sheet's image even when its path is one that failed before.
 */
void do_open(corundum::toolkit::host::ToolHost &host, EditorState &state, const std::filesystem::path &path,
             std::optional<std::string> &attempted_path) {
  try {
    tools::spritesmith::load_sheet(state, path);
    attempted_path.reset();
    state.dirty = false;
    host.set_title("Spritesmith :: " + path.filename().string());
  } catch (const std::exception &e) {
    state.last_io_error = std::format("Failed to open {}: {}", path.string(), e.what());
    state.show_io_error_popup = true;
    std::println(stderr, "[Spritesmith] {}", state.last_io_error);
  }
}

/** Asks the user to confirm quitting with unsaved changes. */
void render_exit_confirm_popup(EditorState &state, bool &running) {
  if (state.show_exit_confirm) {
    ImGui::OpenPopup("Unsaved Changes##exit");
    state.show_exit_confirm = false;
  }
  const ScopedPopupModal exit_confirm{"Unsaved Changes##exit"};
  if (!exit_confirm)
    return;
  ImGui::TextUnformatted("This sheet has unsaved changes. Exit anyway and discard them?");
  const DialogChoice choice = dialog_buttons({.confirm = "Discard & Exit"});
  if (choice == DialogChoice::Confirm)
    running = false;
  if (choice != DialogChoice::None)
    ImGui::CloseCurrentPopup();
}

} // namespace

// Entry point

// NOLINTNEXTLINE(readability-function-size, readability-function-cognitive-complexity)
int main(int argc, char *argv[]) {
  if (argc > 2) {
    std::println(stderr, "Usage: spritesmith [sheet.json]");
    std::println(stderr, "  Run from the project root directory.");
    return 1;
  }

  auto config_result = corundum::toolkit::host::load_tool_config({argv, static_cast<std::size_t>(argc)});
  if (!config_result) {
    std::println(stderr, "[Spritesmith] FATAL: {}", config_result.error());
    return 1;
  }
  const corundum::toolkit::host::ToolConfig config = std::move(*config_result);

  EditorState state;
  state.tile_diamond_w = config.tile_diamond_w;
  state.tile_diamond_h = config.tile_diamond_h;
  if (argc == 2) {
    try {
      tools::spritesmith::load_sheet(state, argv[1]);
    } catch (const std::exception &e) {
      std::println(stderr, "[Spritesmith] FATAL: {}", e.what());
      return 1;
    }
  }

  const std::string title = (argc == 2)
                                ? std::string("Spritesmith :: ") + std::filesystem::path(argv[1]).filename().string()
                                : "Spritesmith :: Untitled";

  auto host_result = corundum::toolkit::host::ToolHost::create({
      .width = tools::spritesmith::WINDOW_W,
      .height = tools::spritesmith::WINDOW_H + tools::spritesmith::MENU_BAR_H,
      .title = title,
  });
  if (!host_result) {
    std::println(stderr, "[Spritesmith] FATAL: {}", host_result.error());
    return 1;
  }
  auto host = std::move(*host_result);

  const corundum::toolkit::widgets::FontHandles fonts = load_tool_fonts(config);
  ThemeColors theme = apply_default_theme();
  if (!config.theme_path.empty()) {
    if (auto t = load_theme(config.theme_path.string()))
      theme = *t;
    else
      std::println(stderr, "[Spritesmith] Theme load failed: {} — using fallback", t.error());
  }

  auto checkerboard_result = host->make_checkerboard(static_cast<unsigned>(tools::spritesmith::CANVAS_W),
                                                     static_cast<unsigned>(tools::spritesmith::CANVAS_H), 8);
  if (!checkerboard_result) {
    std::println(stderr, "[Spritesmith] FATAL: {}", checkerboard_result.error());
    return 1;
  }
  corundum::platform::TextureInfo checkerboard = *checkerboard_result;

  corundum::platform::TextureInfo sprite_texture{};
  // The image path last tried for the open sheet; std::nullopt until the sheet's first try.
  std::optional<std::string> attempted_path;
  bool has_texture = false;

  if (!state.image_path.empty()) {
    reload_texture(*host, state, sprite_texture, attempted_path);
    has_texture = sprite_texture.width > 0;

    if (has_texture) {
      state.canvas.offset_x = std::max(0.f, (static_cast<float>(state.image_pixel_w) * state.canvas.scale * 0.5f) -
                                                (static_cast<float>(tools::spritesmith::CANVAS_W) * 0.5f));
      state.canvas.offset_y = std::max(0.f, (static_cast<float>(state.image_pixel_h) * state.canvas.scale * 0.5f) -
                                                (static_cast<float>(tools::spritesmith::CANVAS_H) * 0.5f));
    }
  }

  bool running = true;

  // NOLINTNEXTLINE(readability-function-cognitive-complexity): flat editor UI frame routine.
  host->run([&] {
    if (host->take_close_request())
      tools::spritesmith::request_exit(state, running);

    if (!running) {
      host->request_close();
      return;
    }

    const ImGuiIO &io = ImGui::GetIO();

    // Reload texture when the image path changes.
    if (state.image_path != attempted_path) {
      reload_texture(*host, state, sprite_texture, attempted_path);
      has_texture = sprite_texture.width > 0;
    }

    handle_input(state, running);

    const ScopedFixedWindow root_window{
        "##root",
        {.position = {0.f, 0.f}, .size = io.DisplaySize},
        {},
        imgui_flags({ImGuiWindowFlags_NoScrollbar, ImGuiWindowFlags_MenuBar, ImGuiWindowFlags_NoBringToFrontOnFocus})};

    if (const ScopedWindowMenuBar menu_bar{}) {
      if (const ScopedMenu file_menu{"File"}) {
        if (ImGui::MenuItem("Open Sheet...")) {
          const auto start = state.json_path.empty() ? std::filesystem::current_path() : state.json_path.parent_path();
          corundum::toolkit::widgets::open_browser(state.open_browser, "Open Sprite Sheet", start,
                                                   corundum::toolkit::widgets::OpenRequest{.extensions = {"json"}});
        }
        if (ImGui::MenuItem("Save", "Cmd+S"))
          action_save(state);
        if (ImGui::MenuItem("Save As..."))
          open_save_as_browser(state);
        ImGui::Separator();
        if (ImGui::MenuItem("Exit", "Cmd+Q"))
          tools::spritesmith::request_exit(state, running);
      }
    }

    if (auto picked = corundum::toolkit::widgets::render_browser(state.open_browser)) {
      if (state.dirty) {
        state.show_open_confirm = true;
        state.pending_open_path = *picked;
      } else {
        do_open(*host, state, *picked, attempted_path);
      }
    }
    if (auto picked = corundum::toolkit::widgets::render_browser(state.save_browser)) {
      if (tools::spritesmith::save_or_report(state, *picked))
        host->set_title("Spritesmith :: " + picked->filename().string());
    }

    if (state.show_open_confirm) {
      ImGui::OpenPopup("Unsaved Changes##open");
      state.show_open_confirm = false;
    }
    if (const ScopedPopupModal open_confirm{"Unsaved Changes##open"}) {
      ImGui::TextUnformatted("This sheet has unsaved changes. Open the new sheet anyway and discard them?");
      const DialogChoice choice = dialog_buttons({.confirm = "Discard & Open"});
      if (choice == DialogChoice::Confirm)
        do_open(*host, state, state.pending_open_path, attempted_path);
      if (choice != DialogChoice::None)
        ImGui::CloseCurrentPopup();
    }
    render_exit_confirm_popup(state, running);
    error_popup(theme, state.show_io_error_popup, state.last_io_error);

    {
      const ScopedChild canvas{
          "##canvas",
          {static_cast<float>(tools::spritesmith::CANVAS_W), static_cast<float>(tools::spritesmith::CANVAS_H)},
          ImGuiChildFlags_None,
          imgui_flags({ImGuiWindowFlags_NoScrollbar, ImGuiWindowFlags_NoScrollWithMouse})};
      ImDrawList *dl = ImGui::GetWindowDrawList();
      const ImVec2 origin = ImGui::GetWindowPos();

      // offset_x/offset_y (pan+zoom) live entirely in state.canvas, mutated by
      // CanvasController::update() — this child has no scrollable content and never
      // touches ImGui's own scroll state. (See render_canvas.cpp: draw positions
      // subtract state.canvas.offset_x/y manually; ImGui scroll plays no part.)

      dl->PushClipRect(origin, {origin.x + tools::spritesmith::CANVAS_W, origin.y + tools::spritesmith::CANVAS_H},
                       true);

      dl->AddImage(host->imgui_id(checkerboard.id), origin,
                   {origin.x + tools::spritesmith::CANVAS_W, origin.y + tools::spritesmith::CANVAS_H});

      CanvasContext ctx{.dl = dl, .origin = origin};
      tools::spritesmith::render_canvas(ctx, state, host->imgui_id(sprite_texture.id), has_texture);

      dl->PopClipRect();
    }

    ImGui::SameLine(0.f, 0.f);

    {
      const ScopedChild panel{
          "##panel",
          {static_cast<float>(tools::spritesmith::PANEL_W), static_cast<float>(tools::spritesmith::CANVAS_H)},
          ImGuiChildFlags_None,
          ImGuiWindowFlags_NoScrollbar};
      ImDrawList *dl = ImGui::GetWindowDrawList();
      const ImVec2 sep = ImGui::GetCursorScreenPos();
      dl->AddRectFilled(sep, {sep.x + 1.f, sep.y + static_cast<float>(tools::spritesmith::CANVAS_H)},
                        ImGui::ColorConvertFloat4ToU32(theme.chrome.separator));

      tools::spritesmith::render_side_panel(state, fonts, theme);
      tools::spritesmith::render_preview_panel(*host, state, sprite_texture, io.DeltaTime);
    }

    tools::spritesmith::render_status_bar(state);
  });

  host->textures().destroy(sprite_texture.id);
  host->textures().destroy(checkerboard.id);
  return 0;
}
