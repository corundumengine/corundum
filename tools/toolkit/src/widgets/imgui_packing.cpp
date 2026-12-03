// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <corundum/toolkit/widgets/imgui_packing.hpp>
#include <imgui.h>

namespace corundum::toolkit::widgets {

// packed_color assumes ImGui's default byte order. A build that defines IMGUI_USE_BGRA_PACKED_COLOR
// swaps red and blue, fails these checks, and must change packed_color to match.
static_assert(IM_COL32_R_SHIFT == 0 && IM_COL32_G_SHIFT == 8);
static_assert(IM_COL32_B_SHIFT == 16 && IM_COL32_A_SHIFT == 24);
static_assert(packed_color(0x11, 0x22, 0x33, 0x44) == 0x44332211U);

} // namespace corundum::toolkit::widgets
