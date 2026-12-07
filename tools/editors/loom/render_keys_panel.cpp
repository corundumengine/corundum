// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "render_keys_panel.hpp"
#include "editor_state.hpp"
#include <corundum/gameplay/dialogue/dialogue.hpp>
#include <corundum/gameplay/quest/quest.hpp>

#include <corundum/gameplay/dialogue/action.hpp>
#include <corundum/gameplay/dialogue/compiled_expr.hpp>
#include <corundum/toolkit/widgets/text.hpp>
#include <corundum/toolkit/widgets/ui_theme.hpp>

#include <format>
#include <imgui.h>
#include <set>
#include <string>
#include <variant>

namespace tools::loom {

namespace {

using corundum::toolkit::widgets::text_disabled;
using corundum::toolkit::widgets::text_role;
using corundum::toolkit::widgets::TextRole;
using corundum::toolkit::widgets::ThemeColors;

void collect_action_lhs(const std::string &action_str, std::set<std::string> &keys) {
  auto parsed = corundum::gameplay::dialogue::parse_action(action_str);
  if (!parsed)
    return;
  const auto *sa = std::get_if<corundum::gameplay::dialogue::StateAction>(&*parsed);
  if (sa != nullptr)
    keys.insert(sa->var);
}

void collect_graph_keys(const corundum::gameplay::dialogue::Graph &graph, std::set<std::string> &keys) {
  for (const auto &node : graph.nodes) {
    for (const auto &action_str : node.actions)
      collect_action_lhs(action_str, keys);
    for (const auto &choice : node.choices) {
      if (choice.condition) {
        const auto refs = choice.condition->refs();
        keys.insert(refs.idents.begin(), refs.idents.end());
      }
      for (const auto &action_str : choice.actions)
        collect_action_lhs(action_str, keys);
    }
  }
}

void collect_quest_keys(const corundum::gameplay::quest::Quest &quest, std::set<std::string> &keys) {
  for (const auto &stage : quest.stages) {
    for (const auto &objective : stage.objectives) {
      if (objective.done_condition) {
        const auto refs = objective.done_condition->refs();
        keys.insert(refs.idents.begin(), refs.idents.end());
      }
    }
  }
}

} // namespace

void render_keys_panel(const EditorState &state, const ThemeColors &theme) {
  std::set<std::string> keys;
  if (state.doc_type_ == DocumentKind::Dialogue)
    collect_graph_keys(state.graph, keys);
  else if (state.doc_type_ == DocumentKind::Quest)
    collect_quest_keys(state.quest_doc_, keys);

  if (!ImGui::CollapsingHeader("Keys in File", ImGuiTreeNodeFlags_DefaultOpen))
    return;

  if (keys.empty()) {
    text_disabled("No keys referenced.");
    return;
  }

  for (const auto &key : keys) {
    if (key.starts_with("local."))
      text_role(theme, TextRole::Accent, std::format("  {} (zone-scoped)", key));
    else
      text_role(theme, TextRole::Normal, std::format("  {}", key));
  }
}

} // namespace tools::loom