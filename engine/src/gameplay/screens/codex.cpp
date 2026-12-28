// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <corundum/gameplay/screens/codex.hpp>
#include <corundum/gameplay/screens/hub_tabs.hpp>
#include <corundum/ui/font_family.hpp>

#include "gameplay/screens/screen_handlers.hpp"
#include "gameplay/screens/screen_input.hpp"

#include <corundum/core/math/vec.hpp>
#include <corundum/gameplay/codex/codex.hpp>
#include <corundum/gameplay/codex/registry.hpp>
#include <corundum/gameplay/gameplay.hpp>
#include <corundum/gameplay/screens/modes.hpp>
#include <corundum/input/actions.hpp>
#include <corundum/input/physical_input.hpp>
#include <corundum/platform/renderer.hpp>
#include <corundum/platform/resource_ids.hpp>
#include <corundum/ui/choice_cursor.hpp>
#include <corundum/ui/input_glyph.hpp>
#include <corundum/ui/nine_patch.hpp>
#include <corundum/ui/panel_style.hpp>
#include <corundum/ui/styled_text.hpp>
#include <corundum/ui/ui_draw.hpp>
#include <corundum/ui/word_wrap_styled.hpp>
#include <corundum/world/flags.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace corundum::gameplay::screens {

namespace {

std::string_view category_label(const codex::CodexEntry &entry) noexcept {
  return entry.category.empty() ? std::string_view{"Lore"} : std::string_view{entry.category};
}

/** One flattened list row: a category header or a selectable entry. */
struct CodexRow {
  bool header{false};

  std::string_view text{};

  int entry_index{};
};

struct CodexGeometry {
  float line_h{};
  float header_h{};
  float panel_x{};
  float panel_y{};
  float panel_w{};
  float panel_h{};
  float content_top{};
  float content_bottom{};
  float list_x{};
  float list_w{};
  float body_x{};
  float body_w{};

  /** Body lines that fit under the entry's title. */
  int body_rows{};

  int first_row{};
  int visible_rows{};
  int clamped_cursor{};
  std::vector<CodexRow> rows;
};

/** Flatten entries into header/entry rows and scroll the window to keep `cursor` visible. */
std::vector<CodexRow> build_codex_rows(const std::vector<codex::CodexEntry> &entries) {
  std::vector<CodexRow> rows;
  std::string_view last_category;
  for (int i = 0; std::cmp_less(i, entries.size()); ++i) {
    const std::string_view category = category_label(entries[static_cast<std::size_t>(i)]);
    if (rows.empty() || category != last_category) {
      rows.push_back(CodexRow{.header = true, .text = category, .entry_index = -1});
      last_category = category;
    }
    rows.push_back(CodexRow{.header = false, .text = entries[static_cast<std::size_t>(i)].title, .entry_index = i});
  }
  return rows;
}

/** Whether `index` is a currently-drawn row: inside both the scroll window and the row list. */
bool codex_row_visible(const CodexGeometry &geometry, int index) noexcept {
  return index < geometry.first_row + geometry.visible_rows && std::cmp_less(index, geometry.rows.size());
}

/** Screen y of drawn row `index`. */
float codex_row_y(const CodexGeometry &geometry, int index) noexcept {
  return geometry.content_top + (static_cast<float>(index - geometry.first_row) * geometry.line_h);
}

CodexGeometry compute_codex_geometry(const ui::PanelStyle &style, const CodexState &state, core::math::Vec2 viewport) {
  constexpr float k_pad = 20.f;
  constexpr float k_split_frac = 0.42f;

  CodexGeometry geometry{};
  geometry.line_h = std::max(style.line_spacing, static_cast<float>(style.font_size_body) + 4.f);
  geometry.header_h = std::max(geometry.line_h, static_cast<float>(style.font_size_speaker) + 4.f);
  const ui::PanelRect panel = ui::screen_panel_rect(viewport, style, hub_panel_top_inset(style));
  geometry.panel_w = panel.size.x;
  geometry.panel_h = panel.size.y;
  geometry.panel_x = panel.pos.x;
  geometry.panel_y = panel.pos.y;
  geometry.content_top = geometry.panel_y + k_pad + geometry.header_h + k_pad;
  geometry.content_bottom = geometry.panel_y + geometry.panel_h - k_pad - geometry.line_h - k_pad;
  geometry.list_w = geometry.panel_w * k_split_frac;
  geometry.list_x = geometry.panel_x + k_pad;
  geometry.body_x = geometry.panel_x + geometry.list_w + k_pad;
  geometry.body_w = geometry.panel_w - geometry.list_w - (k_pad * 2.f);
  const float content_h = geometry.content_bottom - geometry.content_top;
  geometry.body_rows = std::max(1, static_cast<int>((content_h - geometry.header_h) / geometry.line_h));

  geometry.clamped_cursor = std::clamp(state.cursor, 0, std::max(0, static_cast<int>(state.entries.size()) - 1));
  geometry.rows = build_codex_rows(state.entries);
  if (geometry.rows.empty())
    return geometry;

  const int cursor_row =
      static_cast<int>(std::ranges::find_if(geometry.rows,
                                            [&](const CodexRow &row) {
                                              return !row.header && row.entry_index == geometry.clamped_cursor;
                                            }) -
                       geometry.rows.begin());
  geometry.visible_rows = std::max(1, static_cast<int>(content_h / geometry.line_h));
  geometry.first_row = ui::clamp_scroll_to_cursor(state.list_scroll, cursor_row, static_cast<int>(geometry.rows.size()),
                                                  geometry.visible_rows);
  // The cursor skips headers, so a category's first entry brings its header into view with it.
  // Row 0 is always a header, so an entry always has a row above it.
  const bool header_hidden_above =
      geometry.first_row == cursor_row && geometry.rows[static_cast<std::size_t>(cursor_row - 1)].header;
  if (header_hidden_above && geometry.visible_rows > 1)
    --geometry.first_row;
  return geometry;
}

/** Word-wrap `selected`'s body to the detail pane, in the Quest family. */
std::vector<ui::StyledLine> wrap_codex_body(const platform::Renderer &renderer, const ui::PanelStyle &style,
                                            const CodexGeometry &geometry, const codex::CodexEntry &selected) {
  const ui::FontFamily &quest_fonts = style.family(ui::FontRole::Quest);
  const auto measure = [&](std::string_view text, ui::FontStyle font_style) -> float {
    return renderer.measure_text(quest_fonts.get(font_style), text, style.font_size_body);
  };
  return ui::wrap_styled(ui::parse_styled(selected.body), geometry.body_w, measure);
}

/** First body line that puts the last of `line_count` lines at the bottom of the pane. */
int last_body_scroll(const CodexGeometry &geometry, std::size_t line_count) noexcept {
  return std::max(0, static_cast<int>(line_count) - geometry.body_rows);
}

} // namespace

