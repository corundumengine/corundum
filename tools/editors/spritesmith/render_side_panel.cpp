// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "render_side_panel.hpp"
#include "editor_helpers.hpp"
#include "editor_state.hpp"
#include "layout.hpp"
#include <algorithm>
#include <array>
#include <corundum/sprites/atlas_clips.hpp>
#include <corundum/sprites/sprite.hpp>
#include <corundum/toolkit/widgets/fonts.hpp>
#include <corundum/toolkit/widgets/list.hpp>
#include <corundum/toolkit/widgets/scoped.hpp>
#include <corundum/toolkit/widgets/text.hpp>
#include <corundum/toolkit/widgets/ui_theme.hpp>
#include <cstddef>
#include <format>
#include <imgui.h>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tools::spritesmith {

namespace {

using namespace corundum::sprites;
using corundum::toolkit::widgets::index_from_row;
using corundum::toolkit::widgets::row_from_index;
using corundum::toolkit::widgets::ScopedChild;
using corundum::toolkit::widgets::ScopedDisabled;
using corundum::toolkit::widgets::ScopedFixedWindow;
using corundum::toolkit::widgets::ScopedStyleColor;
using corundum::toolkit::widgets::select_from_list;
using corundum::toolkit::widgets::show_tooltip;
using corundum::toolkit::widgets::text_disabled;

constexpr ImVec4 k_panel_background{30.f / 255.f, 30.f / 255.f, 40.f / 255.f, 1.f};

// Shared helpers

void input_text_field(const char *label, std::string &value, EditorState &state, float width = 0.f) {
  std::array<char, 512> buf{};
  std::copy_n(value.c_str(), std::min(value.size(), buf.size() - 1), buf.data());
  if (width > 0.f)
    ImGui::SetNextItemWidth(width);
  if (ImGui::InputText(label, buf.data(), buf.size())) {
    value = buf.data();
    state.dirty = true;
  }
}

/** A green start button while `recording` is false and a red stop button while it is true; a click flips it. */
void record_button(bool &recording, const char *start_label, const char *stop_label) {
  constexpr ImVec4 k_stop_color{0.65f, 0.1f, 0.1f, 1.f};
  constexpr ImVec4 k_start_color{0.1f, 0.45f, 0.1f, 1.f};
  const ScopedStyleColor record_tint{ImGuiCol_Button, recording ? k_stop_color : k_start_color};
  if (ImGui::Button(recording ? stop_label : start_label))
    recording = !recording;
}

void frame_list(std::vector<FrameCoord> &frames, EditorState &state, const char *id) {
  const float list_h = std::min(120.f, (static_cast<float>(frames.size()) * 20.f) + 8.f);
  const ScopedChild frame_rows{id, {0.f, list_h}, ImGuiChildFlags_Borders};
  for (int i = 0; std::cmp_less(i, frames.size()); ++i) {
    ImGui::TextUnformatted(std::format("{:2}: ({}, {})", i + 1, frames[i].col, frames[i].row).c_str());
    ImGui::SameLine();
    const std::string xlbl = std::format("X##fl{}_{}", id, i);
    if (ImGui::SmallButton(xlbl.c_str())) {
      frames.erase(frames.begin() + i);
      --i;
      state.dirty = true;
    }
  }
  if (frames.empty())
    text_disabled("(no frames)");
}

// Sheet configuration (common)

/** Atlas mode is a distinct, read-only-geometry sheet type; it can't toggle into a grid mode
 *  (there's no grid to switch to), so it gets its own minimal config header.
 */
void render_atlas_sheet_config(const EditorState &state) {
  ImGui::SeparatorText("Atlas (read-only)");
  text_disabled(std::format("Image: {}", state.image_path));
  if (state.image_pixel_w > 0)
    text_disabled(std::format("Size: {} x {} px", state.image_pixel_w, state.image_pixel_h));
  text_disabled(std::format("Sprites: {}", state.atlas_sprites.size()));
  text_disabled(std::format("Source: {}", state.json_path.string()));
  const auto sidecar = corundum::sprites::atlas_clips_sidecar_path(state.json_path);
  text_disabled(std::format("Save target: {}", sidecar.filename().string()));
}

/** The grid's frame size, offset and spacing, each clamped to its minimum. */
void render_grid_config(EditorState &state) {
  ImGui::SeparatorText("Grid");
  ImGui::SetNextItemWidth(80.f);
  if (ImGui::InputInt("Frame W##fw", &state.frame_width))
    state.frame_width = std::max(1, state.frame_width);
  ImGui::SameLine();
  ImGui::SetNextItemWidth(80.f);
  if (ImGui::InputInt("Frame H##fh", &state.frame_height))
    state.frame_height = std::max(1, state.frame_height);

  ImGui::SetNextItemWidth(80.f);
  ImGui::InputInt("Offset X##ox", &state.offset_x);
  state.offset_x = std::max(0, state.offset_x);
  ImGui::SameLine();
  ImGui::SetNextItemWidth(80.f);
  ImGui::InputInt("Offset Y##oy", &state.offset_y);
  state.offset_y = std::max(0, state.offset_y);

  ImGui::SetNextItemWidth(80.f);
  ImGui::InputInt("Spacing X##sx", &state.spacing_x);
  state.spacing_x = std::max(0, state.spacing_x);
  ImGui::SameLine();
  ImGui::SetNextItemWidth(80.f);
  ImGui::InputInt("Spacing Y##sy", &state.spacing_y);
  state.spacing_y = std::max(0, state.spacing_y);

  if (state.image_pixel_w > 0)
    text_disabled(std::format("Image: {} x {} px", state.image_pixel_w, state.image_pixel_h));
}

void render_sheet_config(EditorState &state) {
  ImGui::SeparatorText("Sheet");

  // Mode toggle — Atlas is not offered here; it's a read-only geometry source, not something
  // a grid sheet converts into or out of.
  if (ImGui::RadioButton("Character", state.mode == SheetMode::Character)) {
    state.mode = SheetMode::Character;
    state.dirty = true;
  }
  ImGui::SameLine();
  if (ImGui::RadioButton("Sprite Sheet", state.mode == SheetMode::SpriteSheet)) {
    state.mode = SheetMode::SpriteSheet;
    state.dirty = true;
  }

  input_text_field("Sheet ID##sid", state.sheet_id, state);
  input_text_field("Image Path##img", state.image_path, state);

  {
    std::array<char, 512> pbuf{};
    const std::string pstr = state.json_path.string();
    std::copy_n(pstr.c_str(), std::min(pstr.size(), pbuf.size() - 1), pbuf.data());
    if (ImGui::InputText("Save Path##sp", pbuf.data(), pbuf.size()))
      state.json_path = pbuf.data();
  }

  render_grid_config(state);
}

// Character mode: compass-grid animation selector

/** One animation slot's button: what it selects, its visible label and its ImGui ID suffix.
 *  AnimId::Count is the sentinel for the compass's blank centre cell.
 */
struct CompassEntry {
  AnimId id;
  const char *label;
  const char *imgui_id;
};

// Each row names its type: the nested-brace form needs an outer trailing comma for
// clang-tidy, and clang-format then splits the braces onto separate lines.
/** 3×3 compass grid: [NW N NE / W _ E / SW S SE] */
constexpr std::array<CompassEntry, 9> k_compass{
    CompassEntry{.id = AnimId::NorthWest, .label = "NW", .imgui_id = "##d_nw"},
    CompassEntry{.id = AnimId::North, .label = "N", .imgui_id = "##d_n"},
    CompassEntry{.id = AnimId::NorthEast, .label = "NE", .imgui_id = "##d_ne"},
    CompassEntry{.id = AnimId::West, .label = "W", .imgui_id = "##d_w"},
    CompassEntry{.id = AnimId::Count, .label = "", .imgui_id = "##d_c"},
    CompassEntry{.id = AnimId::East, .label = "E", .imgui_id = "##d_e"},
    CompassEntry{.id = AnimId::SouthWest, .label = "SW", .imgui_id = "##d_sw"},
    CompassEntry{.id = AnimId::South, .label = "S", .imgui_id = "##d_s"},
    CompassEntry{.id = AnimId::SouthEast, .label = "SE", .imgui_id = "##d_se"},
};

/** The non-directional fallback, also used by single-sheet sprites; it sits below the compass. */
constexpr CompassEntry k_default_slot{.id = AnimId::Default, .label = "Default", .imgui_id = "##d_def"};

constexpr float k_anim_button_height = 22.f;

/** Highlighted when selected, green when the slot has frames, otherwise the style's button colour. */
[[nodiscard]] ImVec4 anim_button_color(bool selected, bool has_frames) {
  constexpr ImVec4 k_selected_color{0.25f, 0.55f, 0.85f, 1.f};
  constexpr ImVec4 k_populated_color{0.2f, 0.35f, 0.2f, 1.f};
  if (selected)
    return k_selected_color;
  if (has_frames)
    return k_populated_color;
  return ImGui::GetStyleColorVec4(ImGuiCol_Button);
}

/** A slot with frames shows `*` after its label. A click selects the slot and stops recording. */
void anim_slot_button(const SpriteDefinition &sp, const CompassEntry &slot, ImVec2 size_px, EditorState &state) {
  const bool selected = state.selected_anim == slot.id;
  const bool has_frames = !sp.anim_frames[static_cast<std::size_t>(slot.id)].empty();
  const ScopedStyleColor slot_tint{ImGuiCol_Button, anim_button_color(selected, has_frames)};
  const std::string full_id = std::format("{}{}{}", slot.label, has_frames ? "*" : "", slot.imgui_id);
  if (ImGui::Button(full_id.c_str(), size_px)) {
    state.selected_anim = slot.id;
    state.anim_recording = false;
  }
}

void render_compass(const SpriteDefinition &sp, EditorState &state) {
  constexpr ImVec2 k_button_size{46.f, k_anim_button_height};
  constexpr float k_button_gap = 4.f;
  for (std::size_t i = 0; i < k_compass.size(); ++i) {
    if (i % 3 != 0)
      ImGui::SameLine(0.f, k_button_gap);

    const CompassEntry &slot = k_compass[i];
    if (slot.id == AnimId::Count) {
      ImGui::Dummy(k_button_size);
      continue;
    }
    anim_slot_button(sp, slot, k_button_size, state);
  }
}

void render_anim_section(SpriteDefinition &sp, EditorState &state) {
  ImGui::SeparatorText("Animation");

  render_compass(sp, state);
  ImGui::Spacing();
  anim_slot_button(sp, k_default_slot, {-1.f, k_anim_button_height}, state);
  ImGui::Spacing();

  std::vector<FrameCoord> &frames = sp.anim_frames[static_cast<std::size_t>(state.selected_anim)];
  record_button(state.anim_recording, "● Record##ar", "■ Stop##ar");
  ImGui::SameLine();
  if (ImGui::Button("Clear##ac")) {
    frames.clear();
    state.dirty = true;
  }

  frame_list(frames, state, "##chr_frames");
}

// Character mode

/** The sprite list with its Add and Remove buttons. */
void render_sprite_list(EditorState &state) {
  {
    const float list_h = 110.f;
    const ScopedChild sprite_rows{"##sprlist", {0.f, list_h}, ImGuiChildFlags_Borders};
    const auto sprite_label = [&sprites = state.sprites](std::size_t row) -> std::string_view {
      const std::string &name = sprites[row].name;
      if (name.empty())
        return "(unnamed)";
      return name;
    };
    if (const auto clicked_row =
            select_from_list(state.sprites.size(), sprite_label, row_from_index(state.selected_sprite))) {
      state.selected_sprite = index_from_row(*clicked_row);
      state.anim_recording = false;
    }
  }

  if (ImGui::Button("+ Add##sa")) {
    SpriteDefinition sp;
    sp.name = "sprite_" + std::to_string(state.sprites.size());
    state.sprites.push_back(std::move(sp));
    state.selected_sprite = static_cast<int>(state.sprites.size()) - 1;
    state.dirty = true;
  }
  ImGui::SameLine();
  const ScopedDisabled no_sprite_selected{state.selected_sprite < 0};
  if (ImGui::Button("- Remove##sr") && state.selected_sprite >= 0) {
    state.sprites.erase(state.sprites.begin() + state.selected_sprite);
    state.selected_sprite = std::min(state.selected_sprite, static_cast<int>(state.sprites.size()) - 1);
    state.dirty = true;
  }
}

/** The collision patch on the ground, in tiles. Unrelated to Frame cells: that slices the
 *  artwork, this is what the entity actually occupies.
 */
void render_footprint_fields(SpriteDefinition &sp, EditorState &state) {
  ImGui::TextUnformatted("Footprint (tiles):");
  ImGui::SetNextItemWidth(120.f);
  if (ImGui::InputFloat("W##fpw", &sp.footprint_col_span, 0.05f, 0.f, "%.2f")) {
    sp.footprint_col_span = std::max(0.f, sp.footprint_col_span);
    state.dirty = true;
  }
  ImGui::SameLine();
  ImGui::SetNextItemWidth(120.f);
  if (ImGui::InputFloat("D##fpd", &sp.footprint_row_span, 0.05f, 0.f, "%.2f")) {
    sp.footprint_row_span = std::max(0.f, sp.footprint_row_span);
    state.dirty = true;
  }
  text_disabled("Ground patch: W spans columns, D spans rows. Centred on the feet line.");
}

void render_sprite_properties(SpriteDefinition &sp, EditorState &state) {
  ImGui::SeparatorText("Properties");
  {
    std::array<char, 512> name_buf{};
    std::copy_n(sp.name.c_str(), std::min(sp.name.size(), name_buf.size() - 1), name_buf.data());
    if (ImGui::InputText("Name##sn", name_buf.data(), name_buf.size()) && name_buf[0] != '\0') {
      sp.name = name_buf.data();
      state.dirty = true;
    }
  }

  // Grid cells the artwork covers — a slicing property of the sheet, not collision. A
  // creature drawn across two cells gets 2 here; the preview then shows those cells.
  ImGui::TextUnformatted("Frame cells:");
  ImGui::SetNextItemWidth(70.f);
  if (ImGui::InputInt("X##cs", &sp.col_span))
    sp.col_span = std::max(1, sp.col_span);
  ImGui::SameLine();
  ImGui::SetNextItemWidth(70.f);
  if (ImGui::InputInt("Y##rs", &sp.row_span))
    sp.row_span = std::max(1, sp.row_span);

  if (ImGui::SliderFloat("Walk Offset##wo", &sp.walk_around_offset, 0.f, 1.f, "%.2f"))
    state.dirty = true;

  ImGui::SetNextItemWidth(120.f);
  if (ImGui::InputFloat("FPS##sfps", &sp.fps, 0.f, 0.f, "%.1f")) {
    sp.fps = std::max(0.f, sp.fps);
    state.dirty = true;
  }
  ImGui::SameLine();
  text_disabled("(?)");
  if (ImGui::IsItemHovered())
    show_tooltip("Playback rate for this sprite's animations.\n0 = use engine default (~6.7 fps).");

  render_footprint_fields(sp, state);

  ImGui::Checkbox("Show collision box##scb", &state.show_collision_box);
}

void render_character_section(EditorState &state) {
  ImGui::SeparatorText("Sprites");
  render_sprite_list(state);

  if (state.selected_sprite < 0 || std::cmp_greater_equal(state.selected_sprite, state.sprites.size()))
    return;

  auto &sp = state.sprites[static_cast<std::size_t>(state.selected_sprite)];
  render_sprite_properties(sp, state);
  render_anim_section(sp, state);
}

// Sprite Sheet mode

/** The animation clip list with its Add and Remove buttons. */
void render_clip_list(EditorState &state) {
  {
    const float list_h = 90.f;
    const ScopedChild clip_rows{"##cliplist", {0.f, list_h}, ImGuiChildFlags_Borders};
    const auto clip_label = [&clips = state.anim_clips](std::size_t row) -> std::string_view {
      return clips[row].name;
    };
    if (const auto clicked_row =
            select_from_list(state.anim_clips.size(), clip_label, row_from_index(state.selected_clip))) {
      state.selected_clip = index_from_row(*clicked_row);
      state.clip_recording = false;
    }
  }

  if (ImGui::Button("+ Add##ca")) {
    AnimClip clip;
    clip.name = "clip_" + std::to_string(state.anim_clips.size());
    state.anim_clips.push_back(std::move(clip));
    state.selected_clip = static_cast<int>(state.anim_clips.size()) - 1;
    state.dirty = true;
  }
  ImGui::SameLine();
  const ScopedDisabled no_clip_selected{state.selected_clip < 0};
  if (ImGui::Button("- Remove##cr") && state.selected_clip >= 0) {
    state.anim_clips.erase(state.anim_clips.begin() + state.selected_clip);
    state.selected_clip = std::min(state.selected_clip, static_cast<int>(state.anim_clips.size()) - 1);
    state.dirty = true;
  }
}

void render_sprite_sheet_section(EditorState &state) {
  ImGui::SeparatorText("Grid Dimensions");
  ImGui::SetNextItemWidth(80.f);
  if (ImGui::InputInt("Columns##tc", &state.columns))
    state.columns = std::max(0, state.columns);
  ImGui::SameLine();
  ImGui::SetNextItemWidth(80.f);
  if (ImGui::InputInt("Rows##tr", &state.rows))
    state.rows = std::max(0, state.rows);

  ImGui::SeparatorText("Animation Clips");
  ImGui::SetNextItemWidth(80.f);
  ImGui::InputInt("FPS##fps", &state.anim_fps);
  state.anim_fps = std::max(1, state.anim_fps);

  render_clip_list(state);

  if (state.selected_clip < 0 || std::cmp_greater_equal(state.selected_clip, state.anim_clips.size()))
    return;

  auto &clip = state.anim_clips[static_cast<std::size_t>(state.selected_clip)];
  input_text_field("Clip Name##cn", clip.name, state);

  record_button(state.clip_recording, "● Record##cr2", "■ Stop##cr2");
  ImGui::SameLine();
  if (ImGui::Button("Clear##cc")) {
    clip.frames.clear();
    state.dirty = true;
  }

  frame_list(clip.frames, state, "##ts_frames");
}

// Atlas mode: read-only sprite list + sidecar-backed clips

void atlas_frame_list(EditorState &state) {
  auto &frames = state.atlas_clips[static_cast<std::size_t>(state.selected_atlas_clip)].frames;
  const float list_h = std::min(120.f, (static_cast<float>(frames.size()) * 20.f) + 8.f);
  const ScopedChild frame_rows{"##atlas_frames", {0.f, list_h}, ImGuiChildFlags_Borders};
  for (int i = 0; std::cmp_less(i, frames.size()); ++i) {
    const bool dangling = !state.atlas_name_to_index.contains(frames[static_cast<std::size_t>(i)]);
    if (dangling)
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{0.9f, 0.4f, 0.3f, 1.f});
    ImGui::TextUnformatted(std::format("{:2}: {}", i + 1, frames[static_cast<std::size_t>(i)]).c_str());
    if (dangling) {
      ImGui::PopStyleColor();
      ImGui::SameLine();
      text_disabled("(missing)");
    }
    ImGui::SameLine();
    const std::string xlbl = std::format("X##atlasfl_{}", i);
    if (ImGui::SmallButton(xlbl.c_str())) {
      frames.erase(frames.begin() + i);
      --i;
      record_atlas_edit(state);
    }
  }
  if (frames.empty())
    text_disabled("(no frames)");
}

