// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <expected>
#include <filesystem>
#include <nlohmann/json_fwd.hpp>
#include <string>
#include <vector>

namespace corundum::core {
class ContentSource;
}

// Portals: tile-grid trigger rectangles, authored per map under paths.portals_dir, that send the
// player to another map, back to the overworld, or to another world chunk. Physics tests overlap
// with portal_overlaps(). A chunk-to-chunk portal moves the player at once. Any other asks first
// through TransitionPrompt (transition_prompt.hpp); on Yes it queues a MapTransition, which
// Engine::advance_scene_transition() runs behind a fade through handle_map_transition().
namespace corundum::world {

/** Current schema version for portals JSON. Absent field is treated as version 1. */
constexpr int k_portals_schema_version = 1;

/** A one-way map transition trigger in tile-grid space.
 *
 *  Defines a rectangular region on the current map that, when overlapped by the
 *  player, initiates a transition to `target_map`, spawning the player at the
 *  tile coordinate (`spawn_col`, `spawn_row`) in that map.
 *
 *  Stored in the same tile-grid units as collision rects (see
 *  corundum::world::tilemap::CollisionRect) rather than world pixels, so
 *  the physics system can test the player's AABB against it directly — no
 *  per-frame conversion round trip needed.
 */
struct Portal {
  /** Left tile column of the trigger rect. */
  float col = 0.f;

  /** Top tile row of the trigger rect. */
  float row = 0.f;

  /** Width of trigger rect in tiles. */
  float w = 0.f;

  /** Height of trigger rect in tiles. */
  float h = 0.f;

  /** Path to the target tilemap JSON (empty for chunk-to-chunk portals). */
  std::string target_map{};

  /** Tile column for player spawn in the target map or chunk. */
  int spawn_col = 0;

  /** Tile row for player spawn in the target map or chunk. */
  int spawn_row = 0;

  /** World-mode target chunk column (-1 = single-map portal). */
  int target_chunk_col = -1;

  /** World-mode target chunk row. */
  int target_chunk_row = -1;

  /** Exit the current interior back to the configured overworld. */
  bool return_to_world = false;

  /** Value equality over every field — lets a consumer tell two triggers apart even
   *  when they share a rect (e.g. the same cell at different elevations/targets).
   */
  [[nodiscard]] friend bool operator==(const Portal &, const Portal &) = default;
};

/** True when a tile-grid AABB overlaps `portal`'s trigger rect.
 *
 *  Both spaces are tile-grid and the test is half-open on every edge, so an AABB whose
 *  edge merely touches the portal's edge does not overlap. This is the single source of
 *  truth for portal-overlap geometry, shared by physics detection and `TransitionPrompt`.
 *
 *  @param portal Portal whose trigger rect (`col`, `row`, `w`, `h`) is tested.
 *  @param col0   Left edge of the AABB.
 *  @param col1   Right edge of the AABB.
 *  @param row0   Top edge of the AABB.
 *  @param row1   Bottom edge of the AABB.
 */
[[nodiscard]] constexpr bool portal_overlaps(const Portal &portal, float col0, float col1, float row0,
                                             float row1) noexcept {
  return col1 > portal.col && col0 < portal.col + portal.w && row1 > portal.row && row0 < portal.row + portal.h;
}

/** Pending map transition request produced when the player steps on a portal.
 *
 *  Written into `scene.pending_transition` by the update system; consumed and
 *  cleared by corundum::world::handle_map_transition.
 */
struct MapTransition {
  /** Path to the target tilemap JSON. */
  std::string target_map{};

  /** Tile column for player spawn in the target map. */
  int spawn_col = 0;

  /** Tile row for player spawn in the target map. */
  int spawn_row = 0;

  /** Re-load the configured overworld instead of a named map. */
  bool return_to_world = false;
};

/** Load portals from a portal JSON file.
 *
 *  Expects an object with a "portals" array, each entry giving a tile-grid rect
 *  (col, row, w, h) — the same coordinate space tilesmith authors and saves them
 *  in, so no conversion happens at load time. An optional "schema_version" field
 *  is checked before the entries are parsed; an absent field is treated
 *  as version 1. The legacy "target_chunk_x"/"target_chunk_y" spellings are still
 *  accepted and normalised onto target_chunk_col/target_chunk_row.
 *
 *  @param path Path to the portals JSON (e.g. "data/portals/world.json").
 *  @return Loaded portals in tile-grid space (empty when `path` is absent or
 *          declares none), or std::unexpected with an error description on open,
 *          schema version, or parse failure.
 *  @note A file that exists but cannot be opened is reported as an error rather
 *        than silently treated as absent.
 */
[[nodiscard]] std::expected<std::vector<Portal>, std::string> load_portals(const core::ContentSource &content,
                                                                           const std::filesystem::path &path);

/** Serialize a list of portals to JSON matching the portals file format.
 *
 *  Emits the current `k_portals_schema_version` and only writes the optional
 *  target_chunk_* and return_to_world keys when they are actually set.
 *
 *  @param portals  The portals to serialize.
 *  @return JSON object with a "portals" array, suitable for write_json().
 *  @note The tile-grid rect fields are emitted as integers, so a fractional
 *        col/row/w/h would be truncated.
 */
[[nodiscard]] nlohmann::json serialize(const std::vector<Portal> &portals);

} // namespace corundum::world
