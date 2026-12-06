// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <utility>

// A draggable bar between two side-by-side panels that resizes one of them. The header doesn't include
// imgui.h, so tests that never see ImGui can check the resize rule in dragged_width.
namespace corundum::toolkit::widgets {

/** The panel a splitter resizes: the one on its left or the one on its right. */
enum class SplitterTarget : std::uint8_t { LeftPanel, RightPanel };

/** The inclusive range a splitter keeps its panel's width in, in screen pixels. */
struct SplitterLimits {
  float max_px{};

  float min_px{};
};

/** The target panel's width after the mouse moves `drag_px` to the right (negative: to the left), clamped to
 *  `limits`. The bar follows the mouse, so a 10 px drag to the right widens a `LeftPanel` by 10 and narrows a
 *  `RightPanel` by 10.
 *  @pre `limits.min_px <= limits.max_px`.
 */
[[nodiscard]] constexpr float dragged_width(float width_px, float drag_px, SplitterTarget target,
                                            const SplitterLimits &limits) {
  assert(limits.min_px <= limits.max_px);
  switch (target) {
    case SplitterTarget::LeftPanel: return std::clamp(width_px + drag_px, limits.min_px, limits.max_px);
    case SplitterTarget::RightPanel: return std::clamp(width_px - drag_px, limits.min_px, limits.max_px);
  }
  std::unreachable();
}

/** A thin bar at the cursor, as tall as the remaining space, that shows the resize cursor while hovered.
 *  The caller places it between the panels with ImGui::SameLine.
 *  @return The target panel's width after this frame's drag: `width_px` unless the bar is being dragged.
 */
[[nodiscard]] float vertical_splitter(const char *id, float width_px, SplitterTarget target,
                                      const SplitterLimits &limits);

} // namespace corundum::toolkit::widgets
