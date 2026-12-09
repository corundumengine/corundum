// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "menu.hpp"
#include "editor_state.hpp"
#include "new_map_dialog.hpp"
#include "save.hpp"
#include "tilemap_rendering.hpp"
#include "tileset_view.hpp"
#include "undo.hpp"
#include <corundum/toolkit/host/tool_host.hpp>
#include <corundum/toolkit/widgets/dialog.hpp>
#include <corundum/toolkit/widgets/file_browser.hpp>
#include <corundum/toolkit/widgets/scoped.hpp>
#include <corundum/toolkit/widgets/ui_theme.hpp>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <format>
#include <imgui.h>
#include <optional>
#include <print>
#include <vector>

namespace tools::tilesmith {

namespace {

using corundum::toolkit::widgets::dialog_buttons;
using corundum::toolkit::widgets::DialogChoice;
using corundum::toolkit::widgets::ScopedMainMenuBar;
using corundum::toolkit::widgets::ScopedMenu;
using corundum::toolkit::widgets::ScopedPopupModal;
using corundum::toolkit::widgets::text_role;
using corundum::toolkit::widgets::TextRole;
using corundum::toolkit::widgets::ThemeColors;

void do_open(corundum::toolkit::host::ToolHost &host, EditorState &state, TilemapTextureStore &texture_store,
             std::vector<TilesetView> &tileset_views, const std::filesystem::path &path) {
  state.map_path = path;
  try {
    finish_map_load(host, state, texture_store, tileset_views);
    host.set_title("Tilesmith :: " + state.map_path.filename().string());
  } catch (const std::exception &e) {
    state.last_io_error = std::format("Failed to open {}: {}", path.string(), e.what());
    state.show_io_error_popup = true;
    std::println(stderr, "[Tilesmith] {}", state.last_io_error);
  }
}

/** Where File > Open and File > Save As start browsing: the current map's folder, or the default one. */
[[nodiscard]] std::filesystem::path browser_start_dir(const EditorState &state) {
  if (state.map_path.empty())
    return std::filesystem::path{"data/tilemaps"};
  return state.map_path.parent_path();
}

void render_file_menu(EditorState &state, bool &running) {
  const ScopedMenu file_menu{"File"};
  if (!file_menu)
    return;
  if (ImGui::MenuItem("New Map..."))
    open_new_map_dialog(state);
  if (ImGui::MenuItem("Open..."))
    open_browser(state.open_browser, "Open Tilemap", browser_start_dir(state),
                 corundum::toolkit::widgets::OpenRequest{.extensions = {"json"}});
  if (ImGui::MenuItem("Save", "Cmd+S"))
    try_save(state);
  if (ImGui::MenuItem("Save As..."))
    open_browser(state.save_browser, "Save Tilemap As", browser_start_dir(state),
                 corundum::toolkit::widgets::SaveRequest{
                     .default_name = state.map_path.filename().string(),
                     .extension = "json",
                 });
  ImGui::Separator();
  if (ImGui::MenuItem("Exit", "Cmd+Q"))
    request_exit(state, running);
}

void render_edit_menu(EditorState &state) {
  const ScopedMenu edit_menu{"Edit"};
  if (!edit_menu)
    return;
  if (ImGui::MenuItem("Undo", "Cmd+Z", /*selected=*/false, state.undo.can_undo()))
    apply_undo(state);
  if (ImGui::MenuItem("Redo", "Cmd+Shift+Z", /*selected=*/false, state.undo.can_redo()))
    apply_redo(state);
}

void render_view_menu(EditorState &state) {
  const ScopedMenu view_menu{"View"};
  if (!view_menu)
    return;
  ImGui::MenuItem("Grid", "G", &state.show_grid);
  ImGui::MenuItem("Collisions", "C", &state.show_collisions);
  ImGui::MenuItem("Elevation", "E", &state.show_elevation);
  ImGui::MenuItem("Ramps", "R", &state.show_ramps);
  ImGui::MenuItem("Walkability", "W", &state.show_walkability);
  ImGui::MenuItem("Portals", "P", &state.show_portals);
}

/** Draws the Open and Save As browsers and acts on a picked path. Open asks first when the map has
 *  unsaved changes.
 */
void render_file_browsers(corundum::toolkit::host::ToolHost &host, EditorState &state,
                          TilemapTextureStore &texture_store, std::vector<TilesetView> &tileset_views) {
  if (auto picked = render_browser(state.open_browser)) {
    if (state.dirty) {
      state.show_open_confirm = true;
      state.pending_open_path = *picked;
    } else {
      do_open(host, state, texture_store, tileset_views, *picked);
    }
  }
  if (auto picked = render_browser(state.save_browser)) {
    state.map_path = *picked;
    try_save(state);
  }
}

/** Asks before an Open discards unsaved changes. */
void render_open_confirm_popup(corundum::toolkit::host::ToolHost &host, EditorState &state,
                               TilemapTextureStore &texture_store, std::vector<TilesetView> &tileset_views) {
  if (state.show_open_confirm) {
    ImGui::OpenPopup("Unsaved Changes##open");
    state.show_open_confirm = false;
  }
  const ScopedPopupModal open_confirm{"Unsaved Changes##open"};
  if (!open_confirm)
    return;
  ImGui::TextUnformatted("This map has unsaved changes. Open the new map anyway and discard them?");
  const DialogChoice choice = dialog_buttons({.confirm = "Discard & Open"});
  if (choice == DialogChoice::None)
    return;
  if (choice == DialogChoice::Confirm)
    do_open(host, state, texture_store, tileset_views, state.pending_open_path);
  ImGui::CloseCurrentPopup();
}

/** Asks before an Exit discards unsaved changes, offering to save first. */
void render_exit_confirm_popup(EditorState &state, bool &running) {
  if (state.show_exit_confirm) {
    ImGui::OpenPopup("Unsaved Changes##exit");
    state.show_exit_confirm = false;
  }
  const ScopedPopupModal exit_confirm{"Unsaved Changes##exit"};
  if (!exit_confirm)
    return;
  ImGui::TextUnformatted("This map has unsaved changes.");
  const DialogChoice choice = dialog_buttons({.alternative = "Discard & Exit", .confirm = "Save & Exit"});
  if (choice == DialogChoice::None)
    return;
  ImGui::CloseCurrentPopup();
  if (choice == DialogChoice::Cancel)
    return;
  // A failed save raises the Validation or Error popup instead, and the editor stays open.
  if (choice == DialogChoice::Confirm) {
    const bool saved = try_save(state);
    if (!saved)
      return;
  }
  running = false;
}

/** Reports the last failed open, save or new-map load. */
void render_io_error_popup(EditorState &state, const ThemeColors &theme) {
  if (state.show_io_error_popup) {
    ImGui::OpenPopup("Error");
    state.show_io_error_popup = false;
  }
  const ScopedPopupModal io_error{"Error"};
  if (!io_error)
    return;
  text_role(theme, TextRole::Error, state.last_io_error);
  const DialogChoice choice = dialog_buttons({.cancel = std::nullopt});
  if (choice == DialogChoice::None)
    return;
  ImGui::CloseCurrentPopup();
}

/** Writes the confirmed New Map dialog's tilemap and opens it. The dialog closes itself on Create,
 *  so a write failure stores its message in `error_msg` where no frame renders it; a failed load
 *  also raises the Error popup.
 */
void create_confirmed_map(corundum::toolkit::host::ToolHost &host, EditorState &state,
                          TilemapTextureStore &texture_store, std::vector<TilesetView> &tileset_views) {
  auto write_result = write_new_tilemap_json(state.new_map_dlg);
  if (!write_result) {
    state.new_map_dlg.error_msg = write_result.error();
    state.new_map_dlg.confirmed = false;
    return;
  }
  state.map_path = *write_result;
  try {
    finish_map_load(host, state, texture_store, tileset_views);
    host.set_title("Tilesmith :: " + state.map_path.filename().string());
    state.show_new_map_dialog = false;
  } catch (const std::exception &e) {
    state.last_io_error = std::format("Failed to create new map: {}", e.what());
    state.show_io_error_popup = true;
    state.new_map_dlg.error_msg = e.what();
    state.new_map_dlg.confirmed = false;
    std::println(stderr, "[Tilesmith] {}", state.last_io_error);
  }
}

/** Opens the New Map dialog when one was requested, then draws it and acts on Create or Cancel. */
void update_new_map_dialog(corundum::toolkit::host::ToolHost &host, EditorState &state,
                           TilemapTextureStore &texture_store, std::vector<TilesetView> &tileset_views,
                           const ThemeColors &theme) {
  if (state.new_map_requested) {
    ImGui::OpenPopup("New Tilemap");
    state.show_new_map_dialog = true;
    state.new_map_requested = false;
  }
  if (!state.show_new_map_dialog)
    return;
  render_new_map_dialog(state.new_map_dlg, theme);
  if (state.new_map_dlg.cancelled)
    state.show_new_map_dialog = false;
  if (state.new_map_dlg.confirmed)
    create_confirmed_map(host, state, texture_store, tileset_views);
}

} // namespace

void request_exit(EditorState &state, bool &running) {
  if (state.dirty) {
    state.show_exit_confirm = true;
    return;
  }
  running = false;
}

void open_new_map_dialog(EditorState &state) {
  state.new_map_dlg = NewMapDialogState{};
  state.new_map_requested = true;
}

void render_menu_bar(corundum::toolkit::host::ToolHost &host, EditorState &state, TilemapTextureStore &texture_store,
                     std::vector<TilesetView> &tileset_views, const ThemeColors &theme, bool &running) {
  if (const ScopedMainMenuBar menu_bar{}) {
    render_file_menu(state, running);
    render_edit_menu(state);
    render_view_menu(state);
  }
  render_file_browsers(host, state, texture_store, tileset_views);
  render_open_confirm_popup(host, state, texture_store, tileset_views);
  render_exit_confirm_popup(state, running);
  render_io_error_popup(state, theme);
  update_new_map_dialog(host, state, texture_store, tileset_views, theme);
}

} // namespace tools::tilesmith