void render_atlas_sprite_list(EditorState &state) {
  const float list_h = 110.f;
  const ScopedChild sprite_rows{"##atlas_sprlist", {0.f, list_h}, ImGuiChildFlags_Borders};
  const auto sprite_label = [&sprites = state.atlas_sprites](std::size_t row) -> std::string_view {
    return sprites[row].name;
  };
  if (const auto clicked_row =
          select_from_list(state.atlas_sprites.size(), sprite_label, row_from_index(state.selected_atlas_sprite)))
    state.selected_atlas_sprite = index_from_row(*clicked_row);
}

/** The atlas clip list with its Add and Remove buttons. */
void render_atlas_clip_list(EditorState &state) {
  {
    const float list_h = 90.f;
    const ScopedChild clip_rows{"##atlas_cliplist", {0.f, list_h}, ImGuiChildFlags_Borders};
    const auto clip_label = [&clips = state.atlas_clips](std::size_t row) -> std::string_view {
      return clips[row].name;
    };
    if (const auto clicked_row =
            select_from_list(state.atlas_clips.size(), clip_label, row_from_index(state.selected_atlas_clip))) {
      state.selected_atlas_clip = index_from_row(*clicked_row);
      state.atlas_clip_recording = false;
    }
  }

  if (ImGui::Button("+ Add##aca")) {
    AtlasAnimClip clip;
    clip.name = "clip_" + std::to_string(state.atlas_clips.size());
    state.atlas_clips.push_back(std::move(clip));
    state.selected_atlas_clip = static_cast<int>(state.atlas_clips.size()) - 1;
    record_atlas_edit(state);
  }
  ImGui::SameLine();
  const ScopedDisabled no_clip_selected{state.selected_atlas_clip < 0};
  if (ImGui::Button("- Remove##acr") && state.selected_atlas_clip >= 0) {
    state.atlas_clips.erase(state.atlas_clips.begin() + state.selected_atlas_clip);
    state.selected_atlas_clip = std::min(state.selected_atlas_clip, static_cast<int>(state.atlas_clips.size()) - 1);
    record_atlas_edit(state);
  }
}

