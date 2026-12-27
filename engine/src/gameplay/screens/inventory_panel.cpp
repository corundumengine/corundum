// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <corundum/core/math/vec.hpp>
#include <corundum/gameplay/item/equipment.hpp>
#include <corundum/gameplay/item/item.hpp>
#include <corundum/gameplay/item/registry.hpp>
#include <corundum/gameplay/screens/hub_tabs.hpp>
#include <corundum/gameplay/screens/inventory_panel.hpp>
#include <corundum/platform/renderer.hpp>
#include <corundum/platform/resource_ids.hpp>
#include <corundum/ui/font_family.hpp>
#include <corundum/ui/nine_patch.hpp>
#include <corundum/ui/panel_style.hpp>
#include <corundum/world/flags.hpp>

#include "gameplay/screens/screen_handlers.hpp"
#include "gameplay/screens/screen_input.hpp"

#include <corundum/gameplay/gameplay.hpp>
#include <corundum/ui/choice_cursor.hpp>
#include <corundum/ui/ui_draw.hpp>
#include <corundum/ui/word_wrap.hpp>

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
constexpr std::string_view k_panel_header = "Inventory";
constexpr std::string_view k_empty_label = "(empty)";
constexpr std::string_view k_equipment_header = "Equipment";

/** UI display name for a category. Deliberately separate from gameplay::item::to_string(),
 *  which is the lowercase serialized/schema form, not presentation text.
 */
std::string_view category_display_name(item::ItemCategory category) noexcept {
  switch (category) {
    case item::ItemCategory::Apparel: return "Apparel";
    case item::ItemCategory::Misc: return "Misc";
    case item::ItemCategory::Potion: return "Potion";
    case item::ItemCategory::Weapon: return "Weapon";
  }
  return "Misc";
}

/** A run of consecutive rows sharing one category (input is sorted by (category, name)). */
struct Group {
  item::ItemCategory category = item::ItemCategory::Misc;

  /** Index of the group's first label in the labels vector. */
  std::size_t first = 0;

  /** Number of labels in the group. */
  std::size_t count = 0;
};

/** Headers are drawn for every category once any non-Misc row is present; an all-Misc
 *  inventory omits them so a handful of un-categorized items don't look over-organized.
 */
bool show_group_header(item::ItemCategory category, bool has_non_misc) noexcept {
  return category != item::ItemCategory::Misc || has_non_misc;
}

/** Wrap a row's description to the tooltip's reading width; empty when there is none. */
std::vector<std::string> wrap_description(std::string_view description, const platform::Renderer &renderer,
                                          const ui::PanelStyle &style) {
  if (description.empty())
    return {};
  constexpr float k_max_description_width = 360.f;
  const platform::FontId font_id = style.family(ui::FontRole::Ui).get(ui::FontStyle::Regular);
  const auto measure = [&](std::string_view text) {
    return renderer.measure_text(font_id, text, style.font_size_body);
  };
  return ui::wrap_text(description, k_max_description_width, measure);
}

/** Draw the wrapped tooltip starting at (`x`, `y`). */
void draw_description(platform::Renderer &renderer, const ui::PanelStyle &style,
                      const std::vector<std::string> &description_lines, float x, float y, float line_height) {
  for (const std::string &line : description_lines) {
    renderer.draw(platform::DrawText{
        .font_id = style.family(ui::FontRole::Ui).get(ui::FontStyle::Regular),
        .text = line,
        .position = {.x = x, .y = y},
        .char_size = style.font_size_body,
        .colour = style.choice,
    });
    y += line_height;
  }
}

constexpr float k_pad_x = 24.f;
constexpr float k_pad_y = 16.f;
constexpr float k_header_gap = 10.f;
constexpr float k_group_gap = 6.f;
constexpr float k_equipment_col_w = 240.f;
constexpr float k_column_gap = 32.f;

/** One row of the panel's vertical draw sequence: a group header or an item option. */
struct InventoryDrawRow {
  bool header{false};

  /** Category name, valid only when `header`. */
  std::string_view header_text{};

  /** Index into `labels`, valid only when not `header`. */
  std::size_t line_index{};

  float y{};
};

