// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <corundum/toolkit/widgets/splitter.hpp>
#include <imgui.h>

namespace corundum::toolkit::widgets {

namespace {

constexpr float k_bar_width_px = 4.f;

} // namespace

float vertical_splitter(const char *id, float width_px, SplitterTarget target, const SplitterLimits &limits) {
  ImGui::InvisibleButton(id, {k_bar_width_px, ImGui::GetContentRegionAvail().y});
  if (ImGui::IsItemHovered())
    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
  if (!ImGui::IsItemActive())
    return width_px;
  return dragged_width(width_px, ImGui::GetIO().MouseDelta.x, target, limits);
}

} // namespace corundum::toolkit::widgets
