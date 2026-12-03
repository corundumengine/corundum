// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <doctest/doctest.h>

#include "coords.hpp"
#include "status_labels.hpp"

#include <corundum/world/tilemap/tilemap.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace tilemap = corundum::world::tilemap;
using tools::tilesmith::elevation_label;
using tools::tilesmith::find_hovered_cell;
using tools::tilesmith::flip_label;
using tools::tilesmith::hover_label;
using tools::tilesmith::HoveredCell;
using tools::tilesmith::layer_label;
using tools::tilesmith::ramp_label;
using tools::tilesmith::selected_tile_label;
using tools::tilesmith::TileCoord;

namespace {

// The test map's one tileset starts at GID 10, holds three tiles and names only the first two.
constexpr tilemap::TileId k_grass_gid = 10;

constexpr tilemap::TileId k_stone_gid = 11;

constexpr tilemap::TileId k_unnamed_gid = 12;

// Past the tileset's last tile, so no tileset owns it.
constexpr tilemap::TileId k_unowned_gid = 20;

constexpr std::uint8_t k_brush = 7;

/** A 2×2 map with one tileset and two layers. Layer 0, "ground", holds (col, row) (0,0) grass,
 *  (1,0) an unowned GID, (0,1) the unnamed tile and (1,1) nothing, with elevations 3, 5, 8 and 9 in
 *  that order. Layer 1, "walls", is empty and has no elevation data.
 */
tilemap::Tilemap make_test_map() {
  tilemap::Tilemap map;
  map.width = 2;
  map.height = 2;

  tilemap::TilemapTileset tileset;
  tileset.first_gid = k_grass_gid;
  tileset.info.tile_count = 3;
  tileset.info.tile_names = {"grass", "stone"};
  map.tilesets.push_back(std::move(tileset));

  tilemap::TilemapLayer ground;
  ground.name = "ground";
  ground.tiles = {k_grass_gid, k_unowned_gid, k_unnamed_gid, tilemap::k_empty_tile};
  ground.elevation = {3, 5, 8, 9};
  map.layers.push_back(std::move(ground));

  tilemap::TilemapLayer walls;
  walls.name = "walls";
  walls.tiles.assign(4, tilemap::k_empty_tile);
  map.layers.push_back(std::move(walls));
  return map;
}

} // namespace

TEST_CASE("layer_label: names the last layer when it is active") {
  const tilemap::Tilemap map = make_test_map();

  CHECK_EQ(layer_label(map, 1), "[layer: walls]");
}

TEST_CASE("layer_label: shows a question mark when the active layer is past the last layer") {
  const tilemap::Tilemap map = make_test_map();

  CHECK_EQ(layer_label(map, 2), "[layer: ?]");
}

TEST_CASE("selected_tile_label: labels each kind of palette selection") {
  struct Row {
    tilemap::TileId gid{};

    std::string expected;
  };

  const std::vector<Row> rows = {
      {.gid = k_stone_gid, .expected = "[stone]"},
      {.gid = k_unnamed_gid, .expected = "[id: 2]"},
      {.gid = k_unowned_gid, .expected = ""},
      {.gid = tilemap::k_empty_tile, .expected = ""},
  };
  const tilemap::Tilemap map = make_test_map();

  for (const Row &row : rows) {
    INFO("gid ", row.gid);
    CHECK_EQ(selected_tile_label(map, row.gid), row.expected);
  }
}

TEST_CASE("find_hovered_cell: returns the cursor cell and the active layer on the map's edges") {
  struct Row {
    TileCoord cursor{};

    int active_layer{};
  };

  const std::vector<Row> rows = {
      {.cursor = {.col = 0, .row = 0}, .active_layer = 0},
      {.cursor = {.col = 1, .row = 1}, .active_layer = 1},
  };
  const tilemap::Tilemap map = make_test_map();

  for (const Row &row : rows) {
    INFO("col=", row.cursor.col, " row=", row.cursor.row, " layer=", row.active_layer);
    const std::optional<HoveredCell> hovered = find_hovered_cell(map, row.active_layer, row.cursor);
    REQUIRE(hovered.has_value());
    // REQUIRE already ends the case on a miss; clang-tidy's optional-access check needs the if.
    if (hovered.has_value()) {
      CHECK_EQ(hovered->cell.col, row.cursor.col);
      CHECK_EQ(hovered->cell.row, row.cursor.row);
      CHECK_EQ(hovered->layer, &map.layers[static_cast<std::size_t>(row.active_layer)]);
    }
  }
}

