// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <corundum/toolkit/widgets/imgui_packing.hpp>
#include <doctest/doctest.h>

using corundum::toolkit::widgets::imgui_flags;
using corundum::toolkit::widgets::packed_color;

namespace {

constexpr int k_low_flag = 0x1;

constexpr int k_middle_flag = 0x8;

// The highest bit an ImGui flag can use: the one just below the sign bit.
constexpr int k_top_flag = 0x40000000;

// Flag and colour constants (`constexpr ImU32 k_fill = packed_color(...)`) rely on both helpers
// working in constant expressions.
static_assert(imgui_flags({k_low_flag, k_middle_flag}) == 0x9);
static_assert(packed_color(1, 2, 3, 4) == 0x04030201U);

} // namespace

TEST_CASE("imgui_flags: ORs every flag in the list") {
  CHECK_EQ(imgui_flags({k_low_flag, k_middle_flag, k_top_flag}), 0x40000009);
}

TEST_CASE("imgui_flags: a bit set in two flags appears once") {
  CHECK_EQ(imgui_flags({0x3, 0x6}), 0x7);
}

TEST_CASE("imgui_flags: a single top-bit flag passes through unchanged") {
  CHECK_EQ(imgui_flags({k_top_flag}), 0x40000000);
}

TEST_CASE("imgui_flags: an empty list sets no flags") {
  CHECK_EQ(imgui_flags({}), 0);
}

TEST_CASE("packed_color: puts red in the low byte and alpha in the high byte") {
  CHECK_EQ(packed_color(0x11, 0x22, 0x33, 0x44), 0x44332211U);
}

TEST_CASE("packed_color: keeps a full alpha channel in the top bit") {
  CHECK_EQ(packed_color(0, 0, 0, 255), 0xFF000000U);
}
