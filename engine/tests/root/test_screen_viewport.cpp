// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <doctest/doctest.h>

#include "world_transition_fixtures.hpp"

#include <corundum/core/math/vec.hpp>
#include <corundum/engine.hpp>

#include <memory>

TEST_CASE("Engine: screen_viewport reports the window size before any frame has run") {
  const auto engine = std::make_unique<corundum::Engine>();
  corundum::test::adopt_platform(*engine, 640, 480);
  // The per-frame cache is still empty, so only a live read of the window can give its size.
  REQUIRE_EQ(engine->window_width(), 0);
  REQUIRE_EQ(engine->window_height(), 0);

  const corundum::core::math::Vec2 viewport = engine->screen_viewport();

  CHECK_EQ(viewport.x, 640.f);
  CHECK_EQ(viewport.y, 480.f);
}
