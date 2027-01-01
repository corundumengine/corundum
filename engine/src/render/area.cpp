// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <corundum/render/area.hpp>

#include <corundum/core/content_source.hpp>
#include <corundum/core/game_config.hpp>
#include <corundum/core/math/isometric.hpp>
#include <corundum/core/math/vec.hpp>
#include <corundum/entities/entity.hpp>
#include <corundum/platform/renderer.hpp>
#include <corundum/platform/resource_ids.hpp>
#include <corundum/render/chunk_window.hpp>
#include <corundum/render/layer_render_cache.hpp>
#include <corundum/render/render_state.hpp>
#include <corundum/render/world_aggregates.hpp>
#include <corundum/world/portals/portal.hpp>
#include <corundum/world/scene.hpp>
#include <corundum/world/tilemap/loader.hpp>
#include <corundum/world/tilemap/tilemap.hpp>
#include <corundum/world/tilemap/walkability.hpp>
#include <corundum/world/tilemap/world_manifest.hpp>

#include "core/warn_log.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace corundum::render {

namespace {

/** Drop the area's reference on every texture it holds. Nothing is destroyed until the next
 *  purge_unused_textures(), so a texture the next area also uses survives the swap.
 */
void release_area_textures(platform::Renderer &renderer, std::vector<platform::TextureId> &area_texture_ids) {
  for (const platform::TextureId id : area_texture_ids)
    renderer.release_texture(id);
  area_texture_ids.clear();
}

/** Record `ids` (just returned by load_texture) as area textures. The area keeps one reference
 *  per distinct texture: a repeat (two chunks sharing a tileset) hands its extra reference
 *  straight back. TextureId::Invalid, a failed load, holds no reference.
 */
void adopt_area_textures(platform::Renderer &renderer, std::vector<platform::TextureId> &area_texture_ids,
                         std::span<const platform::TextureId> ids) {
  for (const platform::TextureId id : ids) {
    if (id == platform::TextureId::Invalid)
      continue;
    if (std::ranges::contains(area_texture_ids, id))
      renderer.release_texture(id);
    else
      area_texture_ids.push_back(id);
  }
}

/** A tilemap with its tileset textures (Invalid where a texture failed) and its bands above ground. */
struct TilemapAssets {
  std::vector<int> above_z{};

  std::vector<LayerRenderCache> layer_caches{};

  world::tilemap::Tilemap tilemap{};