TEST_CASE("find_hovered_cell: finds no cell when one input leaves the map or its layers") {
  // Each row changes one input from the in-range cursor (1,1) on layer 1.
  struct Row {
    TileCoord cursor{};

    int active_layer{};
  };

  const std::vector<Row> rows = {
      {.cursor = {.col = -1, .row = 1}, .active_layer = 1}, {.cursor = {.col = 2, .row = 1}, .active_layer = 1},
      {.cursor = {.col = 1, .row = -1}, .active_layer = 1}, {.cursor = {.col = 1, .row = 2}, .active_layer = 1},
      {.cursor = {.col = 1, .row = 1}, .active_layer = 2},
  };
  const tilemap::Tilemap map = make_test_map();

  for (const Row &row : rows) {
    INFO("col=", row.cursor.col, " row=", row.cursor.row, " layer=", row.active_layer);
    CHECK_FALSE(find_hovered_cell(map, row.active_layer, row.cursor).has_value());
  }
}

TEST_CASE("hover_label: describes each kind of cell on the active layer") {
  struct Row {
    TileCoord cell{};

    std::string expected;
  };

  const std::vector<Row> rows = {
      {.cell = {.col = 0, .row = 0}, .expected = "[hover (0,0): GID 10 local_id 0 (grass)]"},
      {.cell = {.col = 0, .row = 1}, .expected = "[hover (0,1): GID 12 local_id 2 (?)]"},
      {.cell = {.col = 1, .row = 0}, .expected = "[hover (1,0): GID 20 (no tileset)]"},
      {.cell = {.col = 1, .row = 1}, .expected = "[hover (1,1): empty]"},
  };
  const tilemap::Tilemap map = make_test_map();
  const tilemap::TilemapLayer &ground = map.layers[0];

  for (const Row &row : rows) {
    INFO("col=", row.cell.col, " row=", row.cell.row);
    CHECK_EQ(hover_label(map, {.cell = row.cell, .layer = &ground}), row.expected);
  }
}

TEST_CASE("flip_label: names each flip combination") {
  struct Row {
    std::uint8_t flip{};

    std::string expected;
  };

  const std::vector<Row> rows = {
      {.flip = 0, .expected = ""},
      {.flip = tilemap::k_flip_h, .expected = "[flip: H]"},
      {.flip = tilemap::k_flip_v, .expected = "[flip: V]"},
      {.flip = tilemap::k_flip_h | tilemap::k_flip_v, .expected = "[flip: HV]"},
  };

  for (const Row &row : rows) {
    INFO("flip ", static_cast<int>(row.flip));
    CHECK_EQ(flip_label(row.flip), row.expected);
  }
}

TEST_CASE("elevation_label: shows the brush and the hovered cell's elevation on the active layer") {
  const tilemap::Tilemap map = make_test_map();
  const tilemap::TilemapLayer &ground = map.layers[0];
  const HoveredCell hovered{.cell = {.col = 1, .row = 0}, .layer = &ground};

  CHECK_EQ(elevation_label(map, k_brush, hovered), "[elev brush:7 hover:5]");
}

TEST_CASE("elevation_label: reads zero on a layer with no elevation data") {
  const tilemap::Tilemap map = make_test_map();
  const HoveredCell hovered{.cell = {.col = 1, .row = 0}, .layer = &map.layers[1]};

  CHECK_EQ(elevation_label(map, k_brush, hovered), "[elev brush:7 hover:0]");
}

TEST_CASE("elevation_label: shows only the brush with no hovered cell") {
  const tilemap::Tilemap map = make_test_map();

  CHECK_EQ(elevation_label(map, k_brush, std::nullopt), "[elev brush:7]");
}

TEST_CASE("ramp_label: names each ramp axis") {
  CHECK_EQ(ramp_label(tilemap::RampAxis::NorthSouth), "[ramp axis: N-S]");
  CHECK_EQ(ramp_label(tilemap::RampAxis::EastWest), "[ramp axis: E-W]");
}
