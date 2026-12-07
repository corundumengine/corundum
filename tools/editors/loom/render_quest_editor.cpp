// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "render_quest_editor.hpp"
#include "editor_state.hpp"
#include "panel_limits.hpp"
#include "render_keys_panel.hpp"

#include <corundum/gameplay/quest/quest.hpp>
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
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tools::loom {

namespace {

using corundum::gameplay::quest::Objective;
using corundum::gameplay::quest::Quest;
using corundum::gameplay::quest::Stage;
using corundum::gameplay::quest::ValidationResult;
using corundum::toolkit::widgets::edit_multiline_text;
using corundum::toolkit::widgets::edit_text;
using corundum::toolkit::widgets::ScopedChild;
using corundum::toolkit::widgets::ScopedId;
using corundum::toolkit::widgets::select_from_list;
using corundum::toolkit::widgets::SplitterTarget;
using corundum::toolkit::widgets::text_disabled;
using corundum::toolkit::widgets::text_role;
using corundum::toolkit::widgets::TextRole;
using corundum::toolkit::widgets::ThemeColors;
using corundum::toolkit::widgets::vertical_splitter;

bool has_selected_stage(const EditorState &state) {
  return state.selected_stage_ >= 0 && std::cmp_less(state.selected_stage_, state.quest_doc_.stages.size());
}

/** One selectable row per stage, tagged DONE (success colour) or FAILED (error colour) once resolved. */
void render_stage_rows(EditorState &state, const ThemeColors &theme) {
  const ScopedChild stage_rows{"##stage_items", {0.f, ImGui::GetContentRegionAvail().y - 40.f}};
  for (int i = 0; std::cmp_less(i, state.quest_doc_.stages.size()); ++i) {
    const ScopedId row_id{i};
    const auto &stage = state.quest_doc_.stages[i];
    const bool is_selected = (i == state.selected_stage_);

    const auto label = std::to_string(stage.sequence) + ": " + stage.name;
    if (ImGui::Selectable(label.c_str(), is_selected, ImGuiSelectableFlags_AllowDoubleClick))
      state.selected_stage_ = i;

    if (stage.resolved) {
      ImGui::SameLine();
      if (stage.failed)
        text_role(theme, TextRole::Error, "[FAILED]");
      else
        text_role(theme, TextRole::Success, "[DONE]");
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
void render_stage_list_panel(EditorState &state, const ThemeColors &theme, float height) {
  const ScopedChild stage_list_panel{
      "##quest_stage_list", {state.node_list_width_, height}, ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar};
  ImGui::TextUnformatted("Quest Stages");
  ImGui::Separator();
  render_stage_rows(state, theme);
  render_stage_buttons(state);
}

/** The quest's ID, name and description fields. */
void render_quest_fields(EditorState &state, float editor_w) {
  edit_text_field("Quest ID", state.quest_doc_.quest_id, state);
  edit_text_field("Name", state.quest_doc_.name, state);

  if (auto description = edit_multiline_text("Description", state.quest_doc_.description, {editor_w - 20.f, 60.f})) {
    state.quest_doc_.description = std::move(*description);
    state.record_edit();
  }
}

/** A stage's name, sequence, and resolved and failed flags. Checking Failed also marks the stage resolved. */
void render_stage_fields(Stage &stage, EditorState &state) {
  edit_text_field("Stage Name", stage.name, state);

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
void render_objective_fields(Objective &objective, EditorState &state, const ThemeColors &theme, int objective_index) {
  edit_text_field("Text", objective.text, state);

  auto &condition_edit = state.inspector_bufs.objective_cond_edit;
  const std::string_view shown = shown_condition(objective.done_condition, condition_edit, objective_index);
  if (const auto condition = edit_text("Done Condition", shown))
    commit_condition(state, objective.done_condition, *condition, condition_edit, objective_index);

  // Read after the commit above, which can set or clear the pending edit this frame.
  const bool edit_pending_here = condition_edit.active && condition_edit.owner == objective_index;
  if (edit_pending_here && !condition_edit.error.empty())
    text_role(theme, TextRole::Warning, condition_edit.error);
}

/** A stage's objectives, each with a delete button, and a button to add one. */
void render_objectives(Stage &stage, EditorState &state, const ThemeColors &theme) {
  int objective_to_delete = -1;
  for (int objective_index = 0; std::cmp_less(objective_index, stage.objectives.size()); ++objective_index) {
    const ScopedId objective_id{objective_index};
    render_objective_fields(stage.objectives[objective_index], state, theme, objective_index);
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

/** The row of the first stage called `name`, or std::nullopt when no stage has that name. */
[[nodiscard]] std::optional<std::size_t> find_stage_row(const std::vector<Stage> &stages, std::string_view name) {
  const auto found = std::ranges::find(stages, name, &Stage::name);
  if (found == stages.end())
    return std::nullopt;
  // `found` lies in [begin, end), so the distance is non-negative.
  return static_cast<std::size_t>(std::ranges::distance(stages.begin(), found));
}

/** A combo that points one "advances to" entry at a stage of the quest. */
void render_advance_target_combo(std::string &target, EditorState &state) {
  if (!ImGui::BeginCombo("##at_stage", target.c_str()))
    return;
  const auto &stages = state.quest_doc_.stages;
  const auto stage_label = [&stages](std::size_t row) -> std::string_view { return stages[row].name; };
  const std::optional<std::size_t> current_row = find_stage_row(stages, target);
  if (const auto clicked_row = select_from_list(stages.size(), stage_label, current_row);
      clicked_row && stages[*clicked_row].name != target) {
    target = stages[*clicked_row].name;
    state.record_edit();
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
void render_stage_editor(EditorState &state, const ThemeColors &theme) {
  auto &stage = state.quest_doc_.stages[state.selected_stage_];

  ImGui::TextUnformatted(std::format("Stage: {}", state.selected_stage_).c_str());
  ImGui::Separator();
  render_stage_fields(stage, state);

  ImGui::SeparatorText("Objectives");
  render_objectives(stage, state, theme);

  ImGui::SeparatorText("Advances To");
  render_advance_targets(stage, state);
}

/** The quest's validation errors in the error colour, then its warnings in the warning colour. */
void render_quest_validation(const Quest &quest, const ThemeColors &theme) {
  const ValidationResult validation = corundum::gameplay::quest::validate(quest);
  for (const auto &message : validation.errors)
    text_role(theme, TextRole::Error, std::format("  {}", message));
  for (const auto &message : validation.warnings)
    text_role(theme, TextRole::Warning, std::format("  {}", message));
}

/** The right panel: the quest's fields, the selected stage's editor, the flag keys and the validation messages. */
void render_quest_editor_panel(EditorState &state, const ThemeColors &theme, float height) {
  const float editor_w = ImGui::GetContentRegionAvail().x;
  const ScopedChild quest_editor{"##quest_editor", {editor_w, height}};

  ImGui::TextUnformatted("Quest Editor");
  ImGui::Separator();
  render_quest_fields(state, editor_w);
  ImGui::Separator();

  if (has_selected_stage(state))
    render_stage_editor(state, theme);
  else
    text_disabled("Select a stage from the list to edit its properties.");

  ImGui::Separator();
  render_keys_panel(state, theme);

  ImGui::Separator();
  render_quest_validation(state.quest_doc_, theme);
}

} // namespace

void render_quest_editor(EditorState &state, const ThemeColors &theme) {
  const float panel_height = ImGui::GetContentRegionAvail().y;
  render_stage_list_panel(state, theme, panel_height);

  ImGui::SameLine();
  state.node_list_width_ = vertical_splitter("##splitter_quest", state.node_list_width_, SplitterTarget::LeftPanel,
                                             k_node_list_width_limits);

  ImGui::SameLine();
  render_quest_editor_panel(state, theme, panel_height);
}

} // namespace tools::loom
