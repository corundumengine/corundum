// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <corundum/toolkit/widgets/splitter.hpp>

namespace tools::loom {

/** How far a splitter can resize the left list. The node list and the quest and item lists all draw at
 *  `EditorState::node_list_width_`, so they share one range.
 */
constexpr corundum::toolkit::widgets::SplitterLimits k_node_list_width_limits{.max_px = 500.f, .min_px = 160.f};

} // namespace tools::loom