/** Everything both the draw and the hit-test need, derived once from the same formulas. */
struct InventoryGeometry {
  std::vector<std::string> labels;
  bool has_non_misc{false};
  int clamped_cursor{-1};
  std::vector<std::string> description_lines;
  float body_line_h{};
  float header_line_h{};
  float panel_x{};
  float panel_y{};
  float panel_w{};
  float panel_h{};
  float title_y{};
  float equip_x{};
  float list_x{};
  float list_w{};
  float content_top{};
  float content_bottom{};
  int first_row{};
  int visible_rows{};
  float description_y{};
  std::vector<InventoryDrawRow> draw_rows;
};

/** Row height of entry `index`: an item line, plus a header line when it starts a group. */
float entry_row_height(std::size_t index, const std::vector<InventoryLine> &lines, float body_h, float header_h,
                       bool has_non_misc) {
  float height = body_h;
  const bool starts_group = index == 0 || lines[index].category != lines[index - 1].category;
  if (starts_group && show_group_header(lines[index].category, has_non_misc))
    height += header_h;
  return height;
}

/** The visible slice of the inventory list. */
struct RowWindow {
  int first_row{};

  int visible_rows{};
};

/** First visible entry: keeps `cursor` inside the window and fits row/header heights. */
RowWindow compute_row_window(int scroll, int cursor, const std::vector<InventoryLine> &lines, float available,
                             float body_h, float header_h, bool has_non_misc) {
  const int entry_count = static_cast<int>(lines.size());
  if (entry_count <= 0)
    return {};

  const auto window_end = [&](int start) {
    float used = 0.f;
    int i = start;
    while (i < entry_count) {
      const float height = entry_row_height(static_cast<std::size_t>(i), lines, body_h, header_h, has_non_misc);
      if (i > start && used + height > available)
        break;
      used += height;
      ++i;
    }
    return i;
  };

  const int estimate = std::max(1, static_cast<int>(available / body_h));
  int first = ui::clamp_scroll_to_cursor(scroll, cursor, entry_count, estimate);
  if (cursor >= window_end(first))
    first = cursor;
  return RowWindow{.first_row = first, .visible_rows = window_end(first) - first};
}

/** Line heights, the panel rect and the two columns (equipment list plus item list, or one
 *  full-width list when there is no equipment side).
 */
void place_inventory_panel(const ui::PanelStyle &style, core::math::Vec2 viewport, bool has_equipment,
                           InventoryGeometry &geometry) {
  geometry.body_line_h = std::max(style.line_spacing, static_cast<float>(style.font_size_body) + 4.f);
  geometry.header_line_h = std::max(geometry.body_line_h, static_cast<float>(style.font_size_speaker) + 4.f);

  const ui::PanelRect panel = ui::screen_panel_rect(viewport, style, hub_panel_top_inset(style));
  geometry.panel_x = panel.pos.x;
  geometry.panel_y = panel.pos.y;
  geometry.panel_w = panel.size.x;
  geometry.panel_h = panel.size.y;
  geometry.title_y = geometry.panel_y + k_pad_y;
  geometry.content_top = geometry.title_y + geometry.header_line_h + k_header_gap;

  if (!has_equipment) {
    geometry.list_x = geometry.panel_x + k_pad_x;
    geometry.list_w = geometry.panel_w - (k_pad_x * 2.f);
    return;
  }
  geometry.equip_x = geometry.panel_x + k_pad_x;
  geometry.list_x = geometry.equip_x + k_equipment_col_w + k_column_gap;
  geometry.list_w = geometry.panel_x + geometry.panel_w - k_pad_x - geometry.list_x;
}

/** Build each line's "name  xN" label, and note whether any line is non-Misc: a list holding
 *  only Misc items draws no Misc group header.
 */
void collect_inventory_labels(const std::vector<InventoryLine> &lines, InventoryGeometry &geometry) {
  for (const InventoryLine &line : lines)
    geometry.labels.push_back(std::format("{}  x{}", line.name, line.count));

  geometry.has_non_misc =
      std::ranges::any_of(lines, [](const InventoryLine &line) { return line.category != item::ItemCategory::Misc; });
}

/** Resolve the cursor, wrap the cursor row's description, and reserve that description's
 *  height above the panel's bottom padding.
 */
