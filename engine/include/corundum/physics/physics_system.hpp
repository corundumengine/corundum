// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <corundum/core/math/isometric.hpp>
#include <corundum/entities/entity.hpp>
#include <corundum/entities/tables/collision_table.hpp>
#include <corundum/entities/tables/transform_table.hpp>
#include <corundum/input/actions.hpp>
#include <corundum/physics/collision.hpp>
#include <corundum/world/picking.hpp>

#include <vector>

namespace corundum::world {
struct MapView;
struct Portal;
struct Scene;
} // namespace corundum::world

// Player movement and collision, in tile-grid space. update_player() is the step world::update
// runs while exploring: held keys or a click-to-move path set the velocity, the position
// integrates, collision.hpp pushes it out of the map's collision rects and triangles and out of
// NPC bodies at the player's elevation, and walkability.hpp blocks steps too steep to climb.
// Stepping onto a portal either moves the player at once (between world chunks) or arms the
// scene's transition prompt. Map data arrives through MapView, so single maps and worlds share it.
namespace corundum::physics {

/** Set player velocity from held movement keys.
 *  @param transforms  SoA table; dx/dy for `player` are modified.
 *  @param player      EntityId of the player character.
 *  @param input       Current frame input state.
 *  @param player_speed Movement speed in isometric pixels/s.
 *  @param iso         Isometric projection parameters (half_tw, half_th).
 *  @note A player absent from `transforms` is a no-op.
 *  @post Player dx/dy set to 0 then adjusted for held directions; speed is normalised.
 *  Performance: O(1).
 */
void apply_input(entities::TransformTable &transforms, entities::EntityId player, const input::InputState &input,
                 float player_speed, core::math::IsometricParams iso) noexcept;

/** Advance `e`'s position by velocity * dt.
 *  @param transforms  SoA table; col/row for `e` are advanced.
 *  @param e           Entity to integrate.
 *  @param dt          Fixed timestep in seconds.
 *  @pre `e` must exist in `transforms`.
 *  @post Entity position updated by velocity * dt.
 */
void integrate(entities::TransformTable &transforms, entities::EntityId e, float dt) noexcept;

/** Drive velocity toward the next waypoint in a click-to-move path.
 *
 *  Aims at path.front() directly: a waypoint is a tile index, the same space as the
 *  entity's stored position, so the sprite's feet anchor needs no compensation here — it
 *  is applied once, in footprint_of. Pops the waypoint and moves on to the next one once
 *  this frame's movement would reach or pass it (uses dt to detect this robustly rather
 *  than an arbitrary distance epsilon). Zeroes velocity once the path empties.
 *
 *   @param transforms  SoA table; dc/dr for `player` are modified.
 *   @param player      EntityId of the player character.
 *   @param path        Remaining waypoints; front is popped on arrival.
 *   @param player_speed Movement speed in isometric pixels/s.
 *   @param iso         Isometric projection parameters (half_tw, half_th).
 *   @param dt          Fixed timestep in seconds.
 *   @note A player absent from `transforms` is a no-op.
 */
void follow_path(entities::TransformTable &transforms, entities::EntityId player, std::vector<world::TileCoord> &path,
                 float player_speed, core::math::IsometricParams iso, float dt) noexcept;

/** Full player step: input → integrate → collision resolve → portal detect.
 *
 *  Applies input, integrates velocity, converts iso↔Cartesian for collision
 *  resolution against tile rects and triangles, resolves NPC body collisions,
 *  clamps to map bounds, and arms scene.transition_prompt on portal overlap.
 *
 *   @param transforms    SoA table; read/written for player movement.
 *   @param collisions    Collision bounding boxes for all entities.
 *   @param player        EntityId of the player character.
 *   @param input         Current frame input state.
 *   @param player_speed  Movement speed in px/s.
 *   @param map           Active map view (tile colliders, bounds, portals).
 *   @param scene         May receive a transition_prompt on portal overlap.
 *   @param dt            Fixed timestep in seconds.
 *   @pre `player` must exist in `transforms` and `collisions`.
 *   @post Player position is clamped to map bounds.
 *   @post For cross-map and return-to-world portals, scene.transition_prompt is set and
 *         scene.mode becomes Prompt; handle_map_transition() runs the transition only after
 *         the player confirms. Chunk-to-chunk portals teleport the player immediately.
 *   Performance: O(n) over NPC count. No heap allocation.
 */
void update_player(entities::TransformTable &transforms, const entities::CollisionTable &collisions,
                   entities::EntityId player, const input::InputState &input, float player_speed,
                   const world::MapView &map, world::Scene &scene, float dt) noexcept;

/** Compute the elevation gate used to filter authored colliders by elevation.
 *
 *  Rounds the interpolated elevation to nearest so a player at elev 3.99 on a 0→4 ramp gates
 *  at elev 4 instead of elev 3 (where authored top-ramp colliders would be invisible). While
 *  the feet cell is a ramp, widens the tolerance to ceil(Δ/2) so both end elevations stay
 *  within range — without widening, the midpoint player (rounded to 2) would filter out
 *  colliders at both 0 and 4.
 *
 *  @param map   Active map view (uses elevation_map if set; World mode → defaults).
 *  @param col   Fractional tile column (player's pre-integrate position).
 *  @param row   Fractional tile row.
 *  @return Gate to pass to resolve_collisions / resolve_triangle_collisions.
 */
[[nodiscard]] ElevationGate compute_elevation_gate(const world::MapView &map, float col, float row) noexcept;

/** True if the player is at an elevation that matches the portal's cell elevation.
 *
 *  Looks up the portal's center cell elevation (rounded) and compares against
 *  `player_elev` within `elev_tolerance`. Without this gate, a player standing on
 *  a bridge (elev 5) would trigger a ground-floor portal (elev 0) authored at the
 *  same cell — they teleport down every time they cross it.
 *
 *  @param map             Active map view (uses elevation_map; World mode falls back to elev 0).
 *  @param portal          Portal whose center cell is the gating reference.
 *  @param player_elev     Player's rounded gate value (from compute_elevation_gate).
 *  @param elev_tolerance  Ramp-aware tolerance; 0 for off-ramp gating.
 */
[[nodiscard]] bool portal_elev_matches(const world::MapView &map, const world::Portal &portal, int player_elev,
                                       int elev_tolerance) noexcept;

} // namespace corundum::physics
