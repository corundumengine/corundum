// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "render_inspector.hpp"
#include "editor_state.hpp"
#include "graph_layout.hpp"
#include "node_type_traits.hpp"
#include "render_keys_panel.hpp"
#include <corundum/gameplay/dialogue/dialogue.hpp>

#include <corundum/gameplay/dialogue/compiled_expr.hpp>
#include <corundum/gameplay/quest/quest.hpp>
#include <corundum/toolkit/widgets/form.hpp>
#include <corundum/toolkit/widgets/scoped.hpp>
#include <corundum/toolkit/widgets/ui_theme.hpp>

#include <array>
#include <cassert>
#include <cstddef>
#include <format>
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tools::loom {

namespace {

using corundum::gameplay::dialogue::ChoiceEdge;
using corundum::gameplay::dialogue::Node;
using corundum::toolkit::widgets::edit_multiline_text;
using corundum::toolkit::widgets::edit_text;
using corundum::toolkit::widgets::ScopedChild;
using corundum::toolkit::widgets::ScopedId;
using corundum::toolkit::widgets::text_role;
using corundum::toolkit::widgets::TextRole;
using corundum::toolkit::widgets::ThemeColors;

/** Render the compile-error line under a condition field when one is pending. */
void render_cond_error(const CondEditState &edit, int owner, const ThemeColors &theme) {
  const bool edit_pending_here = edit.active && edit.owner == owner;
  if (!edit_pending_here || edit.error.empty())
    return;
  text_role(theme, TextRole::Warning, edit.error);
}

/** Quest ids in the registry, as the C strings ImGui's combos take. They point into the registry. */
std::vector<const char *> quest_id_list(const corundum::gameplay::quest::Registry &registry) {
  std::vector<const char *> ids;
  ids.reserve(registry.size());
  for (const auto &[id, quest] : registry)
    ids.push_back(id.c_str());
  return ids;
}

/** Stage names of `quest`, as the C strings ImGui's combos take. They point into `quest`. */
std::vector<const char *> stage_name_list(const corundum::gameplay::quest::Quest &quest) {
  std::vector<const char *> names;
  names.reserve(quest.stages.size());
  for (const auto &stage : quest.stages)
    names.push_back(stage.name.c_str());
  return names;
}

/** A combo over `items`. It first resets `selected` to the first item when the list has shrunk past it,
 *  because registries can reload between frames.
 *  @pre `items` isn't empty.
 */
void list_combo(const char *id, int &selected, const std::vector<const char *> &items) {
  assert(!items.empty());
  assert(std::in_range<int>(items.size()));
  if (std::cmp_greater_equal(selected, items.size()))
    selected = 0;
  ImGui::Combo(id, &selected, items.data(), static_cast<int>(items.size()));
}

/** The action the quest quick-add builds from its picks, or std::nullopt when quest_advance has no stage to name. */
std::optional<std::string> quick_action_text(const InspectorState &picks, std::string_view quest_id,
                                             const corundum::gameplay::quest::Quest *quest) {
  if (picks.quick_action_type == 0)
    return std::format("quest_start('{}')", quest_id);
  if (quest != nullptr && std::cmp_less(picks.quick_stage_idx, quest->stages.size()))
    return std::format("quest_advance('{}', '{}')", quest_id, quest->stages[picks.quick_stage_idx].name);
  return std::nullopt;
}

/** The condition the quest quick-add builds from its picks, or std::nullopt when quest_is_at has no stage to name. */
std::optional<std::string> quick_condition_text(const InspectorState &picks, std::string_view quest_id,
                                                const corundum::gameplay::quest::Quest *quest) {
  if (picks.quick_cond_type == 0)
    return std::format("quest_is_started({})", quest_id);
  if (picks.quick_cond_type == 1)
    return std::format("quest_is_resolved({})", quest_id);
  if (picks.quick_cond_type == 2)
    return std::format("quest_is_failed({})", quest_id);
  if (quest != nullptr && std::cmp_less(picks.quick_cond_stage_idx, quest->stages.size()))
    return std::format("quest_is_at({}, {})", quest_id, quest->stages[picks.quick_cond_stage_idx].name);
  return std::nullopt;
}

void render_quest_action_quick_add(EditorState &state, std::vector<std::string> &actions) {
  if (!state.quests_loaded_)
    return;

  const std::vector<const char *> quest_ids = quest_id_list(state.quest_registry);
  if (quest_ids.empty())
    return;

  auto &q = state.inspector_bufs;
  ImGui::SeparatorText("Quick Add Quest Action");
  list_combo("##qaq_quest", q.quick_quest_idx, quest_ids);

  ImGui::SameLine();
  constexpr std::array<const char *, 2> k_action_types{"quest_start", "quest_advance"};
  ImGui::Combo("##qaq_action", &q.quick_action_type, k_action_types.data(), static_cast<int>(k_action_types.size()));

  const char *quest_id = quest_ids[q.quick_quest_idx];
  const auto *quest = state.quest_registry.find(quest_id);
  const bool has_stages = quest != nullptr && !quest->stages.empty();
  if (q.quick_action_type == 1 && has_stages) {
    ImGui::SameLine();
    list_combo("##qaq_stage", q.quick_stage_idx, stage_name_list(*quest));
  }

  ImGui::SameLine();
  if (!ImGui::SmallButton("+##qaq_add"))
    return;
  if (auto action = quick_action_text(q, quest_id, quest)) {
    actions.push_back(std::move(*action));
    state.record_edit();
  }
}

/** The quest-condition quick-add row. Returns the condition it builds in the frame its + button is clicked. */
std::optional<std::string> render_quest_condition_quick_add(EditorState &state) {
  if (!state.quests_loaded_)
    return std::nullopt;

  const std::vector<const char *> quest_ids = quest_id_list(state.quest_registry);
  if (quest_ids.empty())
    return std::nullopt;

  auto &q = state.inspector_bufs;
  ImGui::SeparatorText("Quick Add Condition");
  list_combo("##qac_quest", q.quick_quest_idx, quest_ids);

  ImGui::SameLine();
  constexpr std::array<const char *, 4> k_cond_types{
      "quest_is_started",
      "quest_is_resolved",
      "quest_is_failed",
      "quest_is_at",
  };
  ImGui::Combo("##qac_cond", &q.quick_cond_type, k_cond_types.data(), static_cast<int>(k_cond_types.size()));

  const char *quest_id = quest_ids[q.quick_quest_idx];
  const auto *quest = state.quest_registry.find(quest_id);
  const bool has_stages = quest != nullptr && !quest->stages.empty();
  if (q.quick_cond_type == 3 && has_stages) {
    ImGui::SameLine();
    list_combo("##qac_stage", q.quick_cond_stage_idx, stage_name_list(*quest));
  }

  ImGui::SameLine();
  if (!ImGui::SmallButton("+##qac_add"))
    return std::nullopt;
  return quick_condition_text(q, quest_id, quest);
}

void render_divert_quick_add(EditorState &state, std::vector<std::string> &actions) {
  if (!state.graphs_loaded_)
    return;

  std::vector<const char *> graph_ids;
  graph_ids.reserve(state.graph_registry_.size());
  for (const auto &[id, graph] : state.graph_registry_)
    graph_ids.push_back(id.c_str());
  if (graph_ids.empty())
    return;

  auto &q = state.inspector_bufs;
  ImGui::SeparatorText("Quick Add Divert");
  list_combo("##qad_graph", q.quick_graph_idx, graph_ids);

  ImGui::SameLine();
  ImGui::InputText("Node", &q.quick_divert_node_text);

  ImGui::SameLine();
  if (ImGui::SmallButton("goto##qad_goto") && !q.quick_divert_node_text.empty()) {
    actions.emplace_back(std::format("goto_graph('{}', '{}')", graph_ids[q.quick_graph_idx], q.quick_divert_node_text));
    state.record_edit();
    q.quick_divert_node_text.clear();
  }

  ImGui::SameLine();
  if (ImGui::SmallButton("return##qad_return")) {
    actions.emplace_back("return_graph()");
    state.record_edit();
  }
}

/** The action list, a field to add an action, and the quest and divert quick-adds, for a choice or an Event node. */
void render_actions_editor(std::vector<std::string> &actions, EditorState &state) {
  ImGui::TextUnformatted("Actions:");
  for (const auto &action : actions) {
    ImGui::Bullet();
    ImGui::TextUnformatted(action.c_str());
  }
  auto &action_text = state.inspector_bufs.action_text;
  action_text.clear();
  ImGui::InputText("##act", &action_text);
  ImGui::SameLine();
  if (ImGui::SmallButton("+##actadd") && !action_text.empty()) {
    actions.push_back(action_text);
    state.record_edit();
    action_text.clear();
  }

  render_quest_action_quick_add(state, actions);

  render_divert_quick_add(state, actions);
}

/** The Next Node field of a Talk or Event node; a change re-runs the graph layout. */
void render_next_node_field(Node &node, EditorState &state) {
  if (auto next_id = edit_text("Next Node", node.next_id)) {
    node.next_id = std::move(*next_id);
    state.record_edit();
    recompute_layout(state.graph, state.layout, state.graph_width_);
  }
}

void render_talk_editor(Node &node, EditorState &state) {
  if (auto text = edit_multiline_text("Text", node.text, {400.f, 80.f})) {
    node.text = std::move(*text);
    state.record_edit();
  }
  render_next_node_field(node, state);
  ImGui::TextUnformatted("Metadata:");
  int meta_id = 0;
  for (auto it = node.metadata.begin(); it != node.metadata.end(); ++meta_id) {
    const ScopedId row_id{meta_id};
    ImGui::TextUnformatted((it->first + " = " + it->second).c_str());
    ImGui::SameLine();
    if (ImGui::SmallButton("X")) {
      it = node.metadata.erase(it);
      state.record_edit();
      continue;
    }
    ++it;
  }
  auto &meta_key = state.inspector_bufs.meta_key_text;
  auto &meta_value = state.inspector_bufs.meta_value_text;
  ImGui::InputText("##meta_key", &meta_key);
  ImGui::SameLine();
  ImGui::InputText("##meta_val", &meta_value);
  ImGui::SameLine();
  if (ImGui::SmallButton("+##meta") && !meta_key.empty()) {
    node.metadata[meta_key] = meta_value;
    state.record_edit();
    meta_key.clear();
    meta_value.clear();
  }
}

/** One choice's label, the text the player sees, and its target node. */
void render_choice_label_and_target(ChoiceEdge &ch, EditorState &state) {
  edit_text_field("Label", ch.label, state);
  edit_text_field("Target", ch.target_id, state);
}

/** One choice's condition field, its compile error, and the quest-condition quick-add. */
void render_choice_condition(ChoiceEdge &ch, EditorState &state, const ThemeColors &theme, int choice_index) {
  auto &cond_edit = state.inspector_bufs.choice_cond_edit;
  const auto shown = shown_condition(ch.condition, cond_edit, choice_index);
  if (const auto condition = edit_text("Condition", shown))
    commit_condition(state, ch.condition, *condition, cond_edit, choice_index);
  render_cond_error(cond_edit, choice_index, theme);

  const auto quick_condition = render_quest_condition_quick_add(state);
  if (!quick_condition)
    return;
  // The commit above may have replaced the text `shown` points into, so compare afresh.
  if (*quick_condition != shown_condition(ch.condition, cond_edit, choice_index))
    commit_condition(state, ch.condition, *quick_condition, cond_edit, choice_index);
}

/** One choice's sequence mode and minimum visit count, which decide when it is offered again. */
void render_choice_visit_rules(ChoiceEdge &ch, EditorState &state) {
  constexpr std::array<const char *, 4> k_seq_labels{"None", "Once", "Cycle", "Random"};
  int local_seq = static_cast<int>(ch.sequence);
  ImGui::Combo("Sequence", &local_seq, k_seq_labels.data(), static_cast<int>(k_seq_labels.size()));
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    ch.sequence = static_cast<corundum::gameplay::dialogue::SequenceMode>(local_seq);
    state.record_edit();
  }

  int min_visits = ch.min_visits.value_or(0);
  if (ImGui::InputInt("Min Visits", &min_visits)) {
    if (min_visits > 0)
      ch.min_visits = min_visits;
    else
      ch.min_visits.reset();
    state.record_edit();
  }
}

void render_choice_editor(Node &node, EditorState &state, const ThemeColors &theme) {
  for (int i = 0; std::cmp_less(i, node.choices.size()); ++i) {
    const ScopedId choice_id{i};
    auto &ch = node.choices[i];
    ImGui::Separator();
    ImGui::TextUnformatted(std::format("Choice {}", i).c_str());

    render_choice_label_and_target(ch, state);
    render_choice_condition(ch, state, theme, i);
    render_choice_visit_rules(ch, state);
    render_actions_editor(ch.actions, state);

    ImGui::SameLine();
    if (ImGui::SmallButton("Delete Choice")) {
      node.choices.erase(node.choices.begin() + i--);
      state.record_edit();
    }
  }

  if (ImGui::Button("Add Choice")) {
    node.choices.emplace_back();
    state.record_edit();
  }
}

void render_event_editor(Node &node, EditorState &state) {
  render_next_node_field(node, state);
  render_actions_editor(node.actions, state);
}

/** The node's ID field. A rename to a new, non-empty id re-keys the graph's index and re-runs the layout. */
void render_node_id_field(Node &node, EditorState &state) {
  ImGui::TextUnformatted("ID:");
  ImGui::SameLine();
  auto new_id = edit_text("##node_id", node.id);
  if (!new_id || new_id->empty())
    return;
  state.graph.id_to_index.erase(node.id);
  node.id = std::move(*new_id);
  state.graph.id_to_index[node.id] = static_cast<std::size_t>(state.selected_node);
  state.record_edit();
  recompute_layout(state.graph, state.layout, state.graph_width_);
}

/** The fields for the node's type, below the ID and type lines. */
void render_node_type_fields(Node &node, EditorState &state, const ThemeColors &theme) {
  switch (node.type) {
    case NodeType::Talk: render_talk_editor(node, state); break;
    case NodeType::Choice: render_choice_editor(node, state, theme); break;
    case NodeType::Event: render_event_editor(node, state); break;
    case NodeType::End: ImGui::TextUnformatted("No editable properties."); break;
  }
}

} // namespace

void render_inspector(EditorState &state, const ThemeColors &theme, float width, float height) {
  if (state.selected_node < 0 || std::cmp_greater_equal(state.selected_node, state.graph.nodes.size())) {
    state.inspector_open = false;
    return;
  }

  auto &node = state.graph.nodes[state.selected_node];

  const float avail_y = (height > 0.f) ? height : ImGui::GetContentRegionAvail().y;
  const ScopedChild inspector_panel{"##inspector_panel", {width, avail_y}, ImGuiChildFlags_Borders};

  ImGui::TextUnformatted("Inspector");
  ImGui::SameLine(ImGui::GetContentRegionAvail().x - 20.f);
  if (ImGui::SmallButton("X"))
    state.inspector_open = false;

  ImGui::Separator();

  render_node_id_field(node, state);
  ImGui::TextUnformatted(std::format("Type: {}", node_label(node.type)).c_str());

  ImGui::Separator();

  render_node_type_fields(node, state, theme);

  ImGui::Separator();
  render_keys_panel(state, theme);
}

} // namespace tools::loom