void place_inventory_description(const platform::Renderer &renderer, const ui::PanelStyle &style,
                                 const std::vector<InventoryLine> &lines, int cursor, InventoryGeometry &geometry) {
  geometry.clamped_cursor = lines.empty() ? -1 : std::clamp(cursor, 0, static_cast<int>(lines.size()) - 1);
  if (geometry.clamped_cursor >= 0)
    geometry.description_lines =
        wrap_description(lines[static_cast<std::size_t>(geometry.clamped_cursor)].description, renderer, style);

  const float description_h = static_cast<float>(geometry.description_lines.size()) * geometry.body_line_h;
  geometry.description_y = geometry.panel_y + geometry.panel_h - k_pad_y - description_h;
  geometry.content_bottom = geometry.description_y - (geometry.description_lines.empty() ? 0.f : k_header_gap);
}

/** Window the list, then lay out each visible line's group header (when it starts one) and option. */
void collect_inventory_draw_rows(const std::vector<InventoryLine> &lines, int scroll, InventoryGeometry &geometry) {
  const float available = std::max(0.f, geometry.content_bottom - geometry.content_top);
  const RowWindow window = compute_row_window(scroll, std::max(0, geometry.clamped_cursor), lines, available,
                                              geometry.body_line_h, geometry.header_line_h, geometry.has_non_misc);
  geometry.first_row = window.first_row;
  geometry.visible_rows = window.visible_rows;

  const int entry_count = static_cast<int>(lines.size());
  const int last_row = std::min(entry_count, geometry.first_row + geometry.visible_rows);
  float y = geometry.content_top;
  for (int i = geometry.first_row; i < last_row; ++i) {
    const InventoryLine &line = lines[static_cast<std::size_t>(i)];
    const bool starts_group = i == 0 || line.category != lines[static_cast<std::size_t>(i - 1)].category;
    if (starts_group && show_group_header(line.category, geometry.has_non_misc)) {
      geometry.draw_rows.push_back(InventoryDrawRow{
          .header = true,
          .header_text = category_display_name(line.category),
          .y = y,
      });
      y += geometry.header_line_h;
    }
    geometry.draw_rows.push_back(InventoryDrawRow{
        .header = false,
        .line_index = static_cast<std::size_t>(i),
        .y = y,
    });
    y += geometry.body_line_h;
    if (i + 1 < last_row && lines[static_cast<std::size_t>(i) + 1u].category != line.category)
      y += k_group_gap;
  }
}

InventoryGeometry compute_inventory_geometry(const platform::Renderer &renderer, const ui::PanelStyle &style,
                                             const std::vector<InventoryLine> &lines,
                                             const std::vector<EquipmentLine> &equipment, int cursor, int scroll,
                                             core::math::Vec2 viewport) {
  InventoryGeometry geometry{};
  place_inventory_panel(style, viewport, !equipment.empty(), geometry);
  collect_inventory_labels(lines, geometry);
  place_inventory_description(renderer, style, lines, cursor, geometry);
  collect_inventory_draw_rows(lines, scroll, geometry);
  return geometry;
}

} // namespace

std::vector<InventoryLine> build_item_lines(const world::FlagStore &flags, const item::Registry &items,
                                            std::string_view flag_prefix) {
  std::vector<InventoryLine> lines;
  for (const auto &[key, count] : flags) {
    if (count <= 0 || !key.starts_with(flag_prefix))
      continue;
    std::string_view id{key};
    id.remove_prefix(flag_prefix.size());
    if (id.empty())
      continue;
    const item::Item *def = items.find(id);
    lines.push_back(InventoryLine{
        .category = def != nullptr ? def->category : item::ItemCategory::Misc,
        .count = count,
        .name = def != nullptr ? def->name : std::string{id},
        .description = def != nullptr ? def->description : std::string{},
        .id = std::string{id},
    });
  }
  std::ranges::sort(lines, {}, [](const InventoryLine &l) { return std::tuple{l.category, l.name}; });
  return lines;
}

std::vector<InventoryLine> build_inventory_lines(const world::FlagStore &flags, const item::Registry &items) {
  return build_item_lines(flags, items, item::k_flag_prefix);
}

