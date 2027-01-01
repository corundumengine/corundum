// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <corundum/core/game_config.hpp>
#include <corundum/core/math/isometric.hpp>
#include <corundum/core/math/vec.hpp>
#include <corundum/render/render_state.hpp>

#include <expected>
#include <optional>
#include <string>

namespace corundum::core {
class ContentSource;
}

namespace corundum::platform {
class Renderer;
}

namespace corundum::world {
struct Scene;
}

// Area residency: the only functions that load, stream or unload the area's tilemaps and
// textures. Residency changes only in these calls, never in render(); each function below says
// what it loads and what it keeps.
namespace corundum::render {

/** Unload the current area: release its textures, reset the area to none and return to
 *  RenderMode::None. Process-lifetime state (fonts, sprite_index, panel_skin, ui_scale,
 *  text_speed) is kept. Purges unreferenced textures, so call it between frames.
 *
 *  @post mode(state) is RenderMode::None and state.area_texture_ids is empty.
 */
void unload_world(platform::Renderer &renderer, RenderState &state);

/** Load a single tilemap for map mode.
 *  @param renderer      Renderer for tileset texture loading.
 *  @param state         Render state to populate with map data.
 *  @param tilemap_path  Path to the tilemap JSON.
 *  @param config        Game config (tile_scale, etc.).
 *  @return ok on success, or an error string on failure.
 *  @post On failure, mode(state) is RenderMode::None and state.area_texture_ids is empty.
 */
[[nodiscard]] std::expected<void, std::string> load_map(const core::ContentSource &content,
                                                        platform::Renderer &renderer, RenderState &state,
                                                        const std::string &tilemap_path,
                                                        const core::GameConfig &config);

/** What load_world() hands back so the caller can spawn the game world: the world's
 *  isometric projection and the spawn tile (the manifest centre unless WorldLoadParams overrides it).
 */
struct WorldLoadInfo {
  core::math::IsometricParams projection{};

  core::math::TilePos spawn_tile{};
};

/** Optional spawn parameters for a (re)load of the world in world mode.
 *
 *  Overrides the default manifest-centre spawn and derives the 3×3 streaming
 *  window centre from the requested spawn tile, so a return to a non-central
 *  overworld location spawns the player into a streamed chunk.
 */
struct WorldLoadParams {
  /** Overworld tile column (may be fractional); defaults to manifest centre. */
  std::optional<float> spawn_col;

  /** Overworld tile row (may be fractional); defaults to manifest centre. */
  std::optional<float> spawn_row;
};

/** Load the world manifest and initial chunks for world mode.
 *
 *  Loads the manifest JSON and the tilesets it lists in `preload_tilesets`, streams the
 *  3×3 chunk window around the centre, uploads all tileset textures, rebuilds collision aggregates, and returns
 *  the info the caller needs to spawn the game world.
 *
 *  @param renderer Renderer for chunk texture loading.
 *  @param state    Render state populated with world manifest + active chunks.
 *  @param config   Game config.
 *  @param params   Optional spawn tile; overrides the manifest-centre default
 *                  and re-centres the streaming window on that tile's chunk.
 *  @return WorldLoadInfo on success, or std::unexpected with an error message.
 *  @pre config.paths.world_manifest_path must be a valid manifest JSON file.
 *  @pre `content` outlives the loaded world, which streams its chunks through it.
 *  @post On success, std::holds_alternative<WorldArea>(state.area) and the window is non-empty.
 *        On failure, mode(state) is RenderMode::None and state.area_texture_ids is empty.
 */
[[nodiscard]] std::expected<WorldLoadInfo, std::string> load_world(const core::ContentSource &content,
                                                                   platform::Renderer &renderer, RenderState &state,
                                                                   const core::GameConfig &config,
                                                                   const WorldLoadParams &params = {});

/** Advance World-mode chunk streaming by one frame.
 *
 *  Recenters the chunk window on the player, drops chunks and pending loads the window has
 *  left, queues newly needed chunks, loads at most one pending chunk, and rebuilds the world
 *  aggregates (collision, walkability, portals) once if the active set changed. This is the only
 *  place world residency changes after load_world(); call it once per frame before the fixed
 *  steps, so the simulation always reads aggregates that match the resident chunks. No-op
 *  outside World mode or before any chunk is resident. Chunks are read through the content
 *  source load_world() was given.
 */
void stream_world_chunks(platform::Renderer &renderer, RenderState &state, const core::GameConfig &config,
                         const world::Scene &scene);

} // namespace corundum::render
