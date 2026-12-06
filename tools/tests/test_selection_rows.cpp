// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <corundum/toolkit/widgets/list.hpp>
#include <cstddef>
#include <doctest/doctest.h>
#include <optional>

using corundum::toolkit::widgets::index_from_row;
using corundum::toolkit::widgets::row_from_index;

/** Prints an optional row in a failed CHECK_EQ, which otherwise shows `{?}`. */
template <> struct doctest::StringMaker<std::optional<std::size_t>> {
  static doctest::String convert(const std::optional<std::size_t> &row) {
    if (row)
      return doctest::toString(*row);
    return "nullopt";
  }
};

namespace {

constexpr std::optional<std::size_t> k_no_row{};

} // namespace

TEST_CASE("row_from_index: the editors' -1 names no row") {
  CHECK_EQ(row_from_index(-1), k_no_row);
}

TEST_CASE("row_from_index: index 0 names the first row") {
  CHECK_EQ(row_from_index(0), std::optional<std::size_t>{0});
}

TEST_CASE("row_from_index: a positive index names the same row") {
  CHECK_EQ(row_from_index(7), std::optional<std::size_t>{7});
}

TEST_CASE("index_from_row: a row converts back to the same index") {
  CHECK_EQ(index_from_row(0), 0);
  CHECK_EQ(index_from_row(9), 9);
}
