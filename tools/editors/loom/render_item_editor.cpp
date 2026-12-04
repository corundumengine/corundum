// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "render_item_editor.hpp"
#include "editor_state.hpp"

#include <corundum/gameplay/item/item.hpp>
#include <corundum/toolkit/widgets/scoped.hpp>
#include <corundum/toolkit/widgets/text.hpp>
#include <corundum/toolkit/widgets/text_buffer.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <imgui.h>
#include <string>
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
using corundum::toolkit::widgets::copy_to_buffer;
using corundum::toolkit::widgets::ScopedChild;
using corundum::toolkit::widgets::ScopedStyleColor;
using corundum::toolkit::widgets::text_disabled;

constexpr auto k_warning_col = ImVec4{1.f, 0.6f, 0.f, 1.f};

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
  for (int i = 0; std::cmp_less(i, state.item_doc_.size()); ++i) {
    const auto &item = state.item_doc_[i];
    const bool is_selected = (i == state.selected_item_);

    const std::string label = item.id.empty() ? "(unnamed)" : item.id;
    if (ImGui::Selectable(label.c_str(), is_selected, ImGuiSelectableFlags_AllowDoubleClick))
      state.selected_item_ = i;
  }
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

  std::array<char, 128> slot_buf{};
  copy_to_buffer(slot_buf.data(), slot_buf.size(), item.apparel ? item.apparel->slot : "");
  ImGui::InputText("Slot", slot_buf.data(), slot_buf.size());
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    item.apparel = ApparelData{
        .defense = item.apparel ? item.apparel->defense : 0,
        .slot = std::string(slot_buf.data()),
    };
    state.record_edit();
  }
}

void render_potion_payload(Item &item, EditorState &state) {
  std::array<char, 128> effect_buf{};
  copy_to_buffer(effect_buf.data(), effect_buf.size(), item.potion ? item.potion->effect : "");
  ImGui::InputText("Effect", effect_buf.data(), effect_buf.size());
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    item.potion = PotionData{
        .effect = std::string(effect_buf.data()),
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
  std::array<char, 256> id_buf{};
  copy_to_buffer(id_buf.data(), id_buf.size(), item.id);
  ImGui::InputText("ID", id_buf.data(), id_buf.size());
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    item.id = id_buf.data();
    state.record_edit();
  }

  std::array<char, 256> name_buf{};
  copy_to_buffer(name_buf.data(), name_buf.size(), item.name);
  ImGui::InputText("Name", name_buf.data(), name_buf.size());
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    item.name = name_buf.data();
    state.record_edit();
  }

  std::array<char, 1024> desc_buf{};
  copy_to_buffer(desc_buf.data(), desc_buf.size(), item.description);
  ImGui::InputTextMultiline("Description", desc_buf.data(), desc_buf.size(), {editor_w - 20.f, 60.f});
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    item.description = desc_buf.data();
    state.record_edit();
  }

  std::array<char, 256> icon_buf{};
  copy_to_buffer(icon_buf.data(), icon_buf.size(), item.icon);
  ImGui::InputText("Icon", icon_buf.data(), icon_buf.size());
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    item.icon = icon_buf.data();
    state.record_edit();
  }

  ImGui::SeparatorText("Payload");
  render_item_payload(item, state);
}

void render_item_validation(const std::vector<Item> &items) {
  const ScopedStyleColor warning_tint{ImGuiCol_Text, k_warning_col};
  for (const auto &message : item_validation_warnings(items))
    ImGui::TextUnformatted(std::format("  {}", message).c_str());
}

/** The right panel: the batch's category, the selected item's fields and the batch's validation warnings. */
void render_item_editor_panel(EditorState &state, float height) {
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
  render_item_validation(state.item_doc_);
}

} // namespace

void render_item_editor(EditorState &state) {
  const float panel_height = ImGui::GetContentRegionAvail().y;
  render_item_list_panel(state, panel_height);

  // TODO(dead-splitter): shows a resize cursor but never resizes the item list.
  ImGui::SameLine();
  ImGui::InvisibleButton("##splitter_item", {4.f, ImGui::GetContentRegionAvail().y});
  if (ImGui::IsItemHovered())
    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);

  ImGui::SameLine();
  render_item_editor_panel(state, panel_height);
}

} // namespace tools::loom
