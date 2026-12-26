// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <corundum/world/world_bounds.hpp>

namespace corundum::world {

struct MapView; // defined in map_view.hpp — forward-declared to keep this header light.

/** Top-left world-pixel coordinate of the visible viewport.
 *
 *  A small value type: public position/zoom fields, no invariant, no lifecycle.
 *  The operations below are intrinsic camera behaviour — they mutate this camera
 *  given per-call context, and never store collaborators.
 */
class Camera {
public:
  // Camera feel constants — tuned for feel, deliberately not GameConfig fields.

  /** On-screen follow dead-zone width in px. */
  static constexpr float k_horizontal_margin{200.0f};

  /** On-screen follow dead-zone height in px. */
  static constexpr float k_vertical_margin{150.0f};

  /** Multiplicative step per zoom notch. */
  static constexpr float k_zoom_base{1.1f};

  float x{0.f};
  float y{0.f};

  /** Camera-level zoom factor; 1.0 = no zoom. Renderer-only projection scale —
   *  never baked into tile/collision/walkability projection math.
   */
  float zoom{1.f};

  /** Update the camera position to follow a target with a dead zone.
   *
   *  The camera only moves when the target crosses a dead zone around the
   *  viewport centre. This prevents micro-jitter from small movements
   *  (idle animation, velocity rounding). If the world is smaller than the
   *  effective viewport on an axis, the camera is centered on the world along
   *  that axis instead of clamped.
   *
   *   @param player_x        Target X world position in px.
   *   @param player_y        Target Y world position in px.
   *   @param map             Map dimensions for viewport clamping (`world_bounds`).
   *   @param viewport_width  Viewport width in logical points.
   *   @param viewport_height Viewport height in logical points.
   *   @pre zoom > 0.
   *   @post The viewport does not extend beyond the map, unless the map is smaller
   *         than the effective viewport, in which case it is centered on the map.
   *   Performance: O(1). No heap allocation.
   */
  void follow_player(float player_x, float player_y, const MapView &map, float viewport_width,
                     float viewport_height) noexcept;

  /** Adjust zoom by `zoom_delta`, keeping the world point under
   *   (`anchor_x`, `anchor_y`) visually fixed.
   *
   *  Zoom steps multiplicatively: each notch multiplies zoom by `k_zoom_base`,
   *  clamped to `[min_zoom, max_zoom]`. The anchor is whatever screen point should
   *  stay put: the mouse cursor for scroll-wheel zoom, or the screen center for
   *  keyboard/gamepad zoom (which has no cursor to aim with).
   *
   *   @param zoom_delta Signed zoom amount for this call; a no-op at 0.
   *   @param anchor_x   Screen-space X (window pixels) to keep fixed.
   *   @param anchor_y   Screen-space Y (window pixels) to keep fixed.
   *   @param min_zoom   Lower clamp bound (GameConfig::min_zoom).
   *   @param max_zoom   Upper clamp bound (GameConfig::max_zoom).
   *   @pre zoom > 0, min_zoom > 0 and min_zoom <= max_zoom.
   *   @note The camera position is not re-clamped to the world bounds; callers
   *         re-clamp it via follow_player() or center_on() on the same step.
   *   Performance: O(1). No heap allocation.
   */
  void apply_zoom(float zoom_delta, float anchor_x, float anchor_y, float min_zoom, float max_zoom) noexcept;

  /** Center the camera on a world-space point, clamped to the world bounds.
   *
   *  Positions the viewport so (`target_x`, `target_y`) sits at its center,
   *  then clamps so the viewport does not extend beyond [0, width_px] × [0, height_px].
   *  If the world is smaller than the effective viewport on an axis, the camera
   *  is centered on the world along that axis (matching follow_player's edge
   *  behavior) instead of clamping.
   *
   *   @param target_x        World-space X to center on, in px.
   *   @param target_y        World-space Y to center on, in px.
   *   @param bounds          World width/height in px.
   *   @param viewport_width  Viewport width in logical points.
   *   @param viewport_height Viewport height in logical points.
   *   @pre zoom > 0.
   *   Performance: O(1). No heap allocation.
   */
  void center_on(float target_x, float target_y, WorldBounds bounds, float viewport_width,
                 float viewport_height) noexcept;
};

} // namespace corundum::world