std::vector<codex::CodexEntry> build_codex_entries(const codex::Registry &registry, const world::FlagStore &flags) {
  std::vector<codex::CodexEntry> entries;
  for (const auto &[id, entry] : registry) {
    if (world::has_flag(flags, codex::flag_key(id)))
      entries.push_back(entry);
  }
  std::ranges::sort(entries, {}, [](const codex::CodexEntry &entry) {
    return std::tuple{std::string{category_label(entry)}, entry.title};
  });
  return entries;
}

void refresh_codex(CodexState &state, const codex::Registry &registry, const world::FlagStore &flags) {
  if (!state.dirty)
    return;
  state.entries = build_codex_entries(registry, flags);
  state.dirty = false;
  state.cursor = std::clamp(state.cursor, 0, std::max(0, static_cast<int>(state.entries.size()) - 1));
}

CodexLayout codex_panel_layout(const platform::Renderer &renderer, const ui::PanelStyle &style, const CodexState &state,
                               core::math::Vec2 viewport, input::InputDevice /*last_device*/) {
  const CodexGeometry geometry = compute_codex_geometry(style, state, viewport);

  CodexLayout layout{};
  layout.panel_pos = {.x = geometry.panel_x, .y = geometry.panel_y};
  layout.panel_size = {.x = geometry.panel_w, .y = geometry.panel_h};
  layout.body_rect = ui::RowRect{
      .pos = {.x = geometry.body_x, .y = geometry.content_top},
      .width = geometry.body_w,
      .height = geometry.content_bottom - geometry.content_top,
  };
  if (!state.entries.empty()) {
    const codex::CodexEntry &selected = state.entries[static_cast<std::size_t>(geometry.clamped_cursor)];
    const std::size_t line_count = wrap_codex_body(renderer, style, geometry, selected).size();
    layout.max_body_scroll = static_cast<float>(last_body_scroll(geometry, line_count));
  }
  layout.first_row = geometry.first_row;
  for (int i = geometry.first_row; codex_row_visible(geometry, i); ++i) {
    const CodexRow &row = geometry.rows[static_cast<std::size_t>(i)];
    layout.list_rows.push_back(CodexListRow{
        .rect =
            ui::RowRect{
                .pos = {.x = geometry.list_x, .y = codex_row_y(geometry, i)},
                .width = geometry.list_w,
                .height = geometry.line_h,
            },
        .entry_index = row.header ? -1 : row.entry_index,
    });
  }
  return layout;
}

