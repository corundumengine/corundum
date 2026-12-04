// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "render_node_list.hpp"
#include "editor_state.hpp"
#include "graph_layout.hpp"
#include "node_type_traits.hpp"
#include <corundum/gameplay/dialogue/dialogue.hpp>
#include <corundum/toolkit/widgets/scoped.hpp>
#include <corundum/toolkit/widgets/text_buffer.hpp>

#include <array>
#include <cstddef>
#include <imgui.h>
#include <string>
#include <string_view>
#include <utility>

namespace tools::loom {

namespace {

using corundum::gameplay::dialogue::Graph;
using corundum::gameplay::dialogue::Node;
using corundum::toolkit::widgets::ScopedChild;
using corundum::toolkit::widgets::ScopedId;
using corundum::toolkit::widgets::ScopedPopupModal;
using corundum::toolkit::widgets::ScopedStyleColor;

/** The graph's id, speaker and actor fields at the top of the panel. */
void render_graph_fields(EditorState &state) {
  if (state.graph.graph_id != std::string_view(state.graph_id_buf_))
    corundum::toolkit::widgets::copy_to_buffer(state.graph_id_buf_, sizeof(state.graph_id_buf_), state.graph.graph_id);
  if (state.graph.speaker != std::string_view(state.graph_speaker_buf_))
    corundum::toolkit::widgets::copy_to_buffer(state.graph_speaker_buf_, sizeof(state.graph_speaker_buf_),
                                               state.graph.speaker);
  if (state.graph.actor_id != std::string_view(state.graph_actor_id_buf_))
    corundum::toolkit::widgets::copy_to_buffer(state.graph_actor_id_buf_, sizeof(state.graph_actor_id_buf_),
                                               state.graph.actor_id);

  ImGui::TextUnformatted("Graph ID:");
  ImGui::SameLine();
  ImGui::InputText("##graph_id", state.graph_id_buf_, sizeof(state.graph_id_buf_));
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    state.graph.graph_id = std::string(state.graph_id_buf_);
    state.record_edit();
  }

  ImGui::TextUnformatted("Speaker:");
  ImGui::SameLine();
  ImGui::InputText("##graph_speaker", state.graph_speaker_buf_, sizeof(state.graph_speaker_buf_));
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    state.graph.speaker = std::string(state.graph_speaker_buf_);
    state.record_edit();
  }

  ImGui::TextUnformatted("Actor ID:");
  ImGui::SameLine();
  ImGui::InputText("##graph_actor_id", state.graph_actor_id_buf_, sizeof(state.graph_actor_id_buf_));
  if (ImGui::IsItemDeactivatedAfterEdit()) {
    state.graph.actor_id = std::string(state.graph_actor_id_buf_);
    state.record_edit();
  }
}

/** A node's tooltip: the start of its line or first choice, then its type. */
std::string node_summary(const Graph &graph, const Node &node) {
  std::string label = node.id;
  if (node.type == NodeType::Talk && !graph.speaker.empty())
    label = graph.speaker + ": " + node.text.substr(0, 30);
  else if (node.type == NodeType::Choice && !node.choices.empty())
    label = node.choices[0].label.substr(0, 30);

  if (label.size() > 35)
    label = label.substr(0, 32) + "...";
  return label + " [" + node_label(node.type) + "]";
}

/** A list row showing the node's id, tinted with its type's colour. Returns true when clicked. */
bool node_row(const Node &node, bool is_selected) {
  const ImVec4 tint = ImGui::ColorConvertU32ToFloat4(node_list_color(node.type));
  const ScopedStyleColor header{ImGuiCol_Header, tint};
  const ScopedStyleColor header_hovered{ImGuiCol_HeaderHovered, tint};
  const ScopedStyleColor header_active{ImGuiCol_HeaderActive, tint};
  return ImGui::Selectable(node.id.c_str(), is_selected, ImGuiSelectableFlags_AllowDoubleClick, {0.f, 0.f});
}

