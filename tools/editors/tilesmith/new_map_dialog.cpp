// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "new_map_dialog.hpp"
#include <algorithm>
#include <corundum/core/json_io.hpp>
#include <corundum/toolkit/widgets/dialog.hpp>
#include <corundum/toolkit/widgets/scoped.hpp>
#include <corundum/toolkit/widgets/text.hpp>
#include <corundum/toolkit/widgets/ui_theme.hpp>
#include <expected>
#include <filesystem>
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <string>
#include <string_view>

namespace tools::tilesmith {

namespace {

using corundum::toolkit::widgets::dialog_buttons;
using corundum::toolkit::widgets::DialogChoice;
using corundum::toolkit::widgets::ScopedPopupModal;
using corundum::toolkit::widgets::text_disabled;
using corundum::toolkit::widgets::text_role;
using corundum::toolkit::widgets::TextRole;
using corundum::toolkit::widgets::ThemeColors;

[[nodiscard]] bool is_valid_id(std::string_view id) noexcept {
  if (id.empty())
    return false;
  return std::ranges::all_of(id, [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
  });
}

/** The tilemap file written for `id`, under data/tilemaps. */
[[nodiscard]] std::filesystem::path tilemap_destination(const std::string &id) {
  return std::filesystem::path{"data/tilemaps"} / (id + ".json");
}

/** The first problem that stops Create, or `std::nullopt` when the fields can make a map. */
[[nodiscard]] std::optional<std::string> validate(const NewMapDialogState &dlg) {
  if (!is_valid_id(dlg.id))
    return "Map ID must be non-empty and contain only letters, digits, _ or -.";
  if (dlg.width <= 0 || dlg.height <= 0)
    return "Width and Height must both be greater than zero.";
  if (dlg.iso_diamond_w <= 0 || dlg.iso_diamond_h <= 0)
    return "Tile footprint width and height must both be greater than zero.";
  if (dlg.layer_name.empty())
    return "Layer name must not be empty.";
  if (dlg.tileset_source.empty())
    return "Tileset source path must not be empty.";
  if (!std::filesystem::exists(dlg.tileset_source))
    return std::string{"Tileset not found: "} + dlg.tileset_source;
  const std::filesystem::path dest = tilemap_destination(dlg.id);
  if (std::filesystem::exists(dest))
    return std::string{"A tilemap already exists at: "} + dest.string();
  return std::nullopt;
}

/** The ID, size, footprint, layer-name and tileset fields, which edit `dlg` as the user types. */
void render_map_fields(NewMapDialogState &dlg) {
  ImGui::TextUnformatted("Map ID (used as filename, e.g. \"dungeon_01\"):");
  ImGui::SetNextItemWidth(320.f);
  ImGui::InputText("##id", &dlg.id);

  ImGui::Spacing();
  ImGui::TextUnformatted("Dimensions (tiles):");
  ImGui::SetNextItemWidth(120.f);
  ImGui::InputInt("Width##w", &dlg.width);
  ImGui::SameLine();
  ImGui::SetNextItemWidth(120.f);
  ImGui::InputInt("Height##h", &dlg.height);

  ImGui::Spacing();
  ImGui::TextUnformatted("Tile footprint (pixels) — independent from sprite image size:");
  ImGui::SetNextItemWidth(120.f);
  ImGui::InputInt("Diamond W##dw", &dlg.iso_diamond_w);
  ImGui::SameLine();
  ImGui::SetNextItemWidth(120.f);
  ImGui::InputInt("Diamond H##dh", &dlg.iso_diamond_h);

  ImGui::Spacing();
  ImGui::TextUnformatted("Initial layer name:");
  ImGui::SetNextItemWidth(320.f);
  ImGui::InputText("##layer", &dlg.layer_name);

  ImGui::Spacing();
  ImGui::TextUnformatted("Tileset source (relative to project root):");
  text_disabled("  e.g. data/sprite_sheets/objects/terrain.json");
  ImGui::SetNextItemWidth(480.f);
  ImGui::InputText("##source", &dlg.tileset_source);
}

/** Create validates the fields and closes the dialog as confirmed when they pass; Cancel closes it as cancelled. */
void render_create_buttons(NewMapDialogState &dlg) {
  const DialogChoice choice = dialog_buttons({.confirm = "Create"});
  if (choice == DialogChoice::Confirm) {
    if (const std::optional<std::string> error = validate(dlg); error) {
      dlg.error_msg = *error;
    } else {
      dlg.error_msg.clear();
      dlg.confirmed = true;
      ImGui::CloseCurrentPopup();
    }
  }
  if (choice == DialogChoice::Cancel) {
    dlg.cancelled = true;
    ImGui::CloseCurrentPopup();
  }
}

} // namespace

void render_new_map_dialog(NewMapDialogState &dlg, const ThemeColors &theme) {
  // Center the modal in the window.
  const ImVec2 center = ImGui::GetMainViewport()->GetCenter();
  ImGui::SetNextWindowPos(center, ImGuiCond_Always, {0.5f, 0.5f});

  const ScopedPopupModal new_map_modal{"New Tilemap"};
  if (!new_map_modal)
    return;

  render_map_fields(dlg);
  ImGui::Spacing();

  if (!dlg.error_msg.empty()) {
    text_role(theme, TextRole::Error, dlg.error_msg);
    ImGui::Spacing();
  }

  render_create_buttons(dlg);
}

std::expected<std::filesystem::path, std::string> write_new_tilemap_json(const NewMapDialogState &dlg) {
  std::filesystem::path dest = tilemap_destination(dlg.id);

  nlohmann::json j;
  j["id"] = dlg.id;
  j["width"] = dlg.width;
  j["height"] = dlg.height;
  j["iso_diamond_w"] = dlg.iso_diamond_w;
  j["iso_diamond_h"] = dlg.iso_diamond_h;
  j["tilesets"] = nlohmann::json::array({{{"first_gid", 0}, {"source", dlg.tileset_source}}});
  j["layers"] = nlohmann::json::array({{{"name", dlg.layer_name}, {"objects", nlohmann::json::array()}}});

  if (const std::expected<void, std::string> written = corundum::core::write_json(dest, j); !written)
    return std::unexpected(written.error());
  return dest;
}

} // namespace tools::tilesmith
