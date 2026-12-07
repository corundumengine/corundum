// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "render_item_editor.hpp"
#include "editor_state.hpp"
#include "panel_limits.hpp"

#include <corundum/gameplay/item/item.hpp>
#include <corundum/toolkit/widgets/form.hpp>
#include <corundum/toolkit/widgets/list.hpp>
#include <corundum/toolkit/widgets/scoped.hpp>
#include <corundum/toolkit/widgets/splitter.hpp>
#include <corundum/toolkit/widgets/text.hpp>
#include <corundum/toolkit/widgets/ui_theme.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <imgui.h>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tools::loom {

namespace {

using corundum::gameplay::item::ApparelData;
using corundum::gameplay::item::Item;
using corundum::gameplay::item::ItemCategory;
using corundum::gameplay::item::PotionData;
using corundum::gameplay::item::to_string;
using corundum::gameplay::item::WeaponData;
using corundum::toolkit::widgets::edit_multiline_text;
using corundum::toolkit::widgets::edit_text;
using corundum::toolkit::widgets::index_from_row;
using corundum::toolkit::widgets::row_from_index;
using corundum::toolkit::widgets::ScopedChild;
using corundum::toolkit::widgets::select_from_list;
using corundum::toolkit::widgets::SplitterTarget;
using corundum::toolkit::widgets::text_disabled;
using corundum::toolkit::widgets::text_role;
using corundum::toolkit::widgets::TextRole;
using corundum::toolkit::widgets::ThemeColors;
using corundum::toolkit::widgets::vertical_splitter;

/** A blank item matching the document's category, with its payload set. */
Item make_blank_item(ItemCategory category) {
  Item item;
  item.category = category;
  switch (category) {
    case ItemCategory::Weapon: item.weapon = WeaponData{}; break;
    case ItemCategory::Apparel: item.apparel = ApparelData{}; break;
    case ItemCategory::Potion: item.potion = PotionData{}; break;
    case ItemCategory::Misc: break;
  }
  return item;
}

/** Collect inline validation warnings for the batch. */
std::vector<std::string> item_validation_warnings(const std::vector<Item> &items) {
  std::vector<std::string> warnings;
  for (std::size_t i = 0; i < items.size(); ++i) {
    if (items[i].id.empty())
      warnings.push_back(std::format("Item {} has an empty id", i + 1));
    if (items[i].name.empty())
      warnings.push_back(std::format("Item '{}' has an empty name", items[i].id));
  }
  for (std::size_t i = 0; i < items.size(); ++i) {
    for (std::size_t j = i + 1; j < items.size(); ++j) {
      if (!items[i].id.empty() && items[i].id == items[j].id)
        warnings.push_back(std::format("Duplicate item id '{}'", items[i].id));
    }
  }
  return warnings;
}

bool has_selected_item(const EditorState &state) {
  return state.selected_item_ >= 0 && std::cmp_less(state.selected_item_, state.item_doc_.size());
}

/** One selectable row per item, labelled with its id. */
void render_item_rows(EditorState &state) {
  const ScopedChild item_rows{"##item_items", {0.f, ImGui::GetContentRegionAvail().y - 40.f}};
  const auto item_label = [&items = state.item_doc_](std::size_t row) -> std::string_view {
    const std::string &id = items[row].id;
    if (id.empty())
      return "(unnamed)";
    return id;
  };
  if (const auto clicked_row =
          select_from_list(state.item_doc_.size(), item_label, row_from_index(state.selected_item_)))
    state.selected_item_ = index_from_row(*clicked_row);
}

/** The left panel: the item list, and buttons to add an item and delete the selected one. */
void render_item_list_panel(EditorState &state, float height) {
  const ScopedChild item_list_panel{
      "##item_list", {state.node_list_width_, height}, ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar};

  ImGui::TextUnformatted(std::format("Items ({})", to_string(state.item_category_)).c_str());
  ImGui::Separator();
  render_item_rows(state);

  if (ImGui::Button("+ Item", {state.node_list_width_ - 20.f, 0.f})) {
    state.item_doc_.push_back(make_blank_item(state.item_category_));
    state.selected_item_ = static_cast<int>(state.item_doc_.size()) - 1;
    state.record_edit();
  }

  if (has_selected_item(state) && ImGui::Button("Delete Item", {state.node_list_width_ - 20.f, 0.f})) {
    state.item_doc_.erase(state.item_doc_.begin() + state.selected_item_);
    state.selected_item_ = -1;
    state.record_edit();
  }
}

void render_weapon_payload(Item &item, EditorState &state) {
  int damage = item.weapon ? item.weapon->damage : 0;
  if (ImGui::InputInt("Damage", &damage)) {
    item.weapon = WeaponData{std::max(0, damage)};
    state.record_edit();
  }
}

void render_apparel_payload(Item &item, EditorState &state) {
  int defense = item.apparel ? item.apparel->defense : 0;
  if (ImGui::InputInt("Defense", &defense)) {
    item.apparel = ApparelData{
        .defense = std::max(0, defense),
        .slot = item.apparel ? item.apparel->slot : "",
    };
    state.record_edit();
  }

  if (auto slot = edit_text("Slot", item.apparel ? item.apparel->slot : "")) {
    item.apparel = ApparelData{
        .defense = item.apparel ? item.apparel->defense : 0,
        .slot = std::move(*slot),
    };
    state.record_edit();
  }
}

void render_potion_payload(Item &item, EditorState &state) {
  if (auto effect = edit_text("Effect", item.potion ? item.potion->effect : "")) {
    item.potion = PotionData{
        .effect = std::move(*effect),
        .magnitude = item.potion ? item.potion->magnitude : 0,
    };
    state.record_edit();
  }

  int magnitude = item.potion ? item.potion->magnitude : 0;
  if (ImGui::InputInt("Magnitude", &magnitude)) {
    item.potion = PotionData{
        .effect = item.potion ? item.potion->effect : "",
        .magnitude = magnitude,
    };
    state.record_edit();
  }
}

/** The payload fields for the batch's category, which every item in the batch shares. */
void render_item_payload(Item &item, EditorState &state) {
  switch (state.item_category_) {
    case ItemCategory::Weapon: render_weapon_payload(item, state); break;
    case ItemCategory::Apparel: render_apparel_payload(item, state); break;
    case ItemCategory::Potion: render_potion_payload(item, state); break;
    case ItemCategory::Misc: text_disabled("No payload for misc items."); break;
  }
}

/** An item's ID, name, description and icon fields, then its payload. */
void render_item_fields(Item &item, EditorState &state, float editor_w) {
  edit_text_field("ID", item.id, state);
  edit_text_field("Name", item.name, state);

  if (auto description = edit_multiline_text("Description", item.description, {editor_w - 20.f, 60.f})) {
    item.description = std::move(*description);
    state.record_edit();
  }

  edit_text_field("Icon", item.icon, state);

  ImGui::SeparatorText("Payload");
  render_item_payload(item, state);
}

void render_item_validation(const std::vector<Item> &items, const ThemeColors &theme) {
  for (const auto &message : item_validation_warnings(items))
    text_role(theme, TextRole::Warning, std::format("  {}", message));
}

/** The right panel: the batch's category, the selected item's fields and the batch's validation warnings. */
void render_item_editor_panel(EditorState &state, const ThemeColors &theme, float height) {
  const float editor_w = ImGui::GetContentRegionAvail().x;
  const ScopedChild item_editor{"##item_editor", {editor_w, height}};

  ImGui::TextUnformatted("Item Editor");
  ImGui::Separator();
  text_disabled(std::format("Category: {} (fixed by folder)", to_string(state.item_category_)));

  if (has_selected_item(state))
    render_item_fields(state.item_doc_[state.selected_item_], state, editor_w);
  else
    text_disabled("Select an item from the list to edit its properties.");

  ImGui::Separator();
  render_item_validation(state.item_doc_, theme);
}

} // namespace

void render_item_editor(EditorState &state, const ThemeColors &theme) {
  const float panel_height = ImGui::GetContentRegionAvail().y;
  render_item_list_panel(state, panel_height);

  ImGui::SameLine();
  state.node_list_width_ =
      vertical_splitter("##splitter_item", state.node_list_width_, SplitterTarget::LeftPanel, k_node_list_width_limits);

  ImGui::SameLine();
  render_item_editor_panel(state, theme, panel_height);
}

} // namespace tools::loom
