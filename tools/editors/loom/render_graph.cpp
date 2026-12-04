// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "render_graph.hpp"
#include "editor_state.hpp"
#include "layout.hpp"
#include "node_type_traits.hpp"
#include <corundum/gameplay/dialogue/dialogue.hpp>
#include <corundum/toolkit/widgets/imgui_packing.hpp>
#include <corundum/toolkit/widgets/scoped.hpp>

#include <cmath>
#include <format>
#include <imgui.h>
#include <optional>
#include <string>
#include <utility>

namespace tools::loom {

namespace {

using corundum::gameplay::dialogue::Node;
using corundum::toolkit::widgets::imgui_flags;
using corundum::toolkit::widgets::packed_color;
using corundum::toolkit::widgets::ScopedChild;

// The canvas's own colours; each node type's colours live in node_type_traits.hpp.
constexpr ImU32 k_empty_hint_color = packed_color(150, 150, 150, 255);

constexpr ImU32 k_next_edge_color = packed_color(180, 180, 200, 180);

constexpr ImU32 k_choice_edge_color = packed_color(200, 170, 100, 150);

constexpr ImU32 k_highlight_fill_color = packed_color(40, 40, 55, 240);

constexpr ImU32 k_title_color = packed_color(255, 255, 255, 255);

constexpr ImU32 k_type_label_color = packed_color(200, 200, 200, 255);

constexpr ImU32 k_preview_color = packed_color(160, 160, 180, 255);

void draw_arrow(ImDrawList *dl, ImVec2 from, ImVec2 to, ImU32 col) {
  const auto dir = ImVec2(to.x - from.x, to.y - from.y);
  const auto len = std::sqrt((dir.x * dir.x) + (dir.y * dir.y));
  if (len < 1.f)
    return;
  const auto ndir = ImVec2(dir.x / len, dir.y / len);
  const auto perp = ImVec2(-ndir.y, ndir.x);
  const auto arrow_sz = 8.f;
  // Both ends stop short of the node boxes so the arrowhead stays visible.
  const float node_clearance = (NODE_H * 0.5f) + 2.f;
  const auto tip = ImVec2(to.x - (ndir.x * node_clearance), to.y - (ndir.y * node_clearance));
  const auto base = ImVec2(from.x + (ndir.x * node_clearance), from.y + (ndir.y * node_clearance));

  dl->AddLine(base, tip, col, 2.f);
  const float half_width = arrow_sz * 0.5f;
  const auto a1 =
      ImVec2(tip.x - (ndir.x * arrow_sz) + (perp.x * half_width), tip.y - (ndir.y * arrow_sz) + (perp.y * half_width));
  const auto a2 =
      ImVec2(tip.x - (ndir.x * arrow_sz) - (perp.x * half_width), tip.y - (ndir.y * arrow_sz) - (perp.y * half_width));
  dl->AddTriangleFilled(tip, a1, a2, col);
}

/** Top-left corner of a node's box, in screen pixels. */
ImVec2 node_screen_pos(const EditorState &state, ImVec2 canvas_origin, const NodeLayout &node_layout) {
  return {canvas_origin.x + state.canvas.offset_x + (node_layout.x * state.canvas.scale),
          canvas_origin.y + state.canvas.offset_y + (node_layout.y * state.canvas.scale)};
}

/** Where an edge leaves a node: the bottom centre of its box. */
ImVec2 edge_start(const EditorState &state, ImVec2 canvas_origin, const NodeLayout &node_layout) {
  const ImVec2 pos = node_screen_pos(state, canvas_origin, node_layout);
  return {pos.x + (NODE_W * state.canvas.scale * 0.5f), pos.y + (NODE_H * state.canvas.scale)};
}

/** Where an edge enters the node `target_id` names: the top centre of its box, or std::nullopt when the graph
 *  has no node with that id.
 */
std::optional<ImVec2> edge_end(const EditorState &state, ImVec2 canvas_origin, const std::string &target_id) {
  const auto target = state.graph.id_to_index.find(target_id);
  if (target == state.graph.id_to_index.end())
    return std::nullopt;
  const ImVec2 pos = node_screen_pos(state, canvas_origin, state.layout[target->second]);
  return ImVec2{pos.x + (NODE_W * state.canvas.scale * 0.5f), pos.y};
}

/** Draws the arrows out of one node: to its next node for Talk and Event, to each choice's target for Choice. */
void draw_node_edges(ImDrawList *dl, const EditorState &state, ImVec2 canvas_origin, int node_index) {
  const Node &node = state.graph.nodes[node_index];
  const ImVec2 from = edge_start(state, canvas_origin, state.layout[node_index]);
  switch (node.type) {
    case NodeType::Talk:
    case NodeType::Event: {
      const bool has_next = !node.next_id.empty() && node.next_id != "end";
      const auto to = edge_end(state, canvas_origin, node.next_id);
      if (has_next && to)
        draw_arrow(dl, from, *to, k_next_edge_color);
      return;
    }
    case NodeType::Choice:
      for (const auto &choice : node.choices) {
        if (const auto to = edge_end(state, canvas_origin, choice.target_id))
          draw_arrow(dl, from, *to, k_choice_edge_color);
      }
      return;
    case NodeType::End: return;
  }
}

/** The one-line preview under a node's type label: the start of its text, or its choice count. */
std::string node_preview(const Node &node) {
  if (node.type == NodeType::Talk)
    return node.text.substr(0, 30);
  if (node.type == NodeType::Choice) {
    const auto count = node.choices.size();
    return std::format("{} choice{}", count, count == 1 ? "" : "s");
  }
  return {};
}

/** Writes a node's id, its type and a one-line preview inside its box. */
void draw_node_labels(ImDrawList *dl, const Node &node, ImVec2 pos) {
  const std::string title = node.id.size() > 28 ? node.id.substr(0, 25) + "..." : node.id;
  dl->AddText({pos.x + 6.f, pos.y + 3.f}, k_title_color, title.c_str());
  dl->AddText({pos.x + 6.f, pos.y + 20.f}, k_type_label_color, node_short_label(node.type));

  const std::string preview = node_preview(node);
  if (!preview.empty())
    dl->AddText({pos.x + 6.f, pos.y + 38.f}, k_preview_color, preview.c_str());
}

/** Draws one node's box and labels, highlighted while hovered or selected, and selects it on a left click. */
void draw_node(ImDrawList *dl, EditorState &state, ImVec2 canvas_origin, int node_index) {
  const Node &node = state.graph.nodes[node_index];
  const ImVec2 pos = node_screen_pos(state, canvas_origin, state.layout[node_index]);
  const ImVec2 max = {pos.x + (NODE_W * state.canvas.scale), pos.y + (NODE_H * state.canvas.scale)};

  const bool hovered = ImGui::IsMouseHoveringRect(pos, max);
  const bool selected = node_index == state.selected_node;

  if (hovered || selected) {
    dl->AddRectFilled(pos, max, k_highlight_fill_color);
    dl->AddRect(pos, max, node_border_color(node.type), 4.f, 0, 2.f);
  } else {
    dl->AddRectFilled(pos, max, node_fill_color(node.type));
    dl->AddRect(pos, max, node_border_color(node.type), 2.f);
  }

  draw_node_labels(dl, node, pos);

  if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
    state.selected_node = node_index;
    state.inspector_open = true;
  }
}

} // namespace

