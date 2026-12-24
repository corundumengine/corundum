// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include "editor_state.hpp"
#include "tilemap_rendering.hpp"
#include "tileset_view.hpp"
#include <corundum/toolkit/host/tool_host.hpp>
#include <corundum/toolkit/widgets/ui_theme.hpp>
#include <filesystem>
#include <vector>

namespace tools::tilesmith {

/** Renders the top menu bar (File/Edit/View) and handles its actions in place.
 *
 *  Including opening/saving a different map, which mutates state/texture_store/tileset_views
 *  and can set running = false (Exit). Call once per frame, before the canvas/panel windows.
 *
 *  @param host Window/host for title updates and texture loading.
 *  @param state Editor state — owns all per-session state (file browsers, dialog state, etc).
 *  @param texture_store GPU texture storage, rebuilt by File > Open / File > New Map.
 *  @param tileset_views Tileset view data, rebuilt by File > Open / File > New Map.
 *  @param theme Colour of the Error popup's message and the New Map dialog's error line.
 *  @param running Set to false to trigger application exit (File > Exit, Save & Exit, etc).
 */
void render_menu_bar(corundum::toolkit::host::ToolHost &host, EditorState &state, TilemapTextureStore &texture_store,
                     std::vector<TilesetView> &tileset_views, const corundum::toolkit::widgets::ThemeColors &theme,
                     bool &running);

/** Quits at once when the map has no unsaved changes; otherwise opens the Unsaved Changes##exit popup that
 *  render_menu_bar() draws. Used by File > Exit, Ctrl+Q (Cmd+Q on macOS), and the window's close request.
 */
void request_exit(EditorState &state, bool &running);

/** Open the "New Tilemap" dialog — used by File > New Map and by main.cpp for the
 *  initial launch-with-no-args flow.
 *
 *  Safe to call any time; resets the dialog's fields each time. The actual
 *  `ImGui::OpenPopup` runs in `update_new_map_dialog` (`menu.cpp`), which `render_menu_bar` calls
 *  after the menu bar closes, because ImGui's ID-stack rules require the call site to share the same
 *  nesting as the eventual `BeginPopupModal`.
 *
 *  @param state Editor state — resets state.new_map_dlg and sets state.new_map_requested.
 */
void open_new_map_dialog(EditorState &state);

/** Loads the tilemap at `path` with its portals, textures and tileset views, centers the camera, and resets undo to
 *  a fresh baseline.
 *
 *  Builds everything that can fail before it changes anything, so a failed load leaves the open map, and
 *  `state.map_path`, as they were. Defined in main.cpp; used there for the command-line startup and here for
 *  File > Open and New Map.
 *
 *  @post On success, `state.map_path` is `path` and `state.dirty` is false.
 *  @throws std::runtime_error when the tilemap, its textures or its portals fail to load.
 */
void finish_map_load(corundum::toolkit::host::ToolHost &host, EditorState &state, TilemapTextureStore &texture_store,
                     std::vector<TilesetView> &tileset_views, const std::filesystem::path &path);

} // namespace tools::tilesmith
