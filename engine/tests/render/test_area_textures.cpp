// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <corundum/core/game_config.hpp>
#include <corundum/core/math/vec.hpp>
#include <corundum/platform/renderer.hpp>
#include <corundum/platform/resource_ids.hpp>
#include <corundum/platform/texture_ref_counts.hpp>
#include <corundum/render/area.hpp>
#include <corundum/render/render_state.hpp>
#include <corundum/world/scene.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "memory_content_source.hpp"
#include "render_state_fixtures.hpp"
#include "world_transition_fixtures.hpp"

using corundum::test::disk;

namespace {

using corundum::core::GameConfig;
using corundum::platform::DrawLine;
using corundum::platform::DrawRect;
using corundum::platform::DrawSprite;
using corundum::platform::DrawText;
using corundum::platform::RendererStats;
using corundum::render::RenderMode;
using corundum::render::RenderState;

/** Renderer that hands out a distinct id per path and tracks references like SokolRenderer. */
class CountingRenderer final : public corundum::platform::Renderer {
public:
  corundum::platform::TextureRefCounts refs;
  std::vector<corundum::platform::TextureId> purged;

  /** The path load_texture() refuses. */
  std::optional<std::string> unloadable_path{};

  [[nodiscard]] corundum::platform::TextureId last_issued_id() const {
    return corundum::platform::TextureId{next_id_ - 1};
  }

  /** References held on the texture at `path`; 0 when it isn't loaded. */
  [[nodiscard]] std::uint32_t reference_count(const std::string &path) const {
    const auto found = ids_.find(path);
    return found == ids_.end() ? 0 : refs.count(std::to_underlying(found->second));
  }

  std::expected<corundum::platform::TextureId, std::string> load_texture(std::string_view path) override {
    if (unloadable_path && path == *unloadable_path)
      return std::unexpected(std::string{"no such file"});
    auto [it, inserted] = ids_.try_emplace(std::string{path});
    if (inserted)
      it->second = corundum::platform::TextureId{next_id_++};
    refs.acquire(std::to_underlying(it->second));
    return it->second;
  }

  [[nodiscard]] corundum::core::math::Vec2 texture_size(corundum::platform::TextureId /*texture_id*/) const override {
    return {};
  }

  void release_texture(corundum::platform::TextureId texture_id) override {
    refs.release(std::to_underlying(texture_id));
  }

  void purge_unused_textures() override {
    for (const uint32_t id : refs.take_unreferenced()) {
      purged.push_back(corundum::platform::TextureId{id});
      std::erase_if(ids_, [id](const auto &entry) { return std::to_underlying(entry.second) == id; });
    }
  }

  std::expected<corundum::platform::FontId, std::string> load_font(std::string_view /*path*/) override {
    return corundum::platform::FontId{1};
  }

  void set_world_view(corundum::core::math::Vec2 /*top_left*/, corundum::core::math::Vec2 /*viewport_size*/,
                      float /*zoom*/) override {}

  void reset_screen_view() override {}

  [[nodiscard]] bool begin_frame(corundum::core::math::Colour /*clear_colour*/) override { return true; }

  void end_frame() override {}

  void draw(const DrawSprite & /*cmd*/) override {}

  void draw(const DrawText & /*cmd*/) override {}

  void draw(const DrawRect & /*cmd*/) override {}

  void draw(const DrawLine & /*cmd*/) override {}

  [[nodiscard]] float measure_text(corundum::platform::FontId /*font_id*/, std::string_view /*text*/,
                                   uint32_t /*char_size*/) const override {
    return 0.f;
  }

  [[nodiscard]] RendererStats stats() const override { return {}; }

private:
  std::unordered_map<std::string, corundum::platform::TextureId> ids_;