  std::vector<platform::TextureId> tileset_texture_ids{};
};

/** Load the tileset texture at `path`. One that fails to load is logged and gets
 *  TextureId::Invalid, which the tile pass skips: missing art draws nothing rather than failing
 *  the area.
 */
platform::TextureId load_tileset_texture(platform::Renderer &renderer, const std::string &path) {
  const auto loaded = renderer.load_texture(path);
  if (!loaded)
    corundum::detail::warn_log("[renderer] WARNING: could not load texture '{}'", path);
  return loaded.value_or(platform::TextureId::Invalid);
}

/** One id per tileset, in tileset order; TextureId::Invalid where a texture failed to load. */
std::vector<platform::TextureId> load_tileset_textures(platform::Renderer &renderer,
                                                       const world::tilemap::Tilemap &tilemap) {
  std::vector<platform::TextureId> ids;
  ids.reserve(tilemap.tilesets.size());
  for (const auto &tileset : tilemap.tilesets)
    ids.push_back(load_tileset_texture(renderer, tileset.info.path));
  return ids;
}

/** Sorted, deduplicated z_index values above the ground band (z_index > 0). */
std::vector<int> collect_above_ground_bands(const world::tilemap::Tilemap &tilemap) {
  std::vector<int> bands;
  for (const auto &layer : tilemap.layers)
    if (layer.z_index > 0)
      bands.push_back(layer.z_index);
  std::ranges::sort(bands);
  bands.erase(std::ranges::unique(bands).begin(), bands.end());
  return bands;
}

std::expected<TilemapAssets, std::string> load_tilemap_assets(world::tilemap::TilemapLoader &loader,
                                                              platform::Renderer &renderer,
                                                              const std::filesystem::path &path) {
  auto tilemap = loader.load_tilemap(path);
  if (!tilemap)
    return std::unexpected(std::move(tilemap).error());
  TilemapAssets assets{
      .above_z = collect_above_ground_bands(*tilemap),
      .layer_caches = render::build_layer_render_caches(*tilemap),
      .tileset_texture_ids = load_tileset_textures(renderer, *tilemap),
  };
  assets.tilemap = std::move(*tilemap);
  return assets;
}

std::expected<ChunkEntry, std::string> load_chunk_entry(platform::Renderer &renderer, WorldArea &area,
                                                        world::tilemap::ChunkCoord c, const core::GameConfig &config) {
  // Portals before textures: a portals failure then returns before any texture reference is
  // taken, since the caller adopts the references only from a successful entry.
  const std::filesystem::path chunk_path = area.manifest.chunk_path(c);
  const std::string stem = chunk_path.stem().string();
  const auto portals_path = std::filesystem::path(config.paths.portals_dir) / (stem + ".json");
  auto portals = world::load_portals(area.chunk_loader.content(), portals_path);
  if (!portals)
    return std::unexpected(std::format("portals for chunk {}: {}", stem, portals.error()));

  auto assets = load_tilemap_assets(area.chunk_loader, renderer, chunk_path);
  if (!assets)
    return std::unexpected(std::move(assets).error());
  return ChunkEntry{
      .coord = c,
      .tilemap = std::move(assets->tilemap),
      .tileset_texture_ids = std::move(assets->tileset_texture_ids),
      .above_z = std::move(assets->above_z),
      .layer_caches = std::move(assets->layer_caches),
      .portals = std::move(*portals),
  };
}

/** Fraction of a chunk the player must cross before the streaming window recenters.
 *  Relative to chunk_size so the margin scales with the world (2.56 tiles for a 128-tile
 *  chunk, 0.16 for an 8-tile one) rather than being tuned for a single chunk size.
 */
constexpr float k_recenter_margin_fraction = 0.02f;

struct PlayerCenter {
  world::tilemap::ChunkCoord chunk{};

  float col{};

  float row{};
};

/** Where the player stands and which chunk contains that position. */
PlayerCenter player_center(const WorldArea &area, const core::GameConfig &config, const world::Scene &scene) {
  using namespace world::tilemap;
  const auto iso = isometric_params(area, config);
  const auto pos_slot = scene.world.transforms.dense_index(scene.player);
  const float col = scene.world.transforms.col[pos_slot];
  const float row = scene.world.transforms.row[pos_slot];
  const auto [world_x, world_y] = core::math::tile_to_world(col, row, 0, iso);
  return {.chunk = chunk_at_iso(world_x, world_y, area.manifest, iso), .col = col, .row = row};
}

/** Recenter the window once the player has crossed far enough into the new center chunk. */
void recenter_window(WorldArea &area, const PlayerCenter &player) {
  const world::tilemap::ChunkCoord last = area.chunks.last_center();
  if (player.chunk == last)
    return;

  const float chunk_tiles = static_cast<float>(area.manifest.chunk_size);
  const float margin_tiles = k_recenter_margin_fraction * chunk_tiles;
  const float local_col = player.col - static_cast<float>(player.chunk.col * area.manifest.chunk_size);
  const float local_row = player.row - static_cast<float>(player.chunk.row * area.manifest.chunk_size);
  const bool x_ok =
      player.chunk.col == last.col || (local_col >= margin_tiles && local_col <= chunk_tiles - margin_tiles);
  const bool y_ok =
      player.chunk.row == last.row || (local_row >= margin_tiles && local_row <= chunk_tiles - margin_tiles);
  if (x_ok && y_ok)
    area.chunks.set_last_center(player.chunk);
}

/** Chunks the current window should hold, in row-major order. */
struct DesiredChunks {
  std::array<world::tilemap::ChunkCoord, ChunkWindow::k_max_active_chunks> coords{};

