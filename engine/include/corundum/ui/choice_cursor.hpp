// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <cassert>
#include <string_view>

namespace corundum::ui {

/** Cursor prefix drawn before a selected menu option. Shared by the layout (which
 *  reserves exactly this column) and the renderer (which draws it and derives the
 *  column width from it), so the two never disagree.
 */
inline constexpr std::string_view k_choice_cursor = "> ";

/** Two-space placeholder drawn in the cursor column before an unselected option or a
 *  wrapped continuation line, keeping every label in the same column.
 */
inline constexpr std::string_view k_cursor_unselected = "  ";

/** Row a list cursor lands on after moving `delta` rows from `current`, wrapping at both ends.
 *
 *  Down past the last row lands on the first, and up past the first lands on the last.
 *
 *  @pre `count` > 0.
 *  @note Wraps upward once only: a `delta` below `-(current + count)` can give a negative row.
 */
[[nodiscard]] constexpr int wrap_cursor(int current, int delta, int count) noexcept {
  assert(count > 0);
  return (current + delta + count) % count;
}

} // namespace corundum::ui