void render_graph(EditorState &state) {
  ImGui::SameLine();
  const auto avail = ImGui::GetContentRegionAvail();
  const ScopedChild graph_panel{
      "##graph_panel",
      {state.graph_width_, avail.y},
      ImGuiChildFlags_None,
      imgui_flags({ImGuiWindowFlags_NoScrollWithMouse, ImGuiWindowFlags_HorizontalScrollbar})};

  const ImVec2 canvas_origin = ImGui::GetCursorScreenPos();
  const ImVec2 canvas_size = ImGui::GetContentRegionAvail();

  ImDrawList *dl = ImGui::GetWindowDrawList();
  dl->PushClipRect(canvas_origin, {canvas_origin.x + canvas_size.x, canvas_origin.y + canvas_size.y}, true);

  if (ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered())
    state.canvas.update(ImGui::GetIO(), canvas_origin, canvas_size, /*zoom_to_cursor=*/true);

  if (state.graph.nodes.empty()) {
    const float center_x = canvas_origin.x + (canvas_size.x * 0.5f);
    const float center_y = canvas_origin.y + (canvas_size.y * 0.5f);
    dl->AddText({center_x - 100.f, center_y}, k_empty_hint_color, "No nodes. Click + Add Node to begin.");
  }

  // Edges first, so the node boxes cover the ends of the lines.
  for (int i = 0; std::cmp_less(i, state.graph.nodes.size()); ++i)
    draw_node_edges(dl, state, canvas_origin, i);
  for (int i = 0; std::cmp_less(i, state.graph.nodes.size()); ++i)
    draw_node(dl, state, canvas_origin, i);

  const bool selection_moved = state.selected_node >= 0 && state.selected_node != state.last_scroll_target_;
  if (selection_moved && !state.graph.nodes.empty()) {
    state.last_scroll_target_ = state.selected_node;
    ImGui::SetScrollHereX(0.5f);
    ImGui::SetScrollHereY(0.5f);
  }

  dl->PopClipRect();
}

} // namespace tools::loom