  /** Raw counter, so issuing an id never converts types. */
  std::uint32_t next_id_{1};
};

GameConfig fixture_config() {
  return corundum::test::make_world_config(CORUNDUM_LIFECYCLE_TEST_FIXTURES_DIR);
}

/** Sorted copy, so set-equality checks read clearly and failures show both orderings. */
std::vector<corundum::platform::TextureId> sorted(std::vector<corundum::platform::TextureId> ids) {
  std::ranges::sort(ids);
  return ids;
}

/** Fill `content` with a row of three 2x2-tile chunks. Chunks 0 and 1 use the ground tileset; chunk 2, outside the
 *  window of a player in chunk 0, uses the door tileset.
 *  @param preload_tilesets The manifest's list, as JSON.
 */
void add_door_world(corundum::test::MemoryContentSource &content, std::string_view preload_tilesets) {
  content.add("world/manifest.json",
              std::format(R"({{"chunk_size": 2, "chunks_wide": 3, "chunks_tall": 1, "preload_tilesets": {}}})",
                          preload_tilesets));
  for (const std::string_view sheet : {"ground", "door"})
    content.add(std::format("{}.json", sheet),
                std::format(R"({{"schema_version": 2, "path": "{0}.png", "width": 16, "height": 16,
                                 "sprites": [{{"name": "{0}", "x": 0, "y": 0, "w": 16, "h": 16}}]}})",
                            sheet));
  const auto add_chunk = [&content](int col, std::string_view sheet) {
    content.add(std::format("world/chunk_{}_0.json", col),
                std::format(R"({{"id": "chunk_{}_0", "iso_diamond_w": 32, "iso_diamond_h": 16, "width": 2, "height": 2,
                                 "layers": [{{"name": "ground", "tiles": ["0,0", "0,0"]}}],
                                 "tilesets": [{{"first_gid": 0, "source": "{}.json"}}]}})",
                            col, sheet));
  };
  add_chunk(0, "ground");
  add_chunk(1, "ground");
  add_chunk(2, "door");
}

GameConfig door_world_config() {
  GameConfig config{};
  config.paths.world_manifest_path = "world/manifest.json";
  config.paths.portals_dir = "portals";
  return config;
}

/** Spawn in chunk 0, whose window holds chunks 0 and 1. */
constexpr corundum::render::WorldLoadParams k_spawn_in_first_chunk{.spawn_col = 1.f, .spawn_row = 1.f};

/** Put the player in chunk 1, so the window takes in chunk 2, and stream one chunk. */
void stream_last_chunk(const GameConfig &config, CountingRenderer &renderer, RenderState &state) {
  const auto scene = std::make_unique<corundum::world::Scene>();
  scene->world.transforms.insert(scene->player, 3.f, 1.f, 0.f, 0.f);
  corundum::render::stream_world_chunks(renderer, state, config, *scene);
}

} // namespace

TEST_CASE("area textures: a loaded world holds one reference per distinct tileset texture") {
  CountingRenderer renderer;
  RenderState state;
  REQUIRE(corundum::render::load_world(disk(), renderer, state, fixture_config(), {}).has_value());

  REQUIRE_FALSE(state.area_texture_ids.empty());
  for (const corundum::platform::TextureId id : state.area_texture_ids) {
    INFO(std::to_underlying(id));
    CHECK_EQ(renderer.refs.count(std::to_underlying(id)), 1u);
  }
}

TEST_CASE("area textures: unload_world releases and purges every area texture") {
  CountingRenderer renderer;
  RenderState state;
  REQUIRE(corundum::render::load_world(disk(), renderer, state, fixture_config(), {}).has_value());
  const std::vector<corundum::platform::TextureId> loaded = state.area_texture_ids;

  corundum::render::unload_world(renderer, state);

  CHECK_EQ(sorted(renderer.purged), sorted(loaded));
  CHECK(state.area_texture_ids.empty());
  CHECK(corundum::render::mode(state) == RenderMode::None);
}

TEST_CASE("area textures: reloading the same world keeps its textures resident") {
  CountingRenderer renderer;
  RenderState state;
  REQUIRE(corundum::render::load_world(disk(), renderer, state, fixture_config(), {}).has_value());
  REQUIRE(corundum::render::load_world(disk(), renderer, state, fixture_config(), {}).has_value());

  CHECK(renderer.purged.empty());
  for (const corundum::platform::TextureId id : state.area_texture_ids) {
    INFO(std::to_underlying(id));
    CHECK_EQ(renderer.refs.count(std::to_underlying(id)), 1u);
  }
}

// Characterization: recorded before extracting load_tileset_texture.
TEST_CASE("area textures: a tileset texture that fails to load leaves the world loaded and holds no reference") {
  CountingRenderer renderer;
  renderer.unloadable_path = "test_tileset.png";
  RenderState state;

  REQUIRE(corundum::render::load_world(disk(), renderer, state, fixture_config(), {}).has_value());

  const auto &chunk = corundum::test::world_area_of(state).chunks.active_at(0);
  REQUIRE_EQ(chunk.tilemap.tilesets[0].info.path, "test_tileset.png");
  CHECK(chunk.tileset_texture_ids == std::vector{corundum::platform::TextureId::Invalid});
  CHECK(state.area_texture_ids.empty());
}

