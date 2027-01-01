// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <doctest/doctest.h>

#include "memory_content_source.hpp"
#include "temp_dir.hpp"

#include <corundum/world/tilemap/world_manifest.hpp>

#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

using corundum::test::disk;

namespace fs = std::filesystem;

namespace {

void write_file(const fs::path &p, std::string_view content) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p);
  f << content;
}

corundum::test::TempDir temp_dir(std::string_view tag) {
  return corundum::test::TempDir{"crpg_test_manifest_", tag};
}

/** 16×8 grid, 128 tiles per chunk */
constexpr std::string_view k_manifest_json = R"({
    "chunk_size": 128,
    "chunks_wide": 16,
    "chunks_tall": 8,
    "scale_factor": 1.0,
    "chunks": []
  })";

} // namespace

TEST_CASE("load_world_manifest parses valid JSON") {
  const auto dir = temp_dir("load");
  const auto path = dir / "manifest.json";
  write_file(path, k_manifest_json);

  auto manifest_result = corundum::world::tilemap::load_world_manifest(disk(), path);
  REQUIRE(manifest_result.has_value());
  const auto &m = *manifest_result;
  CHECK(m.chunk_size == 128);
  CHECK(m.chunks_wide == 16);
  CHECK(m.chunks_tall == 8);
  CHECK(m.base_dir == dir.path());
}

TEST_CASE("load_world_manifest returns error on missing file") {
  auto result = corundum::world::tilemap::load_world_manifest(disk(), "/nonexistent/path/manifest.json");
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), "manifest: cannot open: /nonexistent/path/manifest.json");
}

TEST_CASE("load_world_manifest returns error on missing field") {
  const auto dir = temp_dir("missing");
  const auto path = dir / "manifest.json";
  write_file(path, R"({"chunk_size": 128, "chunks_wide": 16})"); // missing chunks_tall
  auto result = corundum::world::tilemap::load_world_manifest(disk(), path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::format("Manifest '{}' missing 'chunks_tall'", path.string()));
}

TEST_CASE("load_world_manifest: preload_tilesets keeps the listed paths in order") {
  corundum::test::MemoryContentSource content;
  content.add("world/manifest.json", R"({"chunk_size": 2, "chunks_wide": 3, "chunks_tall": 1,
                                         "preload_tilesets": ["sheets/wall.json", "sheets/door.json"]})");

  const auto manifest = corundum::world::tilemap::load_world_manifest(content, "world/manifest.json");

  REQUIRE_MESSAGE(manifest.has_value(), manifest.error());
  CHECK_EQ(manifest->preload_tilesets, std::vector<std::string>{"sheets/wall.json", "sheets/door.json"});
}

TEST_CASE("load_world_manifest: preload_tilesets is empty when the manifest leaves it out") {
  corundum::test::MemoryContentSource content;
  content.add("world/manifest.json", R"({"chunk_size": 2, "chunks_wide": 3, "chunks_tall": 1})");

  const auto manifest = corundum::world::tilemap::load_world_manifest(content, "world/manifest.json");

  REQUIRE_MESSAGE(manifest.has_value(), manifest.error());
  CHECK(manifest->preload_tilesets.empty());
}

TEST_CASE("load_world_manifest: preload_tilesets must be a list of strings") {
  for (const std::string_view invalid : {R"("sheets/wall.json")", R"(["sheets/wall.json", 7])"}) {
    INFO(invalid);
    corundum::test::MemoryContentSource content;
    content.add(
        "world/manifest.json",
        std::format(R"({{"chunk_size": 2, "chunks_wide": 3, "chunks_tall": 1, "preload_tilesets": {}}})", invalid));

    const auto manifest = corundum::world::tilemap::load_world_manifest(content, "world/manifest.json");

    REQUIRE_FALSE(manifest.has_value());
    CHECK_EQ(manifest.error(), "Manifest 'world/manifest.json' field 'preload_tilesets' must be a list of strings");
  }
}

TEST_CASE("WorldManifest::chunk_path") {
  const auto dir = temp_dir("chunk_path");
  const auto path = dir / "manifest.json";
  write_file(path, k_manifest_json);
  auto manifest_result = corundum::world::tilemap::load_world_manifest(disk(), path);
  REQUIRE(manifest_result.has_value());
  const auto &m = *manifest_result;

  CHECK(m.chunk_path({0, 0}) == dir / "chunk_0_0.json");
  CHECK(m.chunk_path({3, 5}) == dir / "chunk_3_5.json");
  CHECK(m.chunk_path({15, 7}) == dir / "chunk_15_7.json");
}

TEST_CASE("WorldManifest::in_bounds") {
  const auto dir = temp_dir("in_bounds");
  write_file(dir / "manifest.json", k_manifest_json);
  auto manifest_result = corundum::world::tilemap::load_world_manifest(disk(), dir / "manifest.json");
  REQUIRE(manifest_result.has_value());
  const auto &m = *manifest_result;

  CHECK(m.in_bounds({0, 0}));
  CHECK(m.in_bounds({15, 7}));
  CHECK(m.in_bounds({8, 4}));
  CHECK_FALSE(m.in_bounds({-1, 0}));
  CHECK_FALSE(m.in_bounds({0, -1}));
  CHECK_FALSE(m.in_bounds({16, 0}));
  CHECK_FALSE(m.in_bounds({0, 8}));
}