namespace {

constexpr float k_codex_pad = 20.f;
constexpr std::string_view k_codex_title = "Codex";
constexpr std::string_view k_codex_empty = "(no entries)";

/** Backdrop, panel frame, title and footer hint: everything drawn around the list and body. */
void draw_codex_chrome(platform::Renderer &renderer, const ui::PanelStyle &style, const ui::NinePatchBorder &border,
                       const CodexGeometry &geometry, core::math::Vec2 viewport, input::InputDevice last_device) {
  ui::screen_backdrop(renderer, style, viewport);
  ui::panel_chrome(renderer, style.bg, border, {.x = geometry.panel_x, .y = geometry.panel_y},
                   {.x = geometry.panel_w, .y = geometry.panel_h});

  const ui::FontFamily &ui_fonts = style.family(ui::FontRole::Ui);
  const platform::FontId ui_bold = ui_fonts.get(ui::FontStyle::Bold);
  const platform::FontId ui_regular = ui_fonts.get(ui::FontStyle::Regular);

  const float title_w = renderer.measure_text(ui_bold, k_codex_title, style.font_size_speaker);
  renderer.draw(platform::DrawText{
      .font_id = ui_bold,
      .text = k_codex_title,
      .position =
          {
              .x = geometry.panel_x + ((geometry.panel_w - title_w) * 0.5f),
              .y = geometry.panel_y + k_codex_pad,
          },
      .char_size = style.font_size_speaker,
      .colour = style.speaker,
  });

  const std::string footer = std::format("{} Select   {} Close", ui::input_glyph(input::Action::Activate, last_device),
                                         ui::input_glyph(input::Action::Cancel, last_device));
  const float footer_w = renderer.measure_text(ui_regular, footer, style.font_size_body);
  renderer.draw(platform::DrawText{
      .font_id = ui_regular,
      .text = footer,
      .position =
          {
              .x = geometry.panel_x + ((geometry.panel_w - footer_w) * 0.5f),
              .y = geometry.panel_y + geometry.panel_h - k_codex_pad - geometry.line_h,
          },
      .char_size = style.font_size_body,
      .colour = style.choice,
  });
}

/** The entry list, or the placeholder line when the registry has no entries. */
void draw_codex_list(platform::Renderer &renderer, const ui::PanelStyle &style, const CodexGeometry &geometry,
                     const std::vector<codex::CodexEntry> &entries) {
  const ui::FontFamily &ui_fonts = style.family(ui::FontRole::Ui);
  if (entries.empty()) {
    renderer.draw(platform::DrawText{
        .font_id = ui_fonts.get(ui::FontStyle::Regular),
        .text = k_codex_empty,
        .position = {.x = geometry.list_x, .y = geometry.content_top},
        .char_size = style.font_size_body,
        .colour = style.choice,
    });
    return;
  }

  const platform::FontId ui_bold = ui_fonts.get(ui::FontStyle::Bold);
  for (int i = geometry.first_row; codex_row_visible(geometry, i); ++i) {
    const CodexRow &row = geometry.rows[static_cast<std::size_t>(i)];
    const float y = codex_row_y(geometry, i);
    if (row.header) {
      renderer.draw(platform::DrawText{
          .font_id = ui_bold,
          .text = row.text,
          .position = {.x = geometry.list_x, .y = y},
          .char_size = style.font_size_speaker,
          .colour = style.speaker,
      });
    } else {
      ui::draw_option(renderer, style, ui::FontRole::Quest, ui::FontStyle::Bold, row.text,
                      {.x = geometry.list_x, .y = y}, row.entry_index == geometry.clamped_cursor);
    }
  }
}

/** The selected entry's title and wrapped body, scrolled by `scroll` lines. */
void draw_codex_body(platform::Renderer &renderer, const ui::PanelStyle &style, const CodexGeometry &geometry,
                     const codex::CodexEntry &selected, float scroll) {
  const ui::FontFamily &quest_fonts = style.family(ui::FontRole::Quest);
  const std::vector<ui::StyledLine> body_lines = wrap_codex_body(renderer, style, geometry, selected);
  const int first_body = std::clamp(static_cast<int>(scroll), 0, last_body_scroll(geometry, body_lines.size()));

  float body_y = geometry.content_top;
  renderer.draw(platform::DrawText{
      .font_id = quest_fonts.get(ui::FontStyle::Bold),
      .text = selected.title,
      .position = {.x = geometry.body_x, .y = body_y},
      .char_size = style.font_size_speaker,
      .colour = style.speaker,
  });
  body_y += geometry.header_h;
  for (int i = first_body; std::cmp_less(i, body_lines.size()) && i < first_body + geometry.body_rows; ++i) {
    ui::draw_styled(renderer, quest_fonts, body_lines[static_cast<std::size_t>(i)].segments, style.font_size_body,
                    style.body, {.x = geometry.body_x, .y = body_y});
    body_y += geometry.line_h;
  }
}

} // namespace

