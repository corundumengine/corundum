// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "render_status_bar.hpp"
#include "editor_state.hpp"
#include "layout.hpp"
#include "status_labels.hpp"
#include <corundum/toolkit/widgets/imgui_packing.hpp>
#include <corundum/toolkit/widgets/ui_theme.hpp>
#include <corundum/world/tilemap/tilemap.hpp>
#include <format>
#include <imgui.h>
#include <optional>
#include <string_view>

namespace tools::tilesmith {

using namespace corundum::toolkit::widgets;

namespace {
/** Draws one status-bar segment in `role`'s colour, after a muted "|" separator unless `first`.
 *  An empty `text` draws nothing, separator included, so a label with nothing to report leaves no
 *  stray "|".
 */
void segment(const ThemeColors &theme, TextRole role, std::string_view text, bool first = false) {
  if (text.empty())
    return;
  if (!first) {
    ImGui::SameLine();
    text_role(theme, TextRole::Muted, "|");
    ImGui::SameLine();
  }
  text_role(theme, role, text);
}
} // namespace

void render_status_bar(const EditorState &state, const ThemeColors &theme) {
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{4.f, 4.f});
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
  ImGui::SetNextWindowPos(ImVec2{0.f, static_cast<float>(k_menu_h + CANVAS_H)});
  ImGui::SetNextWindowSize(ImVec2{static_cast<float>(WINDOW_W), static_cast<float>(STATUS_H)});
  ImGui::Begin("##statusbar", nullptr,
               imgui_flags({
                   ImGuiWindowFlags_NoResize,
                   ImGuiWindowFlags_NoMove,
                   ImGuiWindowFlags_NoCollapse,
                   ImGuiWindowFlags_NoScrollbar,
                   ImGuiWindowFlags_NoSavedSettings,
                   ImGuiWindowFlags_NoBringToFrontOnFocus,
                   ImGuiWindowFlags_NoTitleBar,
                   ImGuiWindowFlags_NoMouseInputs,
               }));
  ImGui::PopStyleVar(2);

  const corundum::world::tilemap::Tilemap &map = state.map;
  const std::optional<HoveredCell> hovered =
      find_hovered_cell(map, state.active_layer, {.col = state.hover_tile_col, .row = state.hover_tile_row});

  ImGui::SetCursorPosX(15.0f);
  segment(theme, TextRole::Normal, layer_label(map, state.active_layer), /*first=*/true);
  segment(theme, TextRole::Normal, selected_tile_label(map, state.selected_gid));
  if (hovered.has_value())
    segment(theme, TextRole::Muted, hover_label(map, *hovered));
  segment(theme, TextRole::Muted, flip_label(state.selected_flip));
  if (state.show_elevation)
    segment(theme, TextRole::Accent, elevation_label(map, state.selected_elevation, hovered));
  if (state.show_ramps)
    segment(theme, TextRole::Accent, ramp_label(state.selected_ramp_axis));
  if (state.show_walkability)
    segment(theme, TextRole::Accent, std::format("[walkability: max_step {}]", state.max_step_height));
  segment(theme, state.dirty ? TextRole::Warning : TextRole::Success, state.dirty ? "* unsaved" : "saved");
  segment(theme, TextRole::Muted, "[Cmd+S to save]  [G: grid]  [ESC or Q to quit]");

  ImGui::End();
}

} // namespace tools::tilesmith
