// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "render_quest_editor.hpp"
#include "editor_state.hpp"
#include "render_keys_panel.hpp"

#include <array>
#include <corundum/gameplay/quest/quest.hpp>
#include <corundum/toolkit/widgets/scoped.hpp>
#include <corundum/toolkit/widgets/text.hpp>
#include <corundum/toolkit/widgets/text_buffer.hpp>

#include <format>
#include <imgui.h>
#include <string>
#include <utility>
#include <vector>

namespace tools::loom {

namespace {

using corundum::gameplay::quest::Objective;
using corundum::gameplay::quest::Quest;
using corundum::gameplay::quest::Stage;
using corundum::gameplay::quest::ValidationResult;
using corundum::toolkit::widgets::copy_to_buffer;
using corundum::toolkit::widgets::ScopedChild;
using corundum::toolkit::widgets::ScopedId;
using corundum::toolkit::widgets::ScopedStyleColor;
using corundum::toolkit::widgets::text_disabled;

constexpr auto k_warning_col = ImVec4{1.f, 0.6f, 0.f, 1.f};

constexpr auto k_resolved_col = ImVec4{0.5f, 1.f, 0.5f, 1.f};

bool has_selected_stage(const EditorState &state) {
  return state.selected_stage_ >= 0 && std::cmp_less(state.selected_stage_, state.quest_doc_.stages.size());
}

/** One selectable row per stage, tagged DONE or FAILED once resolved. */
void render_stage_rows(EditorState &state) {
  const ScopedChild stage_rows{"##stage_items", {0.f, ImGui::GetContentRegionAvail().y - 40.f}};
  for (int i = 0; std::cmp_less(i, state.quest_doc_.stages.size()); ++i) {
    const auto &stage = state.quest_doc_.stages[i];
    const bool is_selected = (i == state.selected_stage_);

    const auto label = std::to_string(stage.sequence) + ": " + stage.name;
    if (ImGui::Selectable(label.c_str(), is_selected, ImGuiSelectableFlags_AllowDoubleClick))
      state.selected_stage_ = i;

    if (stage.resolved) {
      ImGui::SameLine();
      const ScopedStyleColor resolved_tint{ImGuiCol_Text, k_resolved_col};
      ImGui::TextUnformatted(stage.failed ? "[FAILED]" : "[DONE]");
    }
  }
}

/** The buttons under the stage list: add a stage, and delete or move the selected one. */
void render_stage_buttons(EditorState &state) {
  const ImVec2 button_size{state.node_list_width_ - 20.f, 0.f};
  if (ImGui::Button("+ Stage", button_size)) {
    auto &stages = state.quest_doc_.stages;
    stages.push_back({});
    stages.back().name = "new_stage";
    stages.back().sequence = static_cast<int>(stages.size());
    state.selected_stage_ = static_cast<int>(stages.size()) - 1;
    state.record_edit();
  }

  if (!has_selected_stage(state))
    return;

  if (ImGui::Button("Delete Stage", button_size)) {
    state.quest_doc_.stages.erase(state.quest_doc_.stages.begin() + state.selected_stage_);
    state.selected_stage_ = -1;
    state.record_edit();
  }
  if (ImGui::Button("Move Up", button_size) && state.selected_stage_ > 0) {
    std::swap(state.quest_doc_.stages[state.selected_stage_], state.quest_doc_.stages[state.selected_stage_ - 1]);
    state.selected_stage_--;
    state.record_edit();
  }
  if (ImGui::Button("Move Down", button_size) &&
      std::cmp_less(state.selected_stage_ + 1, state.quest_doc_.stages.size())) {
    std::swap(state.quest_doc_.stages[state.selected_stage_], state.quest_doc_.stages[state.selected_stage_ + 1]);
    state.selected_stage_++;
    state.record_edit();
  }
}

/** The left panel: the stage list and its buttons. */
void render_stage_list_panel(EditorState &state, float height) {
  const ScopedChild stage_list_panel{
      "##quest_stage_list", {state.node_list_width_, height}, ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar};
  ImGui::TextUnformatted("Quest Stages");
  ImGui::Separator();
  render_stage_rows(state);
  render_stage_buttons(state);
}

/** The quest's ID, name and description fields. */
void render_quest_fields(EditorState &state, float editor_w) {
  std::array<char, 256> id_buf{};
  copy_to_buffer(id_buf.data(), id_buf.size(), state.quest_doc_.quest_id);
  ImGui::InputText("Quest ID", id_buf.data(), id_buf.size());
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    state.quest_doc_.quest_id = id_buf.data();
    state.record_edit();
  }

