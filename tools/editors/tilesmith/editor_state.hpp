// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include "layer_visibility.hpp"
#include "new_map_dialog.hpp"
#include <corundum/toolkit/editor/canvas_controller.hpp>
#include <corundum/toolkit/editor/undo.hpp>
#include <corundum/toolkit/widgets/file_browser.hpp>
#include <corundum/world/portals/portal.hpp>
#include <corundum/world/tilemap/tilemap.hpp>
#include <filesystem>
#include <string>
#include <vector>

// Tilesmith, the tilemap editor: tile layers, elevation, ramps, collision shapes and portals, with
// a walkability overlay. EditorState holds the session and TilemapDoc the undoable document;
// main.cpp runs it inside a ToolHost. input.cpp and the *paint.cpp files edit, the render_*.cpp
// files draw, and save.cpp writes through the engine's tilemap and portal serializers.
namespace tools::tilesmith {

/** One undo/redo checkpoint: the tilemap document (its map and portals sidecar) plus the
 *  editor's per-layer visibility, which stays undoable even though it is never saved.
 *  Deliberately does NOT include active_layer — which layer is selected is
 *  live UI state (like selected_gid or the camera), not document content; bundling it here
 *  caused undo to snap the active layer back to whatever it was at the *previous* checkpoint
 *  instead of leaving the user's current layer selection alone. See adopt_doc() in undo.cpp
 *  for how the active layer is instead just clamped into range after a restore.
 */
struct TilemapDoc {
  corundum::world::tilemap::Tilemap map;
  std::vector<corundum::world::Portal> portals;
  LayerVisibility layer_visible;
};

/** All mutable state for a tilesmith editing session.
 *
 *  Pure data — no GLFW, no I/O, no algorithms. Every subsystem receives a
 *  reference to this struct and reads/writes only the fields it owns.
 */
struct EditorState {
  /** Loaded tilemap (edited in place). */
  corundum::world::tilemap::Tilemap map;

  /** Parallel to map.layers; see LayerVisibility. */
  LayerVisibility layer_visible;

  /** The file the map was opened from or last written to. Save writes here, and the file browsers start in its
   *  folder.
   */
  std::filesystem::path map_path;

  /** Index of the currently selected layer. */
  int active_layer = 0;

  /** GID of the tile selected in the palette. */
  corundum::world::tilemap::TileId selected_gid = 0;

  /** k_flip_h | k_flip_v bitmask for the next paint operation. */
  uint8_t selected_flip = 0;

  /** Index of the active tileset tab. */
  int palette_tileset_idx = 0;

  /** Vertical scroll offset in pixels within the palette's flow layout (tiles have no uniform size, so there's no fixed
   *  row height to scroll by — see compute_palette_layout()).
   */
  float palette_scroll_y = 0.f;

  /** Measured ImGui tab bar height (updated each frame). */
  int palette_tabbar_h = 28;

  corundum::toolkit::editor::CanvasController canvas;

  /** User-controlled zoom for the palette panel (independent of canvas zoom); 1 = native pixel
   *  size. Not auto-fit to any particular tile — packed tilesets can mix wildly different native
   *  sizes, so picking one "target" tile to fit would shrink or blow up everything else. Adjust
   *  with Ctrl+scroll over the palette (see input.cpp); clamped to [k_palette_min_scale,
   *  k_palette_max_scale].
   */
  float palette_tile_scale = 1.f;

  /** True when unsaved changes exist. */
  bool dirty = false;

  /** Whether to draw the isometric grid overlay. */
  bool show_grid = true;

  /** Whether to display/edit collision shapes. */
  bool show_collisions = false;

  /** Whether to display/edit per-tile elevation. */
  bool show_elevation = false;

  /** Brush value for the next elevation paint operation, clamped [0,100]. */
  uint8_t selected_elevation = 0;

  /** Pixels per elevation unit, mirrored from GameConfig::elevation_step_px. */
  float elev_step_px = 4.f;

  /** Whether to overlay disconnected walkability edges. */
  bool show_walkability = false;

  /** Mirrored from GameConfig::max_step_height; read-only in Tilesmith. */
  unsigned int max_step_height = 4;

  /** Whether to display/edit ramp tiles. */
  bool show_ramps = false;

