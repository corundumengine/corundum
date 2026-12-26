// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <doctest/doctest.h>

#include <corundum/ui/choice_cursor.hpp>

TEST_CASE("wrap_cursor: a step inside the list moves by that step") {
  CHECK_EQ(corundum::ui::wrap_cursor(1, 2, 5), 3);
}

TEST_CASE("wrap_cursor: a step past the last row lands on the first") {
  CHECK_EQ(corundum::ui::wrap_cursor(4, 1, 5), 0);
}

TEST_CASE("wrap_cursor: a step before the first row lands on the last") {
  CHECK_EQ(corundum::ui::wrap_cursor(0, -1, 5), 4);
}
