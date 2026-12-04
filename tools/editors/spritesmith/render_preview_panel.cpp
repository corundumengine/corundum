// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "render_preview_panel.hpp"
#include "editor_state.hpp"
#include "layout.hpp"
#include "render_anim_preview.hpp"
#include <corundum/platform/texture_cache.hpp>
#include <corundum/toolkit/host/tool_host.hpp>
#include <corundum/toolkit/widgets/scoped.hpp>
#include <corundum/toolkit/widgets/text.hpp>
#include <imgui.h>
#include <utility>

namespace tools::spritesmith {

namespace {

/** True when the current mode's selection names an existing sprite or clip. */
[[nodiscard]] bool has_preview_selection(const EditorState &state) {
  switch (state.mode) {
    case SheetMode::Character:
      return state.selected_sprite >= 0 && std::cmp_less(state.selected_sprite, state.sprites.size());
    case SheetMode::SpriteSheet:
      return state.selected_clip >= 0 && std::cmp_less(state.selected_clip, state.anim_clips.size());
    case SheetMode::Atlas:
      return state.selected_atlas_clip >= 0 && std::cmp_less(state.selected_atlas_clip, state.atlas_clips.size());
  }
  return false;
}

} // namespace

void render_preview_panel(corundum::toolkit::host::ToolHost &host, const EditorState &state,
                          const corundum::platform::TextureInfo &tex, float dt_seconds) {
  const corundum::toolkit::widgets::ScopedFixedWindow preview_window{
      "##preview",
      {
          .position = {static_cast<float>(CANVAS_W), static_cast<float>(PANEL_H)},
          .size = {static_cast<float>(PANEL_W), static_cast<float>(PREVIEW_H)},
      },
      {.border_px = 1.f}};

  ImGui::SeparatorText("Preview");

  const bool has_texture = tex.width > 0;
  const bool can_preview = has_texture && has_preview_selection(state);
  if (can_preview)
    render_anim_preview(state, host.imgui_id(tex.id), tex.width, tex.height, has_texture, dt_seconds);
  else
    corundum::toolkit::widgets::text_disabled("(select a sprite and animation)");
}

} // namespace tools::spritesmith