TEST_CASE("area textures: a texture also held outside the area survives unload_world") {
  CountingRenderer renderer;
  RenderState state;
  REQUIRE(corundum::render::load_world(disk(), renderer, state, fixture_config(), {}).has_value());
  const std::string path = corundum::test::world_area_of(state).chunks.active_at(0).tilemap.tilesets[0].info.path;
  const auto id = renderer.load_texture(path);
  REQUIRE(id.has_value());

  corundum::render::unload_world(renderer, state);

  CHECK(std::ranges::find(renderer.purged, *id) == renderer.purged.end());
  CHECK_EQ(renderer.refs.count(std::to_underlying(*id)), 1u);
}

TEST_CASE("area textures: a process-lifetime texture loaded before the area survives unload_world") {
  CountingRenderer renderer;
  const auto process_id = renderer.load_texture("ui/border.png");
  REQUIRE(process_id.has_value());
  RenderState state;
  REQUIRE(corundum::render::load_world(disk(), renderer, state, fixture_config(), {}).has_value());

  corundum::render::unload_world(renderer, state);

  CHECK(std::ranges::find(renderer.purged, *process_id) == renderer.purged.end());
  CHECK_EQ(renderer.refs.count(std::to_underlying(*process_id)), 1u);
}

TEST_CASE("area textures: a failed load_map after a world leaves no area and releases the world's textures") {
  const std::filesystem::path fixtures{CORUNDUM_LIFECYCLE_TEST_FIXTURES_DIR};
  const GameConfig config = fixture_config();
  CountingRenderer renderer;
  RenderState state;
  REQUIRE(corundum::render::load_world(disk(), renderer, state, config, {}).has_value());
  const std::vector<corundum::platform::TextureId> world_textures = state.area_texture_ids;
  REQUIRE_FALSE(world_textures.empty());

  const auto missing_map_path = fixtures / "tilemaps/missing.json";
  const auto result = corundum::render::load_map(disk(), renderer, state, missing_map_path.string(), config);

  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::format("tilemap: cannot open: {}", missing_map_path.string()));
  CHECK(corundum::render::mode(state) == RenderMode::None);
  CHECK(state.area_texture_ids.empty());
  for (const corundum::platform::TextureId id : world_textures) {
    INFO(std::to_underlying(id));
    CHECK_EQ(renderer.refs.count(std::to_underlying(id)), 0u);
    CHECK(std::ranges::find(renderer.purged, id) != renderer.purged.end());
  }
}

TEST_CASE("area textures: a failed load_world after a single map leaves no area and releases the map's textures") {
  const std::filesystem::path fixtures{CORUNDUM_LIFECYCLE_TEST_FIXTURES_DIR};
  const GameConfig config = fixture_config();
  CountingRenderer renderer;
  RenderState state;
  REQUIRE(
      corundum::render::load_map(disk(), renderer, state, (fixtures / "tilemaps/lifecycle_test.json").string(), config)
          .has_value());
  const std::vector<corundum::platform::TextureId> map_textures = state.area_texture_ids;
  REQUIRE_FALSE(map_textures.empty());

  GameConfig broken_cfg = config;
  broken_cfg.paths.world_manifest_path = (fixtures / "worlds/missing/manifest.json").string();
  const auto result = corundum::render::load_world(disk(), renderer, state, broken_cfg, {});

  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::format("manifest: cannot open: {}",
                                       std::filesystem::path(broken_cfg.paths.world_manifest_path).string()));
  CHECK(corundum::render::mode(state) == RenderMode::None);
  CHECK(state.area_texture_ids.empty());
  for (const corundum::platform::TextureId id : map_textures) {
    INFO(std::to_underlying(id));
    CHECK_EQ(renderer.refs.count(std::to_underlying(id)), 0u);
    CHECK(std::ranges::find(renderer.purged, id) != renderer.purged.end());
  }
}

TEST_CASE("load_world: a listed tileset loads even when no starting chunk uses it") {
  corundum::test::MemoryContentSource content;
  add_door_world(content, R"(["door.json"])");
  CountingRenderer renderer;
  RenderState state;

  const auto loaded =
      corundum::render::load_world(content, renderer, state, door_world_config(), k_spawn_in_first_chunk);

  REQUIRE_MESSAGE(loaded.has_value(), loaded.error());
  CHECK_FALSE(corundum::test::world_area_of(state).chunks.is_active({.col = 2, .row = 0}));
  CHECK_EQ(renderer.reference_count("door.png"), 1u);
}

