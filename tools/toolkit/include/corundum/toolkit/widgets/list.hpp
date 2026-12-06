// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <cassert>
#include <concepts>
#include <cstddef>
#include <optional>
#include <string_view>
#include <type_traits>
#include <utility>

// Selection lists whose rows may share a label. ImGui identifies a widget by its label, so two rows that both
// read "walk" would act as one row; select_from_list gives each row its own ID. The editors keep a selection
// as an `int` index with -1 for none, and row_from_index and index_from_row convert it at the call. The header
// doesn't include imgui.h, so tests that never see ImGui can check the conversions.
namespace corundum::toolkit::widgets {

/** A row's text from its index. */
template <class F>
concept RowLabel =
    std::invocable<F, std::size_t> && std::convertible_to<std::invoke_result_t<F, std::size_t>, std::string_view>;

namespace detail {

/** One selectable row under its own ID. Returns true in the frame it is clicked. */
[[nodiscard]] bool selectable_row(std::size_t row, std::string_view label, bool is_highlighted);

} // namespace detail

/** One selectable row for each index in [0, `count`), drawn into the current window; wrap it in a child for a
 *  scrolling box.
 *  @param highlighted The row drawn as selected, or std::nullopt for none.
 *  @return The row clicked this frame, or std::nullopt.
 */
template <RowLabel LabelOf>
[[nodiscard]] std::optional<std::size_t> select_from_list(std::size_t count, LabelOf label_of,
                                                          std::optional<std::size_t> highlighted) {
  std::optional<std::size_t> clicked;
  for (std::size_t row = 0; row < count; ++row) {
    if (detail::selectable_row(row, label_of(row), row == highlighted))
      clicked = row;
  }
  return clicked;
}

/** The row an editor's selection index names, or std::nullopt for a negative index (the editors' -1). */
[[nodiscard]] constexpr std::optional<std::size_t> row_from_index(int index) {
  if (index < 0)
    return std::nullopt;
  return static_cast<std::size_t>(index);
}

/** The editor selection index for `row`.
 *  @pre `row` fits an `int`, as every row of an editor's list does.
 */
[[nodiscard]] constexpr int index_from_row(std::size_t row) {
  assert(std::in_range<int>(row));
  return static_cast<int>(row);
}

} // namespace corundum::toolkit::widgets