  /** Axis for the next ramp paint operation. */
  corundum::world::tilemap::RampAxis selected_ramp_axis = corundum::world::tilemap::RampAxis::NorthSouth;

  /** When show_collisions is true, controls whether left-click places triangle or rect. */
  bool triangle_collision_mode = false;

  /** Orientation of the next triangle to place (cycles with [ / ] keys). */
  corundum::world::tilemap::TriangleCut collision_tri_cut = corundum::world::tilemap::TriangleCut::NorthWest;

  // Collision drag state

  /** True while a collision rect drag is in progress. */
  bool collision_dragging = false;

  /** Tile column where the drag began. */
  int col_drag_anchor_col = 0;

  /** Tile row where the drag began. */
  int col_drag_anchor_row = 0;

  /** Current tile column under the cursor. */
  int col_drag_cur_col = 0;

  /** Current tile row under the cursor. */
  int col_drag_cur_row = 0;

  /** True when drag was started with Shift held (pixel precision). */
  bool col_drag_sub_tile = false;

  /** Window-space X at drag start (used for sub-tile mode). */
  int col_drag_anchor_win_x = 0;

  /** Window-space Y at drag start (used for sub-tile mode). */
  int col_drag_anchor_win_y = 0;

  /** Window-space X at current cursor position. */
  int col_drag_cur_win_x = 0;

  /** Window-space Y at current cursor position. */
  int col_drag_cur_win_y = 0;

  // Hovered tile (updated every mouse move; -1 when outside the canvas or map)

  /** Tile column currently under the cursor. */
  int hover_tile_col = -1;

  /** Tile row currently under the cursor. */
  int hover_tile_row = -1;

  // Erase drag state

  /** True while a rect-erase drag is in progress. */
  bool erase_dragging = false;

  /** Tile column where the erase drag began. */
  int erase_drag_anchor_col = 0;

  /** Tile row where the erase drag began. */
  int erase_drag_anchor_row = 0;

  /** Current tile column under the cursor during erase drag. */
  int erase_drag_cur_col = 0;

  /** Current tile row where the cursor during erase drag. */
  int erase_drag_cur_row = 0;

  // Paint drag state

  /** True while a left-click paint/erase-mode drag is in progress. */
  bool painting_active = false;

  /** General undo/redo — see undo.hpp. */
  corundum::toolkit::editor::UndoStack<TilemapDoc> undo;

  // Portal state

  /** Portals loaded from data/portals/{stem}.json. */
  std::vector<corundum::world::Portal> portals;

  /** Whether to display/edit portal rectangles. */
  bool show_portals = false;

  /** Whether to display the portal edit popup. */
  bool show_portals_popup = false;

  /** Index of the currently selected portal, or -1. */
  int selected_portal = -1;

  // Portal drag state

  /** True while a portal rect drag is in progress. */
  bool portal_dragging = false;

  /** Tile column where the portal drag began. */
  int portal_drag_anchor_col = 0;

  /** Tile row where the portal drag began. */
  int portal_drag_anchor_row = 0;

  /** Current tile column under the cursor during portal drag. */
  int portal_drag_cur_col = 0;

  /** Current tile row under the cursor during portal drag. */
  int portal_drag_cur_row = 0;

  // Validation-errors popup (shown by any save path — Ctrl+S, File > Save, Save As, Save & Exit)
  bool show_validation_popup = false;
  std::vector<std::string> validation_errors;

  /** Where the Validation popup's Save Anyway writes: the path of the save that failed validation. Save As makes it
   *  differ from `map_path`, which changes only once a write succeeds.
   */
  std::filesystem::path save_anyway_path;

  /** Menu bar state (File > Open/Save As browsers, New Map dialog, exit/open confirmation) */
  corundum::toolkit::widgets::FileBrowserState open_browser;
  corundum::toolkit::widgets::FileBrowserState save_browser;
  bool show_exit_confirm = false;
  bool show_open_confirm = false;
  std::filesystem::path pending_open_path;
  bool show_new_map_dialog = false;
  bool new_map_requested = false;
  NewMapDialogState new_map_dlg;

  /** Last save/open failure, if any — shown by the popup in menu.cpp instead of stderr-only. */
  std::string last_io_error;
  bool show_io_error_popup = false;
};

} // namespace tools::tilesmith