  std::size_t count{};

  [[nodiscard]] std::span<const world::tilemap::ChunkCoord> view() const noexcept { return {coords.data(), count}; }
};

DesiredChunks desired_chunks(const WorldArea &area) {
  using namespace world::tilemap;
  DesiredChunks desired;
  for (int dy = -ChunkWindow::k_radius; dy <= ChunkWindow::k_radius; ++dy) {
    for (int dx = -ChunkWindow::k_radius; dx <= ChunkWindow::k_radius; ++dx) {
      const ChunkCoord c{.col = area.chunks.last_center().col + dx, .row = area.chunks.last_center().row + dy};
      if (area.manifest.in_bounds(c))
        desired.coords[desired.count++] = c;
    }
  }
  return desired;
}

/** Recenter the window on the player, drop chunks and pending loads it has left, and queue
 *  newly needed chunks. @return true if any active chunk was removed. Does not rebuild the
 *  aggregates.
 */
bool sync_active_chunks(WorldArea &area, const core::GameConfig &config, const world::Scene &scene) {
  if (area.chunks.active_empty())
    return false;

  // A despawned player means no one to recenter on; leave the window where it is.
  if (!world::player_present(scene))
    return false;

  recenter_window(area, player_center(area, config, scene));

  const DesiredChunks desired = desired_chunks(area);
  const auto is_desired = [&](world::tilemap::ChunkCoord c) {
    return std::ranges::find(desired.view(), c) != desired.view().end();
  };
  const bool any_stale = area.chunks.prune_active([&](const ChunkEntry &e) { return is_desired(e.coord); });
  area.chunks.prune_pending(is_desired);

  for (const world::tilemap::ChunkCoord c : desired.view())
    area.chunks.enqueue_pending(c);

  return any_stale;
}

/** Load the front pending chunk into the active window. A chunk that fails to load is logged
 *  and marked failed so it is never retried. @return true if a chunk became active.
 */
bool load_one_pending_chunk(platform::Renderer &renderer, std::vector<platform::TextureId> &area_texture_ids,
                            WorldArea &area, const core::GameConfig &config) {
  const std::optional<world::tilemap::ChunkCoord> coord = area.chunks.pop_pending();
  if (!coord)
    return false;
  auto entry = load_chunk_entry(renderer, area, *coord, config);
  if (!entry) {
    corundum::detail::warn_log("[engine] WARN: chunk ({}, {}) failed to load: {}", coord->col, coord->row,
                               entry.error());
    area.chunks.mark_failed(*coord);
    return false;
  }
  corundum::detail::info_log("[engine] Loaded chunk ({}, {})", coord->col, coord->row);
  adopt_area_textures(renderer, area_texture_ids, entry->tileset_texture_ids);
  area.chunks.add_active(std::move(*entry));
  return true;
}

struct SpawnPlacement {
  world::tilemap::ChunkCoord center{};

  float tile_col{};