TEST_CASE("load_world: a tileset left off the list waits for the chunk that uses it") {
  corundum::test::MemoryContentSource content;
  add_door_world(content, "[]");
  const GameConfig config = door_world_config();
  CountingRenderer renderer;
  RenderState state;
  REQUIRE(corundum::render::load_world(content, renderer, state, config, k_spawn_in_first_chunk).has_value());
  REQUIRE_EQ(renderer.reference_count("door.png"), 0u);

  stream_last_chunk(config, renderer, state);

  CHECK_EQ(renderer.reference_count("door.png"), 1u);
}

TEST_CASE("stream_world_chunks: a chunk whose tileset was preloaded loads no texture") {
  corundum::test::MemoryContentSource content;
  add_door_world(content, R"(["door.json"])");
  const GameConfig config = door_world_config();
  CountingRenderer renderer;
  RenderState state;
  REQUIRE(corundum::render::load_world(content, renderer, state, config, k_spawn_in_first_chunk).has_value());
  const corundum::platform::TextureId last_loaded = renderer.last_issued_id();

  stream_last_chunk(config, renderer, state);

  CHECK(corundum::test::world_area_of(state).chunks.is_active({.col = 2, .row = 0}));
  CHECK_EQ(renderer.last_issued_id(), last_loaded);
  CHECK_EQ(renderer.reference_count("door.png"), 1u);
}

TEST_CASE("load_world: a listed tileset that a starting chunk also uses holds one reference") {
  corundum::test::MemoryContentSource content;
  add_door_world(content, R"(["ground.json"])");
  CountingRenderer renderer;
  RenderState state;

  REQUIRE(
      corundum::render::load_world(content, renderer, state, door_world_config(), k_spawn_in_first_chunk).has_value());

  CHECK_EQ(renderer.reference_count("ground.png"), 1u);
}

TEST_CASE("unload_world: a listed tileset that no chunk used is released and purged") {
  corundum::test::MemoryContentSource content;
  add_door_world(content, R"(["door.json"])");
  CountingRenderer renderer;
  RenderState state;
  REQUIRE(
      corundum::render::load_world(content, renderer, state, door_world_config(), k_spawn_in_first_chunk).has_value());
  REQUIRE_EQ(renderer.reference_count("door.png"), 1u);

  corundum::render::unload_world(renderer, state);

  CHECK_EQ(renderer.reference_count("door.png"), 0u);
  CHECK_EQ(renderer.purged.size(), 2); // ground.png and door.png
}

TEST_CASE("load_world: a listed tileset that is missing is skipped and the rest still load") {
  corundum::test::MemoryContentSource content;
  add_door_world(content, R"(["no-such-sheet.json", "door.json"])");
  CountingRenderer renderer;
  RenderState state;

  const auto loaded =
      corundum::render::load_world(content, renderer, state, door_world_config(), k_spawn_in_first_chunk);

  REQUIRE_MESSAGE(loaded.has_value(), loaded.error());
  CHECK_EQ(corundum::test::world_area_of(state).chunks.active_size(), 2);
  CHECK_EQ(renderer.reference_count("door.png"), 1u);
}

TEST_CASE("load_world: a chunk whose portals file is malformed is marked failed and holds no texture references") {
  const std::filesystem::path fixtures{CORUNDUM_LIFECYCLE_TEST_FIXTURES_DIR};
  CountingRenderer renderer;
  RenderState state;
  GameConfig config = fixture_config();
  config.paths.portals_dir = (fixtures / "portals_malformed").string();
  REQUIRE(corundum::render::load_world(disk(), renderer, state, config, {}).has_value());

  const auto &world_area = corundum::test::world_area_of(state);
  CHECK_FALSE(world_area.chunks.is_active({.col = 1, .row = 0}));
  CHECK(world_area.chunks.is_active({.col = 0, .row = 0}));
  CHECK(world_area.chunks.has({.col = 1, .row = 0}));

  const std::uint32_t last_id = std::to_underlying(renderer.last_issued_id());
  for (std::uint32_t raw_id = 1; raw_id <= last_id; ++raw_id) {
    INFO(raw_id);
    const auto area_uses = std::ranges::count(state.area_texture_ids, corundum::platform::TextureId{raw_id});
    CHECK_EQ(renderer.refs.count(raw_id), static_cast<std::uint32_t>(area_uses));
  }
}
