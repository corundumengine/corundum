// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <corundum/core/game_config.hpp>
#include <corundum/core/math/vec.hpp>
#include <corundum/platform/renderer.hpp>
#include <corundum/render/area.hpp>
#include <corundum/render/chunk_window.hpp>
#include <corundum/render/layer_render_cache.hpp>
#include <corundum/render/render_state.hpp>
#include <corundum/render/render_system.hpp>
#include <corundum/world/scene.hpp>
#include <corundum/world/tilemap/tilemap.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "memory_content_source.hpp"
#include "recording_renderer.hpp"
#include "render_state_fixtures.hpp"
#include "world_transition_fixtures.hpp"

using corundum::test::disk;

namespace {

using corundum::render::RenderState;
using corundum::test::TileRecordingRenderer;
namespace tilemap = corundum::world::tilemap;

/** Non-empty cells in every layer at or above the ground band. */
std::size_t count_drawable_cells(const tilemap::Tilemap &tm) {
  std::size_t count = 0;
  for (const tilemap::TilemapLayer &layer : tm.layers) {
    if (layer.z_index < 0)
      continue;
    REQUIRE(layer.animated_cells.empty());
    for (int row = 0; row < tm.height; ++row)
      for (int col = 0; col < tm.width; ++col)
        if (tm.tile_at(layer, col, row) != tilemap::k_empty_tile)
          ++count;
  }
  return count;
}

/** How a layer reaches the screen; each form is drawn by its own pass. */
struct LayerForm {
  const char *name{};

  int z_index{0};

  bool depth_sorted{false};
};

constexpr auto k_layer_forms = std::to_array<LayerForm>({
    {.name = "ground", .z_index = 0, .depth_sorted = false},
    {.name = "depth-sorted overlay", .z_index = 1, .depth_sorted = true},
    {.name = "overlay", .z_index = 1, .depth_sorted = false},
});

/** Load the 2×2 fixture map and give its one layer `form` and the condition "hearth_lit". */
void load_conditional_map(TileRecordingRenderer &renderer, RenderState &state, const LayerForm &form,
                          const corundum::core::GameConfig &config) {
  const auto map_path = std::filesystem::path{CORUNDUM_LIFECYCLE_TEST_FIXTURES_DIR} / "tilemaps/lifecycle_test.json";
  REQUIRE(corundum::render::load_map(disk(), renderer, state, map_path.string(), config).has_value());
  auto *single = std::get_if<corundum::render::SingleMapArea>(&state.area);
  REQUIRE(single != nullptr);
  tilemap::TilemapLayer &layer = single->map.tilemap.layers[0];
  layer.z_index = form.z_index;
  layer.depth_sorted = form.depth_sorted;
  layer.when = "hearth_lit";
  single->map.above_z = {1};
  single->map.layer_caches = corundum::render::build_layer_render_caches(single->map.tilemap);
}

void render_frame(TileRecordingRenderer &renderer, RenderState &state, const corundum::core::GameConfig &config,
                  const corundum::world::Scene &scene, corundum::core::math::IntSize window_logical) {
  corundum::render::render(renderer, state, config, scene, 1.f, window_logical);
}

} // namespace

TEST_CASE("render: a single map draws every non-empty cell once") {
  const corundum::core::GameConfig config = corundum::test::make_world_config(CORUNDUM_LIFECYCLE_TEST_FIXTURES_DIR);
  TileRecordingRenderer renderer;
  RenderState state;
  REQUIRE(corundum::render::load_map(
              disk(), renderer, state,
              (std::filesystem::path{CORUNDUM_LIFECYCLE_TEST_FIXTURES_DIR} / "tilemaps/lifecycle_test.json").string(),
              config)
              .has_value());
  auto scene = std::make_unique<corundum::world::Scene>();
  scene->camera = {.x = -50000.f, .y = -50000.f, .zoom = 1.f};
  state.previous_step.camera = {.x = -50000.f, .y = -50000.f};
  state.previous_step.zoom = 1.f;

  render_frame(renderer, state, config, *scene, {.width = 100000, .height = 100000});

  const std::size_t expected = count_drawable_cells(*corundum::render::active_tilemap(state));
  REQUIRE(expected > 0);
  CHECK_EQ(renderer.sprites.size(), expected);
}