void render_atlas_section(EditorState &state) {
  ImGui::SeparatorText("Sprites");
  render_atlas_sprite_list(state);

  ImGui::SeparatorText("Animation Clips");
  render_atlas_clip_list(state);

  if (state.selected_atlas_clip < 0 || std::cmp_greater_equal(state.selected_atlas_clip, state.atlas_clips.size()))
    return;

  auto &clip = state.atlas_clips[static_cast<std::size_t>(state.selected_atlas_clip)];

  {
    std::array<char, 512> name_buf{};
    std::copy_n(clip.name.c_str(), std::min(clip.name.size(), name_buf.size() - 1), name_buf.data());
    if (ImGui::InputText("Clip Name##acn", name_buf.data(), name_buf.size()) && name_buf[0] != '\0') {
      clip.name = name_buf.data();
      record_atlas_edit(state);
    }
  }

  ImGui::SetNextItemWidth(80.f);
  if (ImGui::InputInt("FPS##acfps", &clip.fps)) {
    clip.fps = std::max(1, clip.fps);
    record_atlas_edit(state);
  }

  record_button(state.atlas_clip_recording, "● Record##acr2", "■ Stop##acr2");
  ImGui::SameLine();
  if (ImGui::Button("Clear##acc")) {
    clip.frames.clear();
    record_atlas_edit(state);
  }

  atlas_frame_list(state);
}

} // namespace

// Public entry point

void render_side_panel(EditorState &state, const corundum::toolkit::widgets::FontHandles & /*fonts*/,
                       const corundum::toolkit::widgets::ThemeColors & /*theme*/) {
  const ScopedFixedWindow side_panel{"##panel",
                                     {
                                         .position = {static_cast<float>(CANVAS_W), 0.f},
                                         .size = {static_cast<float>(PANEL_W), static_cast<float>(PANEL_H)},
                                     },
                                     {.background = k_panel_background, .border_px = 1.f, .padding_px = {8.f, 8.f}}};
  // The bordered lists below are sized for zero inner padding; ImGui's default 8 px would hide rows.
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{0.f, 0.f});

  if (state.mode == SheetMode::Atlas) {
    render_atlas_sheet_config(state);
    ImGui::Spacing();
    render_atlas_section(state);
  } else {
    render_sheet_config(state);
    ImGui::Spacing();
    if (state.mode == SheetMode::Character)
      render_character_section(state);
    else
      render_sprite_sheet_section(state);
  }

  ImGui::PopStyleVar();
}

} // namespace tools::spritesmith
