// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "render_portal.hpp"
#include "coords.hpp"
#include "editor_state.hpp"
#include "undo.hpp"
#include <algorithm>
#include <array>
#include <corundum/core/math/isometric.hpp>
#include <corundum/toolkit/widgets/imgui_packing.hpp>
#include <corundum/toolkit/widgets/scoped.hpp>
#include <corundum/world/portals/portal.hpp>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <imgui.h>
#include <string>
#include <utility>

namespace tools::tilesmith {

namespace {

using corundum::toolkit::widgets::packed_color;
using corundum::toolkit::widgets::ScopedPopupModal;
using corundum::toolkit::widgets::ScopedStyleColor;

constexpr float k_panel_width = 340.f;

/** Capacity of the target-path field's ImGui buffer, including its null terminator. */
constexpr int k_target_map_buffer_size = 256;

/** Convert tile-grid coords (col, row) to canvas screen position.
 *  Delegates the iso projection to corundum::core::math::tile_to_world so this
 *  stays in lockstep with engine entity/camera sites.
 */
inline ImVec2 tile_to_iso(const CanvasContext &ctx, float col_f, float row_f,
                          const corundum::core::math::IsometricParams &iso, float offset_x, float offset_y) noexcept {
  const auto w = corundum::core::math::tile_to_world(col_f, row_f, 0, iso);
  return {ctx.origin.x + w.x - offset_x, ctx.origin.y + w.y - offset_y};
}

void draw_iso_portal(const CanvasContext &ctx, float col, float row, float w_tiles, float h_tiles,
                     const corundum::core::math::IsometricParams &iso, float offset_x, float offset_y, ImU32 fill,
                     ImU32 outline) noexcept {
  const ImVec2 top = tile_to_iso(ctx, col, row, iso, offset_x, offset_y);
  const ImVec2 right = tile_to_iso(ctx, col + w_tiles, row, iso, offset_x, offset_y);
  const ImVec2 bottom = tile_to_iso(ctx, col + w_tiles, row + h_tiles, iso, offset_x, offset_y);
  const ImVec2 left = tile_to_iso(ctx, col, row + h_tiles, iso, offset_x, offset_y);
  ctx.dl->AddQuadFilled(top, right, bottom, left, fill);
  ctx.dl->AddQuad(top, right, bottom, left, outline, 1.f);
}

/** Marks the map changed and records the portal edit as an undo checkpoint. */
void record_portal_edit(EditorState &state) {
  state.dirty = true;
  push_undo_checkpoint(state);
}

void edit_target_map(EditorState &state, corundum::world::Portal &portal) {
  std::array<char, k_target_map_buffer_size> buf{};
  std::copy_n(portal.target_map.c_str(),
              std::min(static_cast<int>(portal.target_map.size()), k_target_map_buffer_size - 1), buf.data());
  ImGui::SetNextItemWidth(k_panel_width - 16.f);

  if (ImGui::InputText("##target_map", buf.data(), k_target_map_buffer_size)) {
    portal.target_map = buf.data();
    state.dirty = true;
  }
  // The text edits live, so record one checkpoint when the edit finishes rather than one per keystroke.
  if (ImGui::IsItemDeactivatedAfterEdit())
    push_undo_checkpoint(state);
  ImGui::SameLine();
  ImGui::TextUnformatted("target");
}

void edit_spawn_cell(EditorState &state, corundum::world::Portal &portal) {
  ImGui::SetNextItemWidth(80.f);
  if (ImGui::InputInt("spawn col", &portal.spawn_col))
    record_portal_edit(state);
  ImGui::SameLine();
  ImGui::SetNextItemWidth(80.f);
  if (ImGui::InputInt("spawn row", &portal.spawn_row))
    record_portal_edit(state);
}

/** World-mode portals target a chunk in the overworld instead of a named map; both coordinates
 *  move together, so a single checkbox toggles the pair on and off.
 */
void edit_chunk_target(EditorState &state, corundum::world::Portal &portal) {
  bool chunk_target = portal.target_chunk_col >= 0 && portal.target_chunk_row >= 0;
  if (ImGui::Checkbox("chunk target", &chunk_target)) {
    portal.target_chunk_col = chunk_target ? 0 : -1;
    portal.target_chunk_row = chunk_target ? 0 : -1;
    record_portal_edit(state);
  }
  if (!chunk_target)
    return;
  ImGui::SameLine();
  ImGui::SetNextItemWidth(70.f);
  if (ImGui::InputInt("##chunk_col", &portal.target_chunk_col))
    record_portal_edit(state);
  ImGui::SameLine();
  ImGui::SetNextItemWidth(70.f);
  if (ImGui::InputInt("##chunk_row", &portal.target_chunk_row))
    record_portal_edit(state);
}

/** One dim line: the portal's trigger rect, in whole tiles, and its place in the portal list. */
void render_portal_summary(const EditorState &state, const corundum::world::Portal &portal) {
  const std::string summary = std::format(
      "rect: col {}  row {}  w {}  h {}  [portal {}/{}]", static_cast<int>(portal.col), static_cast<int>(portal.row),
      static_cast<int>(portal.w), static_cast<int>(portal.h), state.selected_portal + 1, state.portals.size());
  const ScopedStyleColor dim_text{ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled)};
  ImGui::TextUnformatted(summary.c_str());
}

/** Remove portal deletes the selected portal; both buttons close the popup. */
void render_portal_buttons(EditorState &state) {
  if (ImGui::Button("Remove portal")) {
    state.portals.erase(state.portals.begin() + state.selected_portal);
    state.selected_portal = -1;
    record_portal_edit(state);
    ImGui::CloseCurrentPopup();
  }
  ImGui::SetItemDefaultFocus();
  ImGui::SameLine();
  if (ImGui::Button("Cancel", ImVec2{120.f, 0.f})) {
    state.show_portals_popup = false;
    ImGui::CloseCurrentPopup();
  }
}

} // namespace