  float tile_row{};
};

/** Default spawn is the manifest geometric centre. A supplied spawn (e.g. an interior
 *  exit portal back into the overworld) overrides it and re-centres the streaming window
 *  on that tile's chunk. Each coordinate independently falls back to the centre so a
 *  half-specified params (only one of spawn_col/spawn_row) is not silently ignored.
 */
SpawnPlacement spawn_placement(const world::tilemap::WorldManifest &manifest, const WorldLoadParams &params) {
  const int chunk_size = manifest.chunk_size;
  const int center_col = manifest.chunks_wide * chunk_size / 2;
  const int center_row = manifest.chunks_tall * chunk_size / 2;
  const float tile_col = params.spawn_col.value_or(static_cast<float>(center_col));
  const float tile_row = params.spawn_row.value_or(static_cast<float>(center_row));
  return {
      .center = {.col = static_cast<int>(tile_col) / chunk_size, .row = static_cast<int>(tile_row) / chunk_size},
      .tile_col = tile_col,
      .tile_row = tile_row,
  };
}

/** Load the manifest's `preload_tilesets` and their textures, so a chunk that streams in later
 *  finds them resident. Decoding one large texture takes longer than a frame. A tileset that
 *  fails to load is logged and skipped here; a chunk that uses it reports the failure again.
 */
void preload_tilesets(platform::Renderer &renderer, std::vector<platform::TextureId> &area_texture_ids,
                      WorldArea &area) {
  std::vector<platform::TextureId> ids;
  ids.reserve(area.manifest.preload_tilesets.size());
  for (const std::string &source : area.manifest.preload_tilesets) {
    const auto tileset = area.chunk_loader.load_tileset(source);
    if (!tileset) {
      corundum::detail::warn_log("[engine] WARN: preload_tilesets: {}", tileset.error());
      continue;
    }
    ids.push_back(load_tileset_texture(renderer, tileset->path));
  }
  adopt_area_textures(renderer, area_texture_ids, ids);
}

/** Load every chunk in the initial streaming window. Failed chunks are logged and marked
 *  failed so they are never retried.
 */
void load_initial_chunks(platform::Renderer &renderer, std::vector<platform::TextureId> &area_texture_ids,
                         WorldArea &area, const core::GameConfig &config) {
  using namespace world::tilemap;
  for (const ChunkCoord c : active_chunk_coords(area.chunks.last_center(), ChunkWindow::k_radius, area.manifest)) {
    auto entry = load_chunk_entry(renderer, area, c, config);
    if (!entry) {
      corundum::detail::warn_log("[engine] WARN: chunk ({}, {}) skipped: {}", c.col, c.row, entry.error());
      area.chunks.mark_failed(c);
      continue;
    }
    adopt_area_textures(renderer, area_texture_ids, entry->tileset_texture_ids);
    area.chunks.add_active(std::move(*entry));
  }
}

/** Drop whatever the failed load had adopted and leave no area, so nothing can draw or simulate
 *  against a half-built one.
 *  @pre Called between frames at an area boundary, as load_map()/load_world() are: it purges
 *       textures, which Renderer::purge_unused_textures() forbids between begin_frame() and end_frame().
 */
std::unexpected<std::string> fail_area_load(platform::Renderer &renderer, RenderState &state, std::string error) {
  release_area_textures(renderer, state.area_texture_ids);
  state.area = std::monostate{};
  renderer.purge_unused_textures();
  return std::unexpected(std::move(error));
}

WorldLoadInfo make_world_load_info(const WorldArea &area, const core::GameConfig &config, const SpawnPlacement &spawn) {
  const core::math::TilePos spawn_tile{.col = spawn.tile_col, .row = spawn.tile_row};
  corundum::detail::info_log("[engine] World ready — spawn at tile ({:.0f}, {:.0f})", spawn_tile.col, spawn_tile.row);
  return {.projection = isometric_params(area, config), .spawn_tile = spawn_tile};
}

} // namespace

void unload_world(platform::Renderer &renderer, RenderState &state) {
  release_area_textures(renderer, state.area_texture_ids);
  state.area = std::monostate{};
  state.draw_list.clear();
  state.draw_order.clear();
  renderer.purge_unused_textures();
}