std::vector<EquipmentLine> build_equipment_lines(const world::FlagStore &flags, const item::Registry &items) {
  std::vector<EquipmentLine> lines;
  for (const auto &[key, count] : flags) {
    if (!item::is_held_item(key, count))
      continue;
    const std::string_view id = item::item_id_from_flag(key);
    const item::Item *def = items.find(id);
    if (def == nullptr)
      continue;
    const std::string slot = item::equipment_slot(*def);
    if (slot.empty())
      continue;

    auto line = std::ranges::find(lines, slot, &EquipmentLine::slot);
    if (line == lines.end())
      line = lines.insert(lines.end(), EquipmentLine{.slot = slot});
    // First equipped item wins, matching the one-equipped-item-per-slot convention.
    if (line->item_name.empty() && world::has_flag(flags, item::equip_flag_key(slot, id))) {
      line->item_id = std::string{id};
      line->item_name = def->name;
    }
  }
  std::ranges::sort(lines, {}, &EquipmentLine::slot);
  return lines;
}

InventoryLayout inventory_panel_layout(const platform::Renderer &renderer, const ui::PanelStyle &style,
                                       const std::vector<InventoryLine> &lines,
                                       const std::vector<EquipmentLine> &equipment, int cursor, int scroll,
                                       core::math::Vec2 viewport) {
  const InventoryGeometry geometry =
      compute_inventory_geometry(renderer, style, lines, equipment, cursor, scroll, viewport);
  InventoryLayout layout{};
  layout.panel_pos = {.x = geometry.panel_x, .y = geometry.panel_y};
  layout.panel_size = {.x = geometry.panel_w, .y = geometry.panel_h};
  layout.first_row = geometry.first_row;
  layout.visible_rows = geometry.visible_rows;
  for (const InventoryDrawRow &row : geometry.draw_rows) {
    if (row.header)
      continue;
    layout.rows.push_back(ui::RowRect{
        .pos = {.x = geometry.list_x, .y = row.y},
        .width = geometry.list_w,
        .height = geometry.body_line_h,
    });
  }
  return layout;
}

void inventory_panel_render(platform::Renderer &renderer, const ui::PanelStyle &style,
                            const ui::NinePatchBorder &border, const std::vector<InventoryLine> &lines,
                            const std::vector<EquipmentLine> &equipment, int cursor, int scroll,
                            core::math::Vec2 viewport) {
  const InventoryGeometry geometry =
      compute_inventory_geometry(renderer, style, lines, equipment, cursor, scroll, viewport);

  ui::screen_backdrop(renderer, style, viewport);
  ui::panel_chrome(renderer, style.bg, border, {.x = geometry.panel_x, .y = geometry.panel_y},
                   {.x = geometry.panel_w, .y = geometry.panel_h});

  const platform::FontId font_id = style.family(ui::FontRole::Ui).get(ui::FontStyle::Regular);
  const float title_w = renderer.measure_text(font_id, k_panel_header, style.font_size_speaker);
  const float header_x = geometry.panel_x + ((geometry.panel_w - title_w) * 0.5f);
  renderer.draw(platform::DrawText{
      .font_id = font_id,
      .text = k_panel_header,
      .position = {.x = header_x, .y = geometry.title_y},
      .char_size = style.font_size_speaker,
      .colour = style.speaker,
  });

  if (!equipment.empty()) {
    renderer.draw(platform::DrawText{
        .font_id = font_id,
        .text = k_equipment_header,
        .position = {.x = geometry.equip_x, .y = geometry.content_top},
        .char_size = style.font_size_speaker,
        .colour = style.speaker,
    });
    float y = geometry.content_top + geometry.header_line_h;
    for (const EquipmentLine &line : equipment) {
      const std::string text =
          std::format("{}: {}", line.slot, line.item_name.empty() ? k_empty_label : line.item_name);
      renderer.draw(platform::DrawText{
          .font_id = font_id,
          .text = text,
          .position = {.x = geometry.equip_x, .y = y},
          .char_size = style.font_size_body,
          .colour = style.choice,
      });
      y += geometry.body_line_h;
    }
  }

  if (lines.empty()) {
    renderer.draw(platform::DrawText{
        .font_id = font_id,
        .text = k_empty_label,
        .position = {.x = geometry.list_x, .y = geometry.content_top},
        .char_size = style.font_size_body,
        .colour = style.choice,
    });
    return;
  }

  for (const InventoryDrawRow &row : geometry.draw_rows) {
    if (row.header) {
      renderer.draw(platform::DrawText{
          .font_id = font_id,
          .text = row.header_text,
          .position = {.x = geometry.list_x, .y = row.y},
          .char_size = style.font_size_speaker,
          .colour = style.speaker,
      });
    } else {
      ui::draw_option(renderer, style, geometry.labels[row.line_index], {.x = geometry.list_x, .y = row.y},
                      std::cmp_equal(row.line_index, static_cast<std::size_t>(geometry.clamped_cursor)));
    }
  }

  if (!geometry.description_lines.empty())
    draw_description(renderer, style, geometry.description_lines, geometry.list_x, geometry.description_y,
                     geometry.body_line_h);
}