  std::array<char, 256> name_buf{};
  copy_to_buffer(name_buf.data(), name_buf.size(), state.quest_doc_.name);
  ImGui::InputText("Name", name_buf.data(), name_buf.size());
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    state.quest_doc_.name = name_buf.data();
    state.record_edit();
  }

  std::array<char, 1024> desc_buf{};
  copy_to_buffer(desc_buf.data(), desc_buf.size(), state.quest_doc_.description);
  ImGui::InputTextMultiline("Description", desc_buf.data(), desc_buf.size(), {editor_w - 20.f, 60.f});
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    state.quest_doc_.description = desc_buf.data();
    state.record_edit();
  }
}

/** A stage's name, sequence, and resolved and failed flags. Checking Failed also marks the stage resolved. */
void render_stage_fields(Stage &stage, EditorState &state) {
  std::array<char, 256> stage_name_buf{};
  copy_to_buffer(stage_name_buf.data(), stage_name_buf.size(), stage.name);
  ImGui::InputText("Stage Name", stage_name_buf.data(), stage_name_buf.size());
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    stage.name = stage_name_buf.data();
    state.record_edit();
  }

  int sequence = stage.sequence;
  if (ImGui::InputInt("Sequence", &sequence)) {
    stage.sequence = sequence;
    state.record_edit();
  }

  bool resolved = stage.resolved;
  if (ImGui::Checkbox("Resolved", &resolved)) {
    stage.resolved = resolved;
    state.record_edit();
  }

  bool failed = stage.failed;
  if (ImGui::Checkbox("Failed", &failed)) {
    stage.failed = failed;
    if (failed)
      stage.resolved = true;
    state.record_edit();
  }
}

/** One objective's text and done-condition fields, and the condition's compile error while one is pending. */
void render_objective_fields(Objective &objective, EditorState &state, int objective_index) {
  std::array<char, 512> objective_text_buf{};
  copy_to_buffer(objective_text_buf.data(), objective_text_buf.size(), objective.text);
  ImGui::InputText("Text", objective_text_buf.data(), objective_text_buf.size());
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    objective.text = objective_text_buf.data();
    state.record_edit();
  }

  auto &condition_edit = state.inspector_bufs.objective_cond_edit;
  std::array<char, 256> condition_buf{};
  if (condition_edit.active && condition_edit.owner == objective_index)
    copy_to_buffer(condition_buf.data(), condition_buf.size(), condition_edit.text);
  else if (objective.done_condition)
    copy_to_buffer(condition_buf.data(), condition_buf.size(), objective.done_condition->source());

  ImGui::InputText("Done Condition", condition_buf.data(), condition_buf.size());
  if (ImGui::IsItemDeactivatedAfterEdit())
    commit_condition(state, objective.done_condition, condition_buf.data(), condition_edit, objective_index);

  // Read after the commit above, which can set or clear the pending edit this frame.
  const bool edit_pending_here = condition_edit.active && condition_edit.owner == objective_index;
  if (edit_pending_here && !condition_edit.error.empty()) {
    const ScopedStyleColor warning_tint{ImGuiCol_Text, k_warning_col};
    ImGui::TextUnformatted(condition_edit.error.c_str());
  }
}