TEST_CASE("chunk_at_cart - origin maps to (0,0)") {
  using namespace corundum::world::tilemap;
  const auto dir = temp_dir("chunk_at_cart");
  write_file(dir / "manifest.json", k_manifest_json);
  auto manifest_result = load_world_manifest(disk(), dir / "manifest.json");
  REQUIRE(manifest_result.has_value());
  const auto &m = *manifest_result;

  // 128 tiles × 16 px × 2.0 scale = 4096 px per chunk
  // Position (0,0) → chunk (0,0)
  CHECK(chunk_at_cart(0.f, 0.f, m, 16, 2.f) == ChunkCoord{0, 0});
}

TEST_CASE("chunk_at_cart - center of world") {
  using namespace corundum::world::tilemap;
  const auto dir = temp_dir("chunk_at_cart_center");
  write_file(dir / "manifest.json", k_manifest_json);
  auto manifest_result = load_world_manifest(disk(), dir / "manifest.json");
  REQUIRE(manifest_result.has_value());
  const auto &m = *manifest_result;

  // Center = (8 * 4096, 4 * 4096) = (32768, 16384)
  // That's the origin of chunk (8,4)
  CHECK(chunk_at_cart(32768.f, 16384.f, m, 16, 2.f) == ChunkCoord{8, 4});
}

TEST_CASE("chunk_at_cart - clamped at world edge") {
  using namespace corundum::world::tilemap;
  const auto dir = temp_dir("chunk_at_cart_clamp");
  write_file(dir / "manifest.json", k_manifest_json);
  auto manifest_result = load_world_manifest(disk(), dir / "manifest.json");
  REQUIRE(manifest_result.has_value());
  const auto &m = *manifest_result;

  // Past the right/bottom edge → clamped to last chunk (15,7)
  CHECK(chunk_at_cart(999999.f, 999999.f, m, 16, 2.f) == ChunkCoord{15, 7});
  // Negative → clamped to (0,0)
  CHECK(chunk_at_cart(-1.f, -1.f, m, 16, 2.f) == ChunkCoord{0, 0});
}

TEST_CASE("world_bounds_iso for 16x8 manifest") {
  using namespace corundum::world::tilemap;
  const auto dir = temp_dir("world_bounds");
  write_file(dir / "manifest.json", k_manifest_json);
  auto manifest_result = load_world_manifest(disk(), dir / "manifest.json");
  REQUIRE(manifest_result.has_value());
  const auto &m = *manifest_result;

  // 16*128 + 8*128 = 3072 tiles total; (3072 - 1) * half_tw * 2
  // half_tw = 16 * 2.f * 0.5f = 16; half_th is half of that (classic 2:1 diamond ratio).
  const float half_tw = 16.f * 2.f * 0.5f;
  const float half_th = half_tw * 0.5f;
  auto [w, h] = world_bounds_iso(m, half_tw, half_th);
  // (tiles_wide + tiles_tall - 1) * half_tw * 2 = (2048 + 1024 - 1) * 16 * 2 = 3071 * 32
  const float steps = static_cast<float>((16 * 128) + (8 * 128) - 1);
  CHECK(w == doctest::Approx(steps * half_tw * 2.f));
  CHECK(h == doctest::Approx(steps * half_th * 2.f));
  CHECK(w == doctest::Approx(h * 2.f)); // half_th = half_tw / 2, so height is half of width
}

TEST_CASE("active_chunk_coords - center of world, radius=1") {
  using namespace corundum::world::tilemap;
  const auto dir = temp_dir("active_center");
  write_file(dir / "manifest.json", k_manifest_json);
  auto manifest_result = load_world_manifest(disk(), dir / "manifest.json");
  REQUIRE(manifest_result.has_value());
  const auto &m = *manifest_result;

  const auto coords = active_chunk_coords({.col = 8, .row = 4}, 1, m);
  CHECK(coords.size() == 9);
}

TEST_CASE("active_chunk_coords - top-left corner, radius=1 clamped") {
  using namespace corundum::world::tilemap;
  const auto dir = temp_dir("active_corner");
  write_file(dir / "manifest.json", k_manifest_json);
  auto manifest_result = load_world_manifest(disk(), dir / "manifest.json");
  REQUIRE(manifest_result.has_value());
  const auto &m = *manifest_result;

  const auto coords = active_chunk_coords({.col = 0, .row = 0}, 1, m);
  CHECK(coords.size() == 4); // only bottom-right quadrant of 3×3 is in bounds
}

TEST_CASE("active_chunk_coords - bottom-right corner clamped") {
  using namespace corundum::world::tilemap;
  const auto dir = temp_dir("active_br");
  write_file(dir / "manifest.json", k_manifest_json);
  auto manifest_result = load_world_manifest(disk(), dir / "manifest.json");
  REQUIRE(manifest_result.has_value());
  const auto &m = *manifest_result;

  const auto coords = active_chunk_coords({.col = 15, .row = 7}, 1, m);
  CHECK(coords.size() == 4);
}
