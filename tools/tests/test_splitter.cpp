// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <array>
#include <corundum/toolkit/widgets/splitter.hpp>
#include <cstddef>
#include <doctest/doctest.h>

using corundum::toolkit::widgets::dragged_width;
using corundum::toolkit::widgets::SplitterLimits;
using corundum::toolkit::widgets::SplitterTarget;

namespace {

constexpr SplitterLimits k_limits{.max_px = 300.f, .min_px = 100.f};

constexpr float k_start_width_px = 200.f;

struct DragRow {
  SplitterTarget target{};

  float drag_px{};

  float expected_width_px{};
};

} // namespace

TEST_CASE("dragged_width: the bar follows the mouse, so a drag toward a panel narrows it") {
  constexpr auto k_rows = std::to_array<DragRow>({
      {.target = SplitterTarget::LeftPanel, .drag_px = 15.f, .expected_width_px = 215.f},
      {.target = SplitterTarget::LeftPanel, .drag_px = -15.f, .expected_width_px = 185.f},
      {.target = SplitterTarget::RightPanel, .drag_px = 15.f, .expected_width_px = 185.f},
      {.target = SplitterTarget::RightPanel, .drag_px = -15.f, .expected_width_px = 215.f},
  });
  for (std::size_t i = 0; i < k_rows.size(); ++i) {
    INFO("row ", i);
    const DragRow &row = k_rows[i];
    CHECK_EQ(dragged_width(k_start_width_px, row.drag_px, row.target, k_limits), row.expected_width_px);
  }
}

TEST_CASE("dragged_width: a drag that would pass the maximum stops at it") {
  CHECK_EQ(dragged_width(284.f, 15.f, SplitterTarget::LeftPanel, k_limits), 299.f);
  CHECK_EQ(dragged_width(286.f, 15.f, SplitterTarget::LeftPanel, k_limits), 300.f);
}

TEST_CASE("dragged_width: a drag that would pass the minimum stops at it") {
  CHECK_EQ(dragged_width(116.f, 15.f, SplitterTarget::RightPanel, k_limits), 101.f);
  CHECK_EQ(dragged_width(114.f, 15.f, SplitterTarget::RightPanel, k_limits), 100.f);
}