/** A stage's objectives, each with a delete button, and a button to add one. */
void render_objectives(Stage &stage, EditorState &state) {
  int objective_to_delete = -1;
  for (int objective_index = 0; std::cmp_less(objective_index, stage.objectives.size()); ++objective_index) {
    const ScopedId objective_id{objective_index};
    render_objective_fields(stage.objectives[objective_index], state, objective_index);
    if (ImGui::SmallButton("X##obj"))
      objective_to_delete = objective_index;
  }

  if (objective_to_delete >= 0) {
    stage.objectives.erase(stage.objectives.begin() + objective_to_delete);
    state.record_edit();
  }

  if (ImGui::Button("+ Add Objective")) {
    stage.objectives.push_back({});
    state.record_edit();
  }
}

/** A combo that points one "advances to" entry at a stage of the quest. */
void render_advance_target_combo(std::string &target, EditorState &state) {
  if (!ImGui::BeginCombo("##at_stage", target.c_str()))
    return;
  for (const auto &stage : state.quest_doc_.stages) {
    const bool is_current = (stage.name == target);
    if (ImGui::Selectable(stage.name.c_str(), is_current) && !is_current) {
      target = stage.name;
      state.record_edit();
    }
  }
  ImGui::EndCombo();
}

/** The stages a stage can advance to, each with a delete button, and a button to add one. */
void render_advance_targets(Stage &stage, EditorState &state) {
  const ScopedId advances_scope{"advances"};
  int target_to_delete = -1;
  for (int target_index = 0; std::cmp_less(target_index, stage.advances_to.size()); ++target_index) {
    const ScopedId target_id{target_index};
    render_advance_target_combo(stage.advances_to[target_index], state);
    ImGui::SameLine();
    if (ImGui::SmallButton("X##at"))
      target_to_delete = target_index;
  }

  if (target_to_delete >= 0) {
    stage.advances_to.erase(stage.advances_to.begin() + target_to_delete);
    state.record_edit();
  }

  if (ImGui::Button("+ Add Target")) {
    stage.advances_to.push_back(state.quest_doc_.stages.front().name);
    state.record_edit();
  }
}

/** The selected stage's fields, objectives and advance targets.
 *  @pre A stage is selected (`has_selected_stage`).
 */
void render_stage_editor(EditorState &state) {
  auto &stage = state.quest_doc_.stages[state.selected_stage_];

  ImGui::TextUnformatted(std::format("Stage: {}", state.selected_stage_).c_str());
  ImGui::Separator();
  render_stage_fields(stage, state);

  ImGui::SeparatorText("Objectives");
  render_objectives(stage, state);

  ImGui::SeparatorText("Advances To");
  render_advance_targets(stage, state);
}

void render_quest_validation(const Quest &quest) {
  const ValidationResult validation = corundum::gameplay::quest::validate(quest);
  const ScopedStyleColor warning_tint{ImGuiCol_Text, k_warning_col};
  for (const auto &message : validation.errors)
    ImGui::TextUnformatted(std::format("  {}", message).c_str());
  for (const auto &message : validation.warnings)
    ImGui::TextUnformatted(std::format("  {}", message).c_str());
}

/** The right panel: the quest's fields, the selected stage's editor, the flag keys and the validation messages. */
void render_quest_editor_panel(EditorState &state, float height) {
  const float editor_w = ImGui::GetContentRegionAvail().x;
  const ScopedChild quest_editor{"##quest_editor", {editor_w, height}};

  ImGui::TextUnformatted("Quest Editor");
  ImGui::Separator();
  render_quest_fields(state, editor_w);
  ImGui::Separator();

  if (has_selected_stage(state))
    render_stage_editor(state);
  else
    text_disabled("Select a stage from the list to edit its properties.");

  ImGui::Separator();
  render_keys_panel(state);

  ImGui::Separator();
  render_quest_validation(state.quest_doc_);
}

} // namespace

void render_quest_editor(EditorState &state) {
  const float panel_height = ImGui::GetContentRegionAvail().y;
  render_stage_list_panel(state, panel_height);

  // TODO(dead-splitter): shows a resize cursor but never resizes the stage list.
  ImGui::SameLine();
  ImGui::InvisibleButton("##splitter_quest", {4.f, ImGui::GetContentRegionAvail().y});
  if (ImGui::IsItemHovered())
    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);

  ImGui::SameLine();
  render_quest_editor_panel(state, panel_height);
}

} // namespace tools::loom
