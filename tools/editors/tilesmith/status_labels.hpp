// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include "coords.hpp"
#include <corundum/world/tilemap/tilemap.hpp>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// The text of tilesmith's status-bar segments, built from the map and the editor's selection without
// ImGui so tests can check it. Each label is the segment's full text, brackets included, and an empty
// label hides its segment.
namespace tools::tilesmith {

/** The cell under the cursor, on the active layer. */
struct HoveredCell {
  TileCoord cell{};

  /** The active layer; never null. */
  const corundum::world::tilemap::TilemapLayer *layer{};
};

/** `[layer: <name>]`, or `[layer: ?]` when `active_layer` is past the last layer.
 *  @pre `active_layer` >= 0.
 */
[[nodiscard]] std::string layer_label(const corundum::world::tilemap::Tilemap &map, int active_layer);

/** `[<name>]` for the palette selection, or `[id: <local id>]` when its atlas has no name for it;
 *  empty when no tileset owns `gid`.
 */
[[nodiscard]] std::string selected_tile_label(const corundum::world::tilemap::Tilemap &map,
                                              corundum::world::tilemap::TileId gid);

/** The cell under `cursor` on the active layer.
 *  @pre `active_layer` >= 0.
 *  @return std::nullopt when the cursor is off the map (tilesmith stores -1 then) or `active_layer`
 *  is past the last layer.
 */
[[nodiscard]] std::optional<HoveredCell> find_hovered_cell(const corundum::world::tilemap::Tilemap &map,
                                                           int active_layer, TileCoord cursor);

/** What the hovered cell holds: `[hover (c,r): empty]`, `[hover (c,r): GID g local_id l (<name>)]`
 *  with `?` for a tile the atlas doesn't name, or `[hover (c,r): GID g (no tileset)]`.
 *  @pre `hovered.cell` lies on the map, as find_hovered_cell guarantees.
 */
[[nodiscard]] std::string hover_label(const corundum::world::tilemap::Tilemap &map, const HoveredCell &hovered);

/** `[flip: HV]`, `[flip: H]` or `[flip: V]` when `flip` is exactly those k_flip_h / k_flip_v bits;
 *  empty otherwise.
 */
[[nodiscard]] std::string_view flip_label(std::uint8_t flip);

/** `[elev brush:<brush> hover:<elevation>]`, or `[elev brush:<brush>]` with no hovered cell.
 *
 *  The hover value is the active layer's own elevation at the cell, not the cross-layer
 *  elevation_at(), because it should show what a paint stroke on the active layer will do. A layer
 *  with no elevation data reads 0.
 */
[[nodiscard]] std::string elevation_label(const corundum::world::tilemap::Tilemap &map, std::uint8_t brush,
                                          const std::optional<HoveredCell> &hovered);

/** `[ramp axis: N-S]` or `[ramp axis: E-W]`. */
[[nodiscard]] std::string_view ramp_label(corundum::world::tilemap::RampAxis axis);

} // namespace tools::tilesmith
