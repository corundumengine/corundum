// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "render_status_bar.hpp"
#include "editor_helpers.hpp"
#include "editor_state.hpp"
#include "layout.hpp"
#include <corundum/toolkit/widgets/imgui_packing.hpp>
#include <corundum/toolkit/widgets/scoped.hpp>
#include <cstddef>
#include <format>
#include <imgui.h>
#include <string>
#include <string_view>
#include <utility>

namespace tools::spritesmith {

namespace {

[[nodiscard]] std::string_view mode_label(SheetMode mode) {
  switch (mode) {
    case SheetMode::Character: return "Character";
    case SheetMode::SpriteSheet: return "Sprite Sheet";
    case SheetMode::Atlas: return "Atlas";
  }
  return "Atlas";
}

/** The status line's tail: recording outranks unsaved changes, and a saved sheet shows nothing. */
[[nodiscard]] std::string_view session_marker(const EditorState &state) {
  if (is_recording(state))
    return "  [● RECORDING]";
  if (state.dirty)
    return "  *";
  return "";
}

} // namespace

void render_status_bar(const EditorState &state) {
  const ImGuiIO &io = ImGui::GetIO();
  ImGui::SetCursorPos({0.f, static_cast<float>(CANVAS_H) + ImGui::GetFrameHeight()});
  const corundum::toolkit::widgets::ScopedChild status_bar{
      "##statusbar",
      {io.DisplaySize.x, static_cast<float>(STATUS_H)},
      ImGuiChildFlags_None,
      corundum::toolkit::widgets::imgui_flags({ImGuiWindowFlags_NoScrollbar, ImGuiWindowFlags_NoScrollWithMouse})};

  const std::string file = state.json_path.empty() ? "Untitled" : state.json_path.filename().string();

  std::string hover_str;
  if (state.mode == SheetMode::Atlas) {
    if (state.hover_sprite >= 0 && std::cmp_less(state.hover_sprite, state.atlas_sprites.size())) {
      const auto &s = state.atlas_sprites[static_cast<std::size_t>(state.hover_sprite)];
      hover_str = std::format("  [{} ({},{} {}x{})]", s.name, s.x, s.y, s.w, s.h);
    }
  } else if (state.hover_col >= 0) {
    const int gid = state.hover_col + (state.hover_row * state.columns);
    hover_str = std::format("  [col:{} row:{} gid:{}]", state.hover_col, state.hover_row, gid);
  }

  const std::string text = std::format("[{}]  {}{}{}  [Ctrl+S to save]  [Q/Esc to quit]", mode_label(state.mode), file,
                                       hover_str, session_marker(state));

  ImGui::SetCursorPosX(15.f);
  ImGui::TextUnformatted(text.c_str());
}

} // namespace tools::spritesmith
