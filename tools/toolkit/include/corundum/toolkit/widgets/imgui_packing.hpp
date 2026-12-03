// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <initializer_list>
#include <utility>

// ImGui takes flag sets and draw-list colours as packed integers, and its own spellings (`a | b` on
// its `int` flag enums, the IM_COL32 macro) apply bitwise operators to signed values. These helpers
// build the same integers in unsigned arithmetic. The header doesn't include imgui.h, so tests that
// never see ImGui can use it; imgui_packing.cpp checks packed_color against ImGui's own byte order.
namespace corundum::toolkit::widgets {

/** ORs ImGui flags, such as `ImGuiWindowFlags_` values, into the `int` ImGui takes.
 *
 *  Every ImGui flag is a single bit below the sign bit, so ORing the flags as unsigned values and
 *  converting back is lossless.
 *  @pre Every flag is non-negative.
 */
[[nodiscard]] constexpr int imgui_flags(std::initializer_list<int> flags) {
  const unsigned combined = std::ranges::fold_left(flags, 0U, [](unsigned bits, int flag) {
    assert(flag >= 0);
    return bits | static_cast<unsigned>(flag);
  });
  assert(std::in_range<int>(combined));
  return static_cast<int>(combined);
}

/** A colour packed in ImGui's default `IM_COL32` layout: red in the low byte, alpha in the high byte.
 *  @pre Each channel is in [0, 255].
 */
[[nodiscard]] constexpr std::uint32_t packed_color(int red, int green, int blue, int alpha) {
  const auto channel = [](int value, unsigned shift) {
    assert(std::in_range<std::uint8_t>(value));
    return static_cast<std::uint32_t>(value) << shift;
  };
  return channel(red, 0U) | channel(green, 8U) | channel(blue, 16U) | channel(alpha, 24U);
}

} // namespace corundum::toolkit::widgets