std::expected<void, std::string> load_map(const core::ContentSource &content, platform::Renderer &renderer,
                                          RenderState &state, const std::string &tilemap_path,
                                          const core::GameConfig &config) {
  release_area_textures(renderer, state.area_texture_ids);
  auto &area = state.area.emplace<SingleMapArea>();

  world::tilemap::TilemapLoader loader{content};
  auto assets = load_tilemap_assets(loader, renderer, tilemap_path);
  if (!assets)
    return fail_area_load(renderer, state, std::move(assets).error());
  adopt_area_textures(renderer, state.area_texture_ids, assets->tileset_texture_ids);

  const std::string stem = std::filesystem::path(tilemap_path).stem().string();
  const auto portals_file = std::format("{}/{}.json", config.paths.portals_dir, stem);
  auto portals = world::load_portals(content, portals_file);
  if (!portals)
    return fail_area_load(renderer, state, portals.error());
  if (!content.contains(portals_file))
    corundum::detail::info_log("[engine] 0 portals (no portals file at '{}')", portals_file);
  else
    corundum::detail::info_log("[engine] Loaded {} portals from '{}'", portals->size(), portals_file);

  area.walkability = world::tilemap::build_walkability_graph(assets->tilemap, static_cast<int>(config.max_step_height));
  area.map = {
      .tilemap = std::move(assets->tilemap),
      .tileset_texture_ids = std::move(assets->tileset_texture_ids),
      .above_z = std::move(assets->above_z),
      .layer_caches = std::move(assets->layer_caches),
      .portals = std::move(*portals),
  };

  // Upper bound is known at load time (map dims + entity cap), so this is the only
  // reserve draw_list ever needs — steady-state rendering never reallocates it.
  state.draw_list.reserve((static_cast<std::size_t>(area.map.tilemap.width) * area.map.tilemap.height) +
                          entities::k_max_entities);
  renderer.purge_unused_textures();
  return {};
}

std::expected<WorldLoadInfo, std::string> load_world(const core::ContentSource &content, platform::Renderer &renderer,
                                                     RenderState &state, const core::GameConfig &config,
                                                     const WorldLoadParams &params) {
  release_area_textures(renderer, state.area_texture_ids);
  auto &area = state.area.emplace<WorldArea>(WorldArea{.chunk_loader = world::tilemap::TilemapLoader{content}});

  auto manifest = world::tilemap::load_world_manifest(content, config.paths.world_manifest_path);
  if (!manifest)
    return fail_area_load(renderer, state, manifest.error());
  area.manifest = std::move(*manifest);
  corundum::detail::info_log("[engine] World manifest: {}×{} chunks of {}×{} tiles", area.manifest.chunks_wide,
                             area.manifest.chunks_tall, area.manifest.chunk_size, area.manifest.chunk_size);

  // Chunk streaming keeps a fixed ChunkWindow::k_side × k_side window, so this bound holds
  // for the life of the world regardless of which chunks are currently active.
  state.draw_list.reserve((ChunkWindow::k_max_active_chunks * static_cast<std::size_t>(area.manifest.chunk_size) *
                           area.manifest.chunk_size) +
                          entities::k_max_entities);

  const SpawnPlacement spawn = spawn_placement(area.manifest, params);
  area.chunks.set_last_center(spawn.center);
  preload_tilesets(renderer, state.area_texture_ids, area);
  load_initial_chunks(renderer, state.area_texture_ids, area, config);
  if (area.chunks.active_empty())
    return fail_area_load(renderer, state,
                          std::format("world '{}' loaded no chunks", config.paths.world_manifest_path));
  rebuild_world_aggregates(area, static_cast<int>(config.max_step_height));

  const WorldLoadInfo info = make_world_load_info(area, config, spawn);
  renderer.purge_unused_textures();
  return info;
}

void stream_world_chunks(platform::Renderer &renderer, RenderState &state, const core::GameConfig &config,
                         const world::Scene &scene) {
  auto *world_area = std::get_if<WorldArea>(&state.area);
  if (world_area == nullptr || world_area->chunks.active_empty())
    return;
  const bool pruned = sync_active_chunks(*world_area, config, scene);
  const bool loaded = load_one_pending_chunk(renderer, state.area_texture_ids, *world_area, config);
  if (pruned || loaded)
    rebuild_world_aggregates(*world_area, static_cast<int>(config.max_step_height));
}

} // namespace corundum::render