namespace {

/** Apply mouse intent to the inventory: a hovered row takes focus and the wheel moves a row. */
void apply_inventory_pointer(const Engine &engine, Gameplay &gameplay, const input::InputIntent &intent, int rows) {
  if (!pointer_active(intent))
    return;
  const InventoryLayout layout =
      inventory_panel_layout(engine.renderer(), engine.render.panel_skin.style, gameplay.inventory_screen.lines,
                             gameplay.inventory_screen.equipment, gameplay.inventory_screen.cursor,
                             gameplay.inventory_screen.scroll, engine.screen_viewport());
  const core::math::Vec2 cursor = intent_cursor(intent);
  if (pointer_focus(intent)) {
    if (const int hovered = ui::hovered_row(cursor, layout.rows); hovered >= 0)
      gameplay.inventory_screen.cursor = layout.first_row + hovered;
  }
  if (const int steps = ui::scroll_row_delta(intent.scroll_y); steps != 0 && rows > 0)
    gameplay.inventory_screen.cursor = ui::wrap_cursor(gameplay.inventory_screen.cursor, steps, rows);
}

/** Equip or unequip the highlighted inventory row, rebuilding the equipment column on success. */
void activate_inventory_row(Engine &engine, Gameplay &gameplay, int rows) {
  const std::size_t index = static_cast<std::size_t>(std::clamp(gameplay.inventory_screen.cursor, 0, rows - 1));
  const InventoryLine &selected = gameplay.inventory_screen.lines[index];
  if (const auto result = item::toggle_equip(engine.flags, gameplay.items, selected.id); !result)
    engine.notify(result.error());
  else
    gameplay.inventory_screen.equipment = build_equipment_lines(engine.flags, gameplay.items);
}

} // namespace

void update_inventory(Engine &engine, Gameplay &gameplay, const input::InputIntent &intent) {
  if (intent.back) {
    engine.scene.ui.pop();
    return;
  }
  const int rows = static_cast<int>(gameplay.inventory_screen.lines.size());

  apply_inventory_pointer(engine, gameplay, intent, rows);

  if (intent.navigate_y != 0) {
    if (rows <= 0)
      gameplay.inventory_screen.cursor = 0;
    else
      gameplay.inventory_screen.cursor = ui::wrap_cursor(gameplay.inventory_screen.cursor, intent.navigate_y, rows);
  }

  // Activate equips or unequips the highlighted row. The equipment column is cached with
  // the rows, so a successful toggle rebuilds only it; the item rows themselves are
  // unchanged (equipping never moves or consumes an item).
  if (intent.activate && rows > 0)
    activate_inventory_row(engine, gameplay, rows);

  const InventoryLayout visible =
      inventory_panel_layout(engine.renderer(), engine.render.panel_skin.style, gameplay.inventory_screen.lines,
                             gameplay.inventory_screen.equipment, gameplay.inventory_screen.cursor,
                             gameplay.inventory_screen.scroll, engine.screen_viewport());
  gameplay.inventory_screen.scroll = visible.first_row;
}

void render_inventory(const Engine &engine, const Gameplay &gameplay, platform::Renderer &renderer,
                      core::math::Vec2 viewport) {
  inventory_panel_render(renderer, engine.render.panel_skin.style, engine.render.panel_skin.border,
                         gameplay.inventory_screen.lines, gameplay.inventory_screen.equipment,
                         gameplay.inventory_screen.cursor, gameplay.inventory_screen.scroll, viewport);
}

} // namespace corundum::gameplay::screens
