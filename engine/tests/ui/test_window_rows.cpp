// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <doctest/doctest.h>

#include <corundum/ui/ui_draw.hpp>

#include <vector>

using corundum::ui::RowWindow;
using corundum::ui::window_rows;

TEST_CASE("window_rows: an empty list has an empty window") {
  CHECK_EQ(window_rows(/*scroll=*/3, /*cursor=*/0, {}, /*available=*/100.f), RowWindow{});
}

TEST_CASE("window_rows: a list that fits shows every row") {
  const std::vector<float> heights{10.f, 20.f, 30.f};
  CHECK_EQ(window_rows(/*scroll=*/2, /*cursor=*/2, heights, /*available=*/60.f),
           RowWindow{.first_row = 0, .visible_rows = 3});
}

TEST_CASE("window_rows: a cursor inside the window leaves the scroll alone") {
  const std::vector<float> heights(10, 10.f);
  CHECK_EQ(window_rows(/*scroll=*/4, /*cursor=*/4, heights, /*available=*/30.f),
           RowWindow{.first_row = 4, .visible_rows = 3});
  CHECK_EQ(window_rows(/*scroll=*/4, /*cursor=*/6, heights, /*available=*/30.f),
           RowWindow{.first_row = 4, .visible_rows = 3});
}

TEST_CASE("window_rows: a cursor outside the window scrolls only until it shows") {
  const std::vector<float> heights(10, 10.f);
  CHECK_EQ(window_rows(/*scroll=*/4, /*cursor=*/3, heights, /*available=*/30.f),
           RowWindow{.first_row = 3, .visible_rows = 3});
  CHECK_EQ(window_rows(/*scroll=*/4, /*cursor=*/7, heights, /*available=*/30.f),
           RowWindow{.first_row = 5, .visible_rows = 3});
}

TEST_CASE("window_rows: taller rows leave room for fewer") {
  const std::vector<float> heights{10.f, 10.f, 10.f, 25.f, 10.f};
  CHECK_EQ(window_rows(/*scroll=*/0, /*cursor=*/3, heights, /*available=*/40.f),
           RowWindow{.first_row = 2, .visible_rows = 2});
}

TEST_CASE("window_rows: a scroll near the end moves back to fill the window") {
  const std::vector<float> heights(10, 10.f);
  CHECK_EQ(window_rows(/*scroll=*/9, /*cursor=*/9, heights, /*available=*/30.f),
           RowWindow{.first_row = 7, .visible_rows = 3});
}

TEST_CASE("window_rows: a cursor row taller than the window still shows") {
  const std::vector<float> heights{10.f, 90.f, 10.f};
  CHECK_EQ(window_rows(/*scroll=*/0, /*cursor=*/1, heights, /*available=*/30.f),
           RowWindow{.first_row = 1, .visible_rows = 1});
}