TEST_CASE("render: a world draws every non-empty cell of every resident chunk once") {
  const corundum::core::GameConfig config = corundum::test::make_world_config(CORUNDUM_LIFECYCLE_TEST_FIXTURES_DIR);
  TileRecordingRenderer renderer;
  RenderState state;
  REQUIRE(corundum::render::load_world(disk(), renderer, state, config, {}).has_value());
  auto scene = std::make_unique<corundum::world::Scene>();
  scene->camera = {.x = -50000.f, .y = -50000.f, .zoom = 1.f};
  state.previous_step.camera = {.x = -50000.f, .y = -50000.f};
  state.previous_step.zoom = 1.f;

  render_frame(renderer, state, config, *scene, {.width = 100000, .height = 100000});

  const auto &world_area = corundum::test::world_area_of(state);
  std::size_t expected = 0;
  for (const corundum::render::ChunkEntry &chunk : world_area.chunks.active())
    expected += count_drawable_cells(chunk.tilemap);
  REQUIRE(expected > 0);
  CHECK_EQ(renderer.sprites.size(), expected);
}

TEST_CASE("render: a conditional layer draws only while its condition holds") {
  constexpr std::size_t k_map_cells = 4;
  const corundum::core::GameConfig config = corundum::test::make_world_config(CORUNDUM_LIFECYCLE_TEST_FIXTURES_DIR);
  const auto scene = std::make_unique<corundum::world::Scene>();
  scene->camera = {.x = -50000.f, .y = -50000.f, .zoom = 1.f};

  for (const LayerForm &form : k_layer_forms) {
    INFO("layer form: ", std::string{form.name});
    TileRecordingRenderer renderer;
    RenderState state;
    load_conditional_map(renderer, state, form, config);
    state.previous_step.camera = {.x = -50000.f, .y = -50000.f};

    render_frame(renderer, state, config, *scene, {.width = 100000, .height = 100000});
    CHECK_EQ(renderer.sprites.size(), 0u);

    corundum::render::update_layer_visibility(state, [](std::string_view when) { return when == "hearth_lit"; });
    render_frame(renderer, state, config, *scene, {.width = 100000, .height = 100000});
    CHECK_EQ(renderer.sprites.size(), k_map_cells);
  }
}

TEST_CASE("render: depth-sorted layers sharing a cell draw in layer order") {
  constexpr int k_map_side = 8;
  constexpr std::size_t k_map_cells = 64;
  const corundum::core::GameConfig config = corundum::test::make_world_config(CORUNDUM_LIFECYCLE_TEST_FIXTURES_DIR);
  TileRecordingRenderer renderer;
  RenderState state;
  const auto map_path = std::filesystem::path{CORUNDUM_LIFECYCLE_TEST_FIXTURES_DIR} / "tilemaps/lifecycle_test.json";
  REQUIRE(corundum::render::load_map(disk(), renderer, state, map_path.string(), config).has_value());
  auto *single = std::get_if<corundum::render::SingleMapArea>(&state.area);
  REQUIRE(single != nullptr);

  // A wall in every cell and a door over each wall. The doors are mirrored to tell them apart.
  tilemap::Tilemap &map = single->map.tilemap;
  map.width = k_map_side;
  map.height = k_map_side;
  tilemap::TilemapLayer &wall = map.layers[0];
  wall.z_index = 1;
  wall.depth_sorted = true;
  wall.tiles.assign(k_map_cells, 0);
  const tilemap::TilemapLayer door = wall;
  map.layers.push_back(door);
  single->map.layer_caches = corundum::render::build_layer_render_caches(map);
  single->map.layer_caches[1].flip_flags.assign(k_map_cells, tilemap::k_flip_h);

  const auto scene = std::make_unique<corundum::world::Scene>();
  scene->camera = {.x = -50000.f, .y = -50000.f, .zoom = 1.f};
  state.previous_step.camera = {.x = -50000.f, .y = -50000.f};
  render_frame(renderer, state, config, *scene, {.width = 100000, .height = 100000});

  REQUIRE_EQ(renderer.sprites.size(), 2 * k_map_cells);
  for (std::size_t i = 0; i < renderer.sprites.size(); ++i) {
    const corundum::platform::DrawSprite &drawn = renderer.sprites[i];
    INFO("draw ", i, " at ", drawn.position.x, ",", drawn.position.y);
    const auto first_in_cell =
        std::ranges::find_if(renderer.sprites, [&](const corundum::platform::DrawSprite &sprite) {
          return sprite.position.x == drawn.position.x && sprite.position.y == drawn.position.y;
        });
    CHECK_FALSE(first_in_cell->flip_x);
  }
}