void codex_panel_render(platform::Renderer &renderer, const ui::PanelStyle &style, const ui::NinePatchBorder &border,
                        const CodexState &state, core::math::Vec2 viewport, input::InputDevice last_device) {
  const CodexGeometry geometry = compute_codex_geometry(style, state, viewport);
  draw_codex_chrome(renderer, style, border, geometry, viewport, last_device);
  draw_codex_list(renderer, style, geometry, state.entries);
  if (state.entries.empty())
    return;
  const codex::CodexEntry &selected = state.entries[static_cast<std::size_t>(geometry.clamped_cursor)];
  draw_codex_body(renderer, style, geometry, selected, state.body_scroll);
}

namespace {

/** Focus the hovered codex list row, resetting the body scroll. */
void focus_hovered_codex_row(CodexState &state, const CodexLayout &layout, core::math::Vec2 cursor) {
  for (const CodexListRow &row : layout.list_rows) {
    if (row.entry_index >= 0 && cursor_in(cursor, row.rect)) {
      state.cursor = row.entry_index;
      state.body_scroll = 0.f;
      break;
    }
  }
}

/** Apply mouse intent to the codex: a hovered list row takes focus, the wheel over the list
 *  moves the cursor and over the body scrolls it.
 */
void apply_codex_pointer(const Engine &engine, CodexState &state, const input::InputIntent &intent, int rows) {
  if (!pointer_active(intent))
    return;
  const CodexLayout layout = codex_panel_layout(engine.renderer(), engine.render.panel_skin.style, state,
                                                engine.screen_viewport(), engine.input_mapper.last_device());
  const core::math::Vec2 cursor = intent_cursor(intent);
  if (pointer_focus(intent))
    focus_hovered_codex_row(state, layout, cursor);
  if (intent.scroll_y != 0.f) {
    if (cursor_in(cursor, layout.body_rect)) {
      state.body_scroll = std::clamp(state.body_scroll - intent.scroll_y, 0.f, layout.max_body_scroll);
    } else if (const int steps = ui::scroll_row_delta(intent.scroll_y); steps != 0 && rows > 0) {
      state.cursor = ui::wrap_cursor(state.cursor, steps, rows);
      state.body_scroll = 0.f;
    }
  }
}

} // namespace

void update_codex(Engine &engine, CodexState &state, const codex::Registry &codex, const input::InputIntent &intent) {
  refresh_codex(state, codex, engine.flags);

  if (intent.back) {
    engine.scene.ui.pop();
    return;
  }

  const int rows = static_cast<int>(state.entries.size());
  apply_codex_pointer(engine, state, intent, rows);

  if (intent.navigate_y != 0) {
    if (rows > 0)
      state.cursor = ui::wrap_cursor(state.cursor, intent.navigate_y, rows);
    state.body_scroll = 0.f;
  }

  // Remember the window, so the next step scrolls only when the cursor leaves it.
  const CodexLayout visible = codex_panel_layout(engine.renderer(), engine.render.panel_skin.style, state,
                                                 engine.screen_viewport(), engine.input_mapper.last_device());
  state.list_scroll = visible.first_row;
}

void render_codex(const Engine &engine, const CodexState &state, platform::Renderer &renderer,
                  core::math::Vec2 viewport) {
  if (engine.scene.mode() != Codex)
    return;
  codex_panel_render(renderer, engine.render.panel_skin.style, engine.render.panel_skin.border, state, viewport,
                     engine.input_mapper.last_device());
}

} // namespace corundum::gameplay::screens
