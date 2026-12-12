// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <corundum/toolkit/widgets/ui_theme.hpp>
#include <expected>
#include <filesystem>
#include <string>

namespace tools::tilesmith {

/** Transient state for the New Tilemap creation dialog.
 *
 *  Owned by main() in new-map mode. Fields are written by ImGui widgets
 *  each frame and read when the user clicks "Create".
 */
struct NewMapDialogState {
  std::string id{};
  int width = 60;
  int height = 45;

  /** Tile footprint width in pixels. */
  int iso_diamond_w = 128;

  /** Tile footprint height in pixels. */
  int iso_diamond_h = 64;
  std::string layer_name{"ground"};
  std::string tileset_source{};
  std::string error_msg;
  bool confirmed = false;
  bool cancelled = false;
};

/** Render the "New Tilemap" modal popup.
 *
 *  Must be called every frame while the dialog is active. The caller is responsible for calling
 *  ImGui::OpenPopup("New Tilemap") once, the frame the dialog becomes active — see menu.cpp's
 *  update_new_map_dialog(). Sets dlg.confirmed or dlg.cancelled when the user acts.
 *
 *  @param dlg Dialog state, updated each frame.
 *  @param theme Colour of the validation error line.
 */
void render_new_map_dialog(NewMapDialogState &dlg, const corundum::toolkit::widgets::ThemeColors &theme);

/** Write a minimal tilemap JSON to data/tilemaps/<dlg.id>.json.
 *
 *  @pre `dlg` passed the dialog's Create validation, so its id is a safe file name.
 *  @return The path written on success, or an error string on failure.
 */
[[nodiscard]] std::expected<std::filesystem::path, std::string> write_new_tilemap_json(const NewMapDialogState &dlg);

} // namespace tools::tilesmith