/** One selectable row per node; clicking a row selects the node and opens the inspector. */
void render_node_rows(EditorState &state) {
  const ScopedChild node_rows{"##nodelist", {0.f, ImGui::GetContentRegionAvail().y}};
  for (int i = 0; std::cmp_less(i, state.graph.nodes.size()); ++i) {
    const ScopedId row_id{i};
    const auto &node = state.graph.nodes[i];
    if (node_row(node, i == state.selected_node)) {
      state.selected_node = i;
      state.inspector_open = true;
    }
    if (ImGui::BeginItemTooltip()) {
      ImGui::TextUnformatted(node_summary(state.graph, node).c_str());
      ImGui::EndTooltip();
    }
  }
}

/** The left panel: the graph's fields, the Add Node button and the node rows. */
void render_nodes_panel(EditorState &state) {
  const ScopedChild nodes_panel{"##nodes_panel",
                                {state.node_list_width_, ImGui::GetContentRegionAvail().y},
                                ImGuiChildFlags_None,
                                ImGuiWindowFlags_NoScrollbar};
  render_graph_fields(state);
  ImGui::Separator();
  if (ImGui::Button("+ Add Node", {state.node_list_width_ - 20.f, 0.f}))
    state.add_node_open = true;
  ImGui::Separator();
  render_node_rows(state);
}

/** The Add Node dialog: a node id, a type, and Create or Cancel. */
void render_add_node_modal(EditorState &state) {
  if (state.add_node_open) {
    ImGui::OpenPopup("Add Node");
    state.add_node_open = false;
  }

  const ScopedPopupModal add_node_modal{"Add Node"};
  if (!add_node_modal)
    return;

  ImGui::TextUnformatted("Node ID:");
  ImGui::InputText("##new_id", state.add_node_id_buf, sizeof(state.add_node_id_buf));

  constexpr std::array<const char *, 4> k_types{"Talk", "Choice", "Event", "End"};
  ImGui::Combo("Type", &state.add_node_type, k_types.data(), static_cast<int>(k_types.size()));

  if (ImGui::Button("Create") && state.add_node_id_buf[0] != '\0') {
    Node new_node;
    new_node.id = state.add_node_id_buf;
    new_node.type = static_cast<NodeType>(state.add_node_type);
    state.graph.id_to_index[new_node.id] = state.graph.nodes.size();
    state.graph.nodes.push_back(std::move(new_node));
    state.record_edit();
    recompute_layout(state.graph, state.layout, state.graph_width_);
    state.add_node_id_buf[0] = '\0';
    ImGui::CloseCurrentPopup();
  }
  ImGui::SameLine();
  if (ImGui::Button("Cancel")) {
    state.add_node_id_buf[0] = '\0';
    ImGui::CloseCurrentPopup();
  }
}

/** Deletes the selected node when Delete is pressed while no widget is active and the panel has focus. */
void delete_selected_node_on_key(EditorState &state) {
  const bool node_selected = state.selected_node >= 0 && std::cmp_less(state.selected_node, state.graph.nodes.size());
  const bool delete_pressed = !ImGui::IsAnyItemActive() && ImGui::IsKeyPressed(ImGuiKey_Delete);
  if (!node_selected || !delete_pressed)
    return;
  if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows))
    return;

  auto &nodes = state.graph.nodes;
  const auto idx = static_cast<std::size_t>(state.selected_node);
  state.graph.id_to_index.erase(nodes[idx].id);
  nodes.erase(nodes.begin() + static_cast<std::ptrdiff_t>(idx));
  for (std::size_t j = idx; j < nodes.size(); ++j)
    state.graph.id_to_index[nodes[j].id] = j;
  state.selected_node = -1;
  state.record_edit();
  recompute_layout(state.graph, state.layout, state.graph_width_);
}

} // namespace

void render_node_list(EditorState &state) {
  render_nodes_panel(state);
  render_add_node_modal(state);
  delete_selected_node_on_key(state);
}

} // namespace tools::loom