TEST_CASE("update_layer_visibility: with no area loaded, no condition is asked about") {
  RenderState state;
  int conditions_asked = 0;

  corundum::render::update_layer_visibility(state, [&](std::string_view) {
    ++conditions_asked;
    return true;
  });

  CHECK_EQ(conditions_asked, 0);
  CHECK_EQ(corundum::render::mode(state), corundum::render::RenderMode::None);
}

TEST_CASE("update_layer_visibility: reaches the layers of every resident chunk") {
  RenderState state;
  corundum::render::WorldArea &area = corundum::test::emplace_world_area(state);
  for (const int col : {0, 1}) {
    corundum::render::ChunkEntry chunk;
    chunk.coord = {.col = col, .row = 0};
    chunk.tilemap.layers.resize(1);
    chunk.tilemap.layers[0].when = "hearth_lit";
    chunk.layer_caches = corundum::render::build_layer_render_caches(chunk.tilemap);
    area.chunks.add_active(std::move(chunk));
  }

  corundum::render::update_layer_visibility(state, [](std::string_view when) { return when == "hearth_lit"; });

  REQUIRE_EQ(area.chunks.active_size(), 2u);
  CHECK(area.chunks.active_at(0).layer_caches[0].visible);
  CHECK(area.chunks.active_at(1).layer_caches[0].visible);
}

TEST_CASE("render: a camera far from the area draws no tiles") {
  const corundum::core::GameConfig config = corundum::test::make_world_config(CORUNDUM_LIFECYCLE_TEST_FIXTURES_DIR);
  TileRecordingRenderer renderer;
  RenderState state;
  REQUIRE(corundum::render::load_map(
              disk(), renderer, state,
              (std::filesystem::path{CORUNDUM_LIFECYCLE_TEST_FIXTURES_DIR} / "tilemaps/lifecycle_test.json").string(),
              config)
              .has_value());
  auto scene = std::make_unique<corundum::world::Scene>();
  scene->camera = {.x = 1e6f, .y = 1e6f, .zoom = 1.f};
  state.previous_step.camera = {.x = 1e6f, .y = 1e6f};
  state.previous_step.zoom = 1.f;

  render_frame(renderer, state, config, *scene, {.width = 320, .height = 240});

  CHECK(renderer.sprites.empty());
}

TEST_CASE("render: a failed load_map after a single map draws nothing") {
  const std::filesystem::path fixtures{CORUNDUM_LIFECYCLE_TEST_FIXTURES_DIR};
  const corundum::core::GameConfig config = corundum::test::make_world_config(CORUNDUM_LIFECYCLE_TEST_FIXTURES_DIR);
  TileRecordingRenderer renderer;
  RenderState state;
  const std::filesystem::path lifecycle_map_path = fixtures / "tilemaps/lifecycle_test.json";
  const std::filesystem::path missing_map_path = fixtures / "tilemaps/missing.json";
  REQUIRE(corundum::render::load_map(disk(), renderer, state, lifecycle_map_path.string(), config).has_value());
  const auto failed = corundum::render::load_map(disk(), renderer, state, missing_map_path.string(), config);
  REQUIRE_FALSE(failed.has_value());
  CHECK_EQ(failed.error(), std::format("tilemap: cannot open: {}", missing_map_path.string()));
  auto scene = std::make_unique<corundum::world::Scene>();
  scene->camera = {.x = -50000.f, .y = -50000.f, .zoom = 1.f};
  state.previous_step.camera = {.x = -50000.f, .y = -50000.f};
  state.previous_step.zoom = 1.f;

  render_frame(renderer, state, config, *scene, {.width = 100000, .height = 100000});

  CHECK(renderer.sprites.empty());
}

TEST_CASE("render: the frame's world view is kept for screens that draw over the world") {
  const corundum::core::GameConfig config = corundum::test::make_world_config(CORUNDUM_LIFECYCLE_TEST_FIXTURES_DIR);
  TileRecordingRenderer renderer;
  RenderState state;
  state.previous_step.camera = {.x = 10.f, .y = 20.f};
  state.previous_step.zoom = 1.f;
  const auto scene = std::make_unique<corundum::world::Scene>();
  scene->camera.x = 30.f;
  scene->camera.y = 60.f;
  scene->camera.zoom = 3.f;

  corundum::render::render(renderer, state, config, *scene, 0.5f, {.width = 640, .height = 480});

  CHECK_EQ(state.world_view.camera.x, 20.f);
  CHECK_EQ(state.world_view.camera.y, 40.f);
  CHECK_EQ(state.world_view.zoom, 2.f);
  CHECK_EQ(state.world_view.viewport_size.x, 640.f);
  CHECK_EQ(state.world_view.viewport_size.y, 480.f);
}
