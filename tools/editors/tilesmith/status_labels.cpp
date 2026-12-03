// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "status_labels.hpp"
#include "coords.hpp"
#include <cassert>
#include <corundum/world/tilemap/tilemap.hpp>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tools::tilesmith {

using corundum::world::tilemap::cell_index;
using corundum::world::tilemap::find_tileset;
using corundum::world::tilemap::k_empty_tile;
using corundum::world::tilemap::k_flip_h;
using corundum::world::tilemap::k_flip_v;
using corundum::world::tilemap::RampAxis;
using corundum::world::tilemap::TileId;
using corundum::world::tilemap::Tilemap;
using corundum::world::tilemap::TilemapLayer;
using corundum::world::tilemap::TilemapTileset;

namespace {

/** A tile's index within its tileset and the atlas's name for it; the name is empty when the atlas
 *  names fewer tiles.
 */
struct TileIdentity {
  int local_id{};

  std::string_view name{};
};

/** `gid`'s identity within `tileset`.
 *  @pre `tileset` owns `gid`, as find_tileset guarantees, so the local id is never negative.
 */
TileIdentity identify_tile(const TilemapTileset &tileset, TileId gid) {
  const int local_id = gid - tileset.first_gid;
  assert(local_id >= 0);
  const std::vector<std::string> &names = tileset.info.tile_names;
  if (std::cmp_greater_equal(local_id, names.size()))
    return {.local_id = local_id};
  return {.local_id = local_id, .name = names[static_cast<std::size_t>(local_id)]};
}

/** `active_layer`'s layer, or nullptr when it is past the last layer.
 *  @pre `active_layer` >= 0.
 */
const TilemapLayer *find_active_layer(const Tilemap &map, int active_layer) {
  assert(active_layer >= 0);
  if (std::cmp_greater_equal(active_layer, map.layers.size()))
    return nullptr;
  return &map.layers[static_cast<std::size_t>(active_layer)];
}

} // namespace

std::string layer_label(const Tilemap &map, int active_layer) {
  const TilemapLayer *layer = find_active_layer(map, active_layer);
  if (layer == nullptr)
    return "[layer: ?]";
  return std::format("[layer: {}]", layer->name);
}

std::string selected_tile_label(const Tilemap &map, TileId gid) {
  const TilemapTileset *tileset = find_tileset(map.tilesets, gid);
  if (tileset == nullptr)
    return {};
  const TileIdentity tile = identify_tile(*tileset, gid);
  if (tile.name.empty())
    return std::format("[id: {}]", tile.local_id);
  return std::format("[{}]", tile.name);
}

std::optional<HoveredCell> find_hovered_cell(const Tilemap &map, int active_layer, TileCoord cursor) {
  const bool col_on_map = 0 <= cursor.col && cursor.col < map.width;
  const bool row_on_map = 0 <= cursor.row && cursor.row < map.height;
  if (!col_on_map || !row_on_map)
    return std::nullopt;
  const TilemapLayer *layer = find_active_layer(map, active_layer);
  if (layer == nullptr)
    return std::nullopt;
  return HoveredCell{.cell = cursor, .layer = layer};
}

std::string hover_label(const Tilemap &map, const HoveredCell &hovered) {
  const auto [col, row] = hovered.cell;
  const TileId gid = map.layer_view(*hovered.layer)[row, col];
  if (gid == k_empty_tile)
    return std::format("[hover ({},{}): empty]", col, row);
  const TilemapTileset *tileset = find_tileset(map.tilesets, gid);
  if (tileset == nullptr)
    return std::format("[hover ({},{}): GID {} (no tileset)]", col, row, gid);
  const TileIdentity tile = identify_tile(*tileset, gid);
  const std::string_view name = tile.name.empty() ? std::string_view{"?"} : tile.name;
  return std::format("[hover ({},{}): GID {} local_id {} ({})]", col, row, gid, tile.local_id, name);
}

std::string_view flip_label(std::uint8_t flip) {
  if (flip == (k_flip_h | k_flip_v))
    return "[flip: HV]";
  if (flip == k_flip_h)
    return "[flip: H]";
  if (flip == k_flip_v)
    return "[flip: V]";
  return {};
}

std::string elevation_label(const Tilemap &map, std::uint8_t brush, const std::optional<HoveredCell> &hovered) {
  if (!hovered.has_value())
    return std::format("[elev brush:{}]", brush);
  const std::vector<std::uint8_t> &elevation = hovered->layer->elevation;
  const auto [col, row] = hovered->cell;
  const int hover_elevation = elevation.empty() ? 0 : elevation[cell_index(map.width, col, row)];
  return std::format("[elev brush:{} hover:{}]", brush, hover_elevation);
}

std::string_view ramp_label(RampAxis axis) {
  switch (axis) {
    case RampAxis::NorthSouth: return "[ramp axis: N-S]";
    case RampAxis::EastWest: return "[ramp axis: E-W]";
  }
  return "[ramp axis: ?]";
}

} // namespace tools::tilesmith