void render_portals(CanvasContext ctx, const EditorState &state) {
  if (state.map.tilesets.empty())
    return;

  const int dw = effective_diamond_w(state.map);
  const int dh = effective_diamond_h(state.map);
  const auto iso =
      corundum::core::math::compute_isometric_params(dw, dh, state.map.height, state.canvas.scale, state.elev_step_px);

  for (int i = 0; std::cmp_less(i, state.portals.size()); ++i) {
    const auto &p = state.portals[i];
    const bool selected = (i == state.selected_portal);

    draw_iso_portal(ctx, p.col, p.row, p.w, p.h, iso, state.canvas.offset_x, state.canvas.offset_y,
                    selected ? packed_color(0, 200, 200, 80) : packed_color(0, 200, 200, 45),
                    selected ? packed_color(0, 220, 220, 255) : packed_color(0, 220, 220, 180));

    // Label at the top corner of the portal rhombus
    const ImVec2 text_pos = tile_to_iso(ctx, p.col, p.row, iso, state.canvas.offset_x, state.canvas.offset_y);
    const std::string stem = std::filesystem::path(p.target_map).stem().string();
    std::string label;
    if (p.return_to_world)
      label = std::format("-> overworld @ ({},{})", p.spawn_col, p.spawn_row);
    else if (p.target_chunk_col >= 0)
      label =
          std::format("-> chunk ({},{}) @ ({},{})", p.target_chunk_col, p.target_chunk_row, p.spawn_col, p.spawn_row);
    else
      label = std::format("-> {} @ ({},{})", stem, p.spawn_col, p.spawn_row);
    ctx.dl->AddText({text_pos.x + 3.f, text_pos.y + 2.f},
                    selected ? packed_color(0, 255, 255, 255) : packed_color(0, 220, 220, 200), label.c_str());
  }
}

void render_portal_preview(CanvasContext ctx, const EditorState &state) {
  if (!state.portal_dragging || state.map.tilesets.empty())
    return;

  const int dw = effective_diamond_w(state.map);
  const int dh = effective_diamond_h(state.map);
  const auto iso =
      corundum::core::math::compute_isometric_params(dw, dh, state.map.height, state.canvas.scale, state.elev_step_px);

  const int col = std::min(state.portal_drag_anchor_col, state.portal_drag_cur_col);
  const int row = std::min(state.portal_drag_anchor_row, state.portal_drag_cur_row);
  const int w = std::abs(state.portal_drag_cur_col - state.portal_drag_anchor_col) + 1;
  const int h = std::abs(state.portal_drag_cur_row - state.portal_drag_anchor_row) + 1;
  draw_iso_portal(ctx, static_cast<float>(col), static_cast<float>(row), static_cast<float>(w), static_cast<float>(h),
                  iso, state.canvas.offset_x, state.canvas.offset_y, packed_color(0, 220, 220, 40),
                  packed_color(0, 220, 220, 230));
}

void render_portal_panel(EditorState &state) {
  if (!state.show_portals || state.selected_portal < 0 ||
      std::cmp_greater_equal(state.selected_portal, state.portals.size()))
    return;

  if (state.show_portals_popup) {
    ImGui::OpenPopup("Portal");
    state.show_portals_popup = false;
  }

  const ScopedPopupModal portal_popup{"Portal", ImGuiWindowFlags_None};
  if (!portal_popup)
    return;

  corundum::world::Portal &portal = state.portals[static_cast<std::size_t>(state.selected_portal)];
  edit_target_map(state, portal);
  edit_spawn_cell(state, portal);
  edit_chunk_target(state, portal);
  if (ImGui::Checkbox("return to world", &portal.return_to_world))
    record_portal_edit(state);
  render_portal_summary(state, portal);
  render_portal_buttons(state);
}

} // namespace tools::tilesmith
