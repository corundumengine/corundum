// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <doctest/doctest.h>

#include "memory_content_source.hpp"
#include "temp_dir.hpp"
#include <nlohmann/json_fwd.hpp>

#include <corundum/world/tilemap/loader.hpp>
#include <corundum/world/tilemap/serialize.hpp>
#include <corundum/world/tilemap/tilemap.hpp>

#include <filesystem>
#include <format>
#include <fstream>
#include <nlohmann/json.hpp>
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
  return corundum::test::TempDir{"crpg_test_tilemap_", tag};
}

/** Builds a spritepacker atlas JSON (schema_version 2) with `count` sprites named "tile_0".."tile_
 *  {count-1}", each tile_w x tile_h, laid out in a single non-overlapping row — geometry doesn't
 *  need to be visually valid, just structurally valid for the loader. No trim, bottom-center pivot
 *  (spritepacker's default), matching what a real pack run would emit for untrimmed square tiles.
 */
std::string make_atlas_json(const std::string &path, int count, int tile_w, int tile_h) {
  std::string sprites;
  for (int i = 0; i < count; ++i) {
    if (i > 0)
      sprites += ',';
    sprites += std::format(R"({{"name":"tile_{}","x":{},"y":0,"w":{},"h":{},)"
                           R"("trim_x":0,"trim_y":0,"source_width":{},"source_height":{},)"
                           R"("pivot_x":0.5,"pivot_y":1.0}})",
                           i, i * tile_w, tile_w, tile_h, tile_w, tile_h);
  }
  return std::format(R"({{"schema_version":2,"path":"{}","width":{},"height":{},"sprites":[{}]}})", path,
                     count * tile_w, tile_h, sprites);
}

std::string tileset_a_json() {
  return make_atlas_json("game/assets/textures/tileset.png", 32, 16, 16);
}

std::string tileset_b_json() {
  return make_atlas_json("game/assets/textures/tileset2.png", 16, 16, 16);
}

/** Builds a minimal single-tileset 2×1 map using tileset A (32 tiles, GIDs 0–31).
 *  extra_tiles is the comma-separated row string for the single layer row.
 *
 *  Every map in this file embeds its tileset path with generic_string(): a native Windows path's
 *  backslashes are invalid JSON escapes, and the loader accepts forward slashes on every platform.
 */
fs::path make_single_tileset_map(const fs::path &dir, std::string_view extra_tiles = "0,0") {
  const auto ts_path = dir / "tileset_a.json";
  const auto map_path = dir / "map.json";
  write_file(ts_path, tileset_a_json());

  std::string content;
  content += R"({"id":"test","tilesets":[{"first_gid":0,"source":")";
  content += ts_path.generic_string();
  content += R"("}],"width":2,"height":1,"layers":[{"name":"ground","tiles":[")";
  content += std::string(extra_tiles);
  content += R"("]}]})";
  write_file(map_path, content);
  return map_path;
}

/** Builds a 2x1 single-tileset map with an explicit schema_version. */
fs::path make_schema_map(const fs::path &dir, int version) {
  const auto ts_path = dir / "tileset_a.json";
  const auto map_path = dir / "map.json";
  write_file(ts_path, tileset_a_json());

  std::string content;
  content += std::format(R"({{"id":"test","schema_version":{},"tilesets":[{{"first_gid":0,"source":")", version);
  content += ts_path.generic_string();
  content += R"("}],"width":2,"height":1,"layers":[{"name":"ground","tiles":["0,0"]}]})";
  write_file(map_path, content);
  return map_path;
}

/** Builds a 1×1 single-tileset map whose one layer, "g", carries `field_json` spliced in verbatim. */
fs::path make_layer_field_map(const fs::path &dir, std::string_view field_json) {
  const auto ts_path = dir / "tileset_a.json";
  const auto map_path = dir / "map.json";
  write_file(ts_path, tileset_a_json());

  std::string content;
  content += R"({"id":"t","tilesets":[{"first_gid":0,"source":")";
  content += ts_path.generic_string();
  content += R"("}],"width":1,"height":1,"layers":[{"name":"g","tiles":["0"],)";
  content += field_json;
  content += R"(}]})";
  write_file(map_path, content);
  return map_path;
}

} // namespace

TEST_CASE("find_tileset - k_empty_tile returns nullptr") {
  std::vector<corundum::world::tilemap::TilemapTileset> tilesets(1);
  tilesets[0].first_gid = 0;
  tilesets[0].info.tile_count = 32;
  CHECK(corundum::world::tilemap::find_tileset(tilesets, corundum::world::tilemap::k_empty_tile) == nullptr);
}

TEST_CASE("find_tileset - single tileset, valid GID") {
  std::vector<corundum::world::tilemap::TilemapTileset> tilesets(1);
  tilesets[0].first_gid = 0;
  tilesets[0].info.tile_count = 32;
  const auto *result = corundum::world::tilemap::find_tileset(tilesets, 5);
  REQUIRE(result != nullptr);
  CHECK(result->first_gid == 0);
}

TEST_CASE("find_tileset - two tilesets, GID routes correctly") {
  std::vector<corundum::world::tilemap::TilemapTileset> tilesets(2);
  tilesets[0].first_gid = 0;
  tilesets[0].info.tile_count = 32;
  tilesets[1].first_gid = 32;
  tilesets[1].info.tile_count = 16;

  CHECK(corundum::world::tilemap::find_tileset(tilesets, 0) == tilesets.data());
  CHECK(corundum::world::tilemap::find_tileset(tilesets, 31) == tilesets.data());
  CHECK(corundum::world::tilemap::find_tileset(tilesets, 32) == tilesets.data() + 1);
  CHECK(corundum::world::tilemap::find_tileset(tilesets, 47) == tilesets.data() + 1);
  CHECK(corundum::world::tilemap::find_tileset(tilesets, 48) == nullptr); // out of range
}

TEST_CASE("load_tilemap - single tileset map") {
  const auto dir = temp_dir("single");
  const auto map_path = make_single_tileset_map(dir.path());

  const auto tm_result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE(tm_result.has_value());
  const auto &m = *tm_result;
  CHECK(m.width == 2);
  CHECK(m.height == 1);
  REQUIRE(m.tilesets.size() == 1);
  CHECK(m.tilesets[0].first_gid == 0);
  CHECK(m.tilesets[0].info.tile_count == 32);
  REQUIRE(m.layers.size() == 1);
  CHECK(m.layers[0].name == "ground");
  CHECK(m.layers[0].tiles[0] == 0);
  CHECK(m.layers[0].tiles[1] == 0);
}

TEST_CASE("load_tilemap - two tilesets, correct first_gid and tile_count") {
  const auto dir = temp_dir("multi");
  const auto ts_a = dir / "ts_a.json";
  const auto ts_b = dir / "ts_b.json";
  write_file(ts_a, tileset_a_json()); // 8×4 = 32 tiles
  write_file(ts_b, tileset_b_json()); // 4×4 = 16 tiles

  std::string content;
  content += R"({"id":"multi","tilesets":[{"first_gid":0,"source":")";
  content += ts_a.generic_string();
  content += R"("},{"first_gid":32,"source":")";
  content += ts_b.generic_string();
  content += R"("}],"width":2,"height":1,"layers":[{"name":"base","tiles":["0,32"]}]})";
  const auto map_path = dir / "map.json";
  write_file(map_path, content);

  const auto tm_result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE(tm_result.has_value());
  const auto &m = *tm_result;
  REQUIRE(m.tilesets.size() == 2);
  CHECK(m.tilesets[0].first_gid == 0);
  CHECK(m.tilesets[0].info.tile_count == 32);
  CHECK(m.tilesets[1].first_gid == 32);
  CHECK(m.tilesets[1].info.tile_count == 16);
  CHECK(m.layers[0].tiles[0] == 0);
  CHECK(m.layers[0].tiles[1] == 32);
}

TEST_CASE("load_tilemap - tilesets are sorted by first_gid even if JSON is unordered") {
  const auto dir = temp_dir("sort");
  const auto ts_a = dir / "ts_a.json";
  const auto ts_b = dir / "ts_b.json";
  write_file(ts_a, tileset_a_json());
  write_file(ts_b, tileset_b_json());

  // Provide tilesets in reverse order in JSON
  std::string content;
  content += R"({"id":"sort","tilesets":[{"first_gid":32,"source":")";
  content += ts_b.generic_string();
  content += R"("},{"first_gid":0,"source":")";
  content += ts_a.generic_string();
  content += R"("}],"width":1,"height":1,"layers":[{"name":"base","tiles":["0"]}]})";
  const auto map_path = dir / "map.json";
  write_file(map_path, content);

  const auto tm_result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE(tm_result.has_value());
  const auto &m = *tm_result;
  REQUIRE(m.tilesets.size() == 2);
  CHECK(m.tilesets[0].first_gid == 0);
  CHECK(m.tilesets[1].first_gid == 32);
}

TEST_CASE("load_tilemap - k_empty_tile (65535) in dense layer is accepted") {
  const auto dir = temp_dir("empty_tile");
  const auto map_path = make_single_tileset_map(dir.path(), "0,65535");
  const auto tm_result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE(tm_result.has_value());
  const auto &m = *tm_result;
  CHECK(m.layers[0].tiles[1] == corundum::world::tilemap::k_empty_tile);
}

TEST_CASE("load_tilemap - old 'tileset' string key returns error") {
  const auto dir = temp_dir("old_format");
  const auto ts_path = dir / "ts.json";
  const auto map_path = dir / "map.json";
  write_file(ts_path, tileset_a_json());

  std::string content;
  content += R"({"id":"old","tileset":")";
  content += ts_path.generic_string();
  content += R"(","width":1,"height":1,"layers":[{"name":"g","tiles":["0"]}]})";
  write_file(map_path, content);

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::string{"Tilemap 'old' missing 'tilesets' array"});
}

TEST_CASE("load_tilemap - first_gid not starting at 0 returns error") {
  const auto dir = temp_dir("no_zero");
  const auto ts_path = dir / "ts.json";
  const auto map_path = dir / "map.json";
  write_file(ts_path, tileset_a_json());

  std::string content;
  content += R"({"id":"nozero","tilesets":[{"first_gid":10,"source":")";
  content += ts_path.generic_string();
  content += R"("}],"width":1,"height":1,"layers":[{"name":"g","tiles":["10"]}]})";
  write_file(map_path, content);

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::string{"Tilemap 'nozero' first tileset must have first_gid=0"});
}

TEST_CASE("load_tilemap - gap between tilesets returns error") {
  const auto dir = temp_dir("gap");
  const auto ts_a = dir / "ts_a.json";
  const auto ts_b = dir / "ts_b.json";
  write_file(ts_a, tileset_a_json()); // 32 tiles
  write_file(ts_b, tileset_b_json());

  // first_gid=33 leaves a one-tile gap after tileset A (which covers GIDs 0–31)
  std::string content;
  content += R"({"id":"gap","tilesets":[{"first_gid":0,"source":")";
  content += ts_a.generic_string();
  content += R"("},{"first_gid":33,"source":")";
  content += ts_b.generic_string();
  content += R"("}],"width":1,"height":1,"layers":[{"name":"g","tiles":["0"]}]})";
  const auto map_path = dir / "map.json";
  write_file(map_path, content);

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::string{"Tilemap 'gap' tilesets are not contiguous: gap or overlap between first_gid=0 "
                                       "(tile_count=32) and first_gid=33)"});
}

TEST_CASE("load_tilemap - duplicate first_gid returns error") {
  const auto dir = temp_dir("dup");
  const auto ts_a = dir / "ts_a.json";
  const auto ts_b = dir / "ts_b.json";
  write_file(ts_a, tileset_a_json());
  write_file(ts_b, tileset_b_json());

  std::string content;
  content += R"({"id":"dup","tilesets":[{"first_gid":0,"source":")";
  content += ts_a.generic_string();
  content += R"("},{"first_gid":0,"source":")";
  content += ts_b.generic_string();
  content += R"("}],"width":1,"height":1,"layers":[{"name":"g","tiles":["0"]}]})";
  const auto map_path = dir / "map.json";
  write_file(map_path, content);

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::string{"Tilemap 'dup' tilesets have duplicate first_gid=0"});
}

TEST_CASE("load_tilemap - GID in layer beyond tileset range returns error") {
  const auto dir = temp_dir("gid_range");
  // TILESET_A has 32 tiles (GIDs 0–31); GID 32 is out of range
  const auto map_path = make_single_tileset_map(dir.path(), "0,32");
  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::string{"Tilemap 'test' layer 'ground' row 0 col 1: GID=32 not covered by any tileset"});
}

TEST_CASE("load_tilemap - absent collisions key produces empty vector") {
  const auto dir = temp_dir("col_absent");
  const auto map_path = make_single_tileset_map(dir.path());
  const auto tm_result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE(tm_result.has_value());
  const auto &m = *tm_result;
  CHECK(m.collisions.size() == 0);
}

TEST_CASE("load_tilemap - collisions array loads correctly") {
  const auto dir = temp_dir("col_load");
  const auto ts_path = dir / "tileset_a.json";
  const auto map_path = dir / "map.json";
  write_file(ts_path, tileset_a_json());

  std::string content;
  content += R"({"id":"t","tilesets":[{"first_gid":0,"source":")";
  content += ts_path.generic_string();
  content +=
      R"("}],"width":2,"height":1,"layers":[{"name":"g","tiles":["0,0"]}],"collisions":[{"x":10.0,"y":20.0,"w":30.0,"h":40.0},{"x":1.5,"y":2.5,"w":8.0,"h":4.0}]})";
  write_file(map_path, content);

  const auto tm_result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE(tm_result.has_value());
  const auto &m = *tm_result;
  REQUIRE(m.collisions.size() == 2);
  CHECK(m.collisions.cols[0] == doctest::Approx(10.f));
  CHECK(m.collisions.rows[0] == doctest::Approx(20.f));
  CHECK(m.collisions.col_spans[0] == doctest::Approx(30.f));
  CHECK(m.collisions.row_spans[0] == doctest::Approx(40.f));
  CHECK(m.collisions.cols[1] == doctest::Approx(1.5f));
  CHECK(m.collisions.rows[1] == doctest::Approx(2.5f));
}

TEST_CASE("load_tilemap - collision with zero width returns error") {
  const auto dir = temp_dir("col_zero_w");
  const auto ts_path = dir / "tileset_a.json";
  const auto map_path = dir / "map.json";
  write_file(ts_path, tileset_a_json());

  std::string content;
  content += R"({"id":"t","tilesets":[{"first_gid":0,"source":")";
  content += ts_path.generic_string();
  content +=
      R"("}],"width":2,"height":1,"layers":[{"name":"g","tiles":["0,0"]}],"collisions":[{"x":0,"y":0,"w":0,"h":16}]})";
  write_file(map_path, content);

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::string{"Tilemap 't' collisions[0] 'w' must be positive"});
}

TEST_CASE("load_tilemap - collision with zero height returns error") {
  const auto dir = temp_dir("col_zero_h");
  const auto ts_path = dir / "tileset_a.json";
  const auto map_path = dir / "map.json";
  write_file(ts_path, tileset_a_json());

  std::string content;
  content += R"({"id":"t","tilesets":[{"first_gid":0,"source":")";
  content += ts_path.generic_string();
  content +=
      R"("}],"width":2,"height":1,"layers":[{"name":"g","tiles":["0,0"]}],"collisions":[{"x":0,"y":0,"w":16,"h":0}]})";
  write_file(map_path, content);

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::string{"Tilemap 't' collisions[0] 'h' must be positive"});
}

TEST_CASE("load_tilemap - absent z_index defaults to 0") {
  const auto dir = temp_dir("zidx_absent");
  const auto map_path = make_single_tileset_map(dir.path());
  const auto tm_result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE(tm_result.has_value());
  const auto &m = *tm_result;
  CHECK(m.layers[0].z_index == 0);
}

TEST_CASE("load_tilemap - z_index is loaded when present") {
  const auto dir = temp_dir("zidx_present");
  const auto ts_path = dir / "tileset_a.json";
  const auto map_path = dir / "map.json";
  write_file(ts_path, tileset_a_json());

  std::string content;
  content += R"({"id":"t","tilesets":[{"first_gid":0,"source":")";
  content += ts_path.generic_string();
  content += R"("}],"width":1,"height":1,"layers":[)";
  content += R"({"name":"ground","tiles":["0"]},)";
  content += R"({"name":"canopy","z_index":2,"tiles":["0"]}]})";
  write_file(map_path, content);

  const auto tm_result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE(tm_result.has_value());
  const auto &m = *tm_result;
  REQUIRE(m.layers.size() == 2);
  CHECK(m.layers[0].z_index == 0);
  CHECK(m.layers[1].z_index == 2);
}

TEST_CASE("load_tilemap - negative z_index is clamped to 0") {
  const auto dir = temp_dir("zidx_neg");
  const auto ts_path = dir / "tileset_a.json";
  const auto map_path = dir / "map.json";
  write_file(ts_path, tileset_a_json());

  std::string content;
  content += R"({"id":"t","tilesets":[{"first_gid":0,"source":")";
  content += ts_path.generic_string();
  content += R"("}],"width":1,"height":1,"layers":[{"name":"ground","z_index":-3,"tiles":["0"]}]})";
  write_file(map_path, content);

  const auto tm_result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE(tm_result.has_value());
  const auto &m = *tm_result;
  CHECK(m.layers[0].z_index == 0);
}

TEST_CASE("load_tilemap - depth_sorted defaults to false when absent") {
  const auto dir = temp_dir("depth_sorted_default");
  const auto map_path = make_single_tileset_map(dir.path());
  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE(result.has_value());
  const auto &m = *result;
  CHECK(m.layers[0].depth_sorted == false);
}

TEST_CASE("load_tilemap - depth_sorted is loaded when present") {
  const auto dir = temp_dir("depth_sorted_true");
  const auto ts_path = dir / "tileset_a.json";
  const auto map_path = dir / "map.json";
  write_file(ts_path, tileset_a_json());

  std::string content;
  content += R"({"id":"t","tilesets":[{"first_gid":0,"source":")";
  content += ts_path.generic_string();
  content += R"("}],"width":1,"height":1,"layers":[)";
  content += R"({"name":"ground","tiles":["0"]},)";
  content += R"({"name":"walls","z_index":1,"depth_sorted":true,"tiles":["0"]}]})";
  write_file(map_path, content);

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE(result.has_value());
  const auto &m = *result;
  REQUIRE(m.layers.size() == 2);
  CHECK(m.layers[0].depth_sorted == false);
  CHECK(m.layers[1].z_index == 1);
  CHECK(m.layers[1].depth_sorted == true);
}

TEST_CASE("load_tilemap - a layer without 'when' has no condition") {
  const auto dir = temp_dir("when_absent");
  const auto map_path = make_single_tileset_map(dir.path());

  const auto map = corundum::world::tilemap::load_tilemap(disk(), map_path);

  REQUIRE_MESSAGE(map.has_value(), map.error());
  CHECK_EQ(map->layers[0].when, "");
}

TEST_CASE("load_tilemap - a layer's 'when' is loaded and serialized unchanged") {
  const auto dir = temp_dir("when_present");
  const auto map_path = make_layer_field_map(dir.path(), R"("when":"!hearth_lit && rep(village) >= 3")");

  const auto map = corundum::world::tilemap::load_tilemap(disk(), map_path);

  REQUIRE_MESSAGE(map.has_value(), map.error());
  CHECK_EQ(map->layers[0].when, "!hearth_lit && rep(village) >= 3");
  const nlohmann::json saved = corundum::world::tilemap::serialize(*map);
  CHECK_EQ(saved["layers"][0].value("when", ""), "!hearth_lit && rep(village) >= 3");
}

TEST_CASE("serialize - a layer with no condition writes no 'when' key") {
  const auto dir = temp_dir("when_omitted");
  const auto map_path = make_single_tileset_map(dir.path());
  const auto map = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_MESSAGE(map.has_value(), map.error());

  const nlohmann::json saved = corundum::world::tilemap::serialize(*map);

  CHECK_FALSE(saved["layers"][0].contains("when"));
}

TEST_CASE("load_tilemap - a non-string 'when' returns error") {
  const auto dir = temp_dir("when_type");
  const auto map_path = make_layer_field_map(dir.path(), R"("when":7)");

  const auto map = corundum::world::tilemap::load_tilemap(disk(), map_path);

  REQUIRE_FALSE(map.has_value());
  CHECK_EQ(map.error(), "Tilemap 't' layer 'g' field 'when' has wrong type");
}

TEST_CASE("load_tilemap - collision element missing field returns error") {
  const auto dir = temp_dir("col_missing");
  const auto ts_path = dir / "tileset_a.json";
  const auto map_path = dir / "map.json";
  write_file(ts_path, tileset_a_json());

  std::string content;
  content += R"({"id":"t","tilesets":[{"first_gid":0,"source":")";
  content += ts_path.generic_string();
  content +=
      R"("}],"width":2,"height":1,"layers":[{"name":"g","tiles":["0,0"]}],"collisions":[{"y":0,"w":16,"h":16}]})";
  write_file(map_path, content);

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::string{"Tilemap 't' collisions[0] missing or invalid field (x, y, w, h required)"});
}

TEST_CASE("load_tilemap - absent schema_version is treated as version 1 and loads fine") {
  const auto dir = temp_dir("schema_absent");
  const auto map_path = make_single_tileset_map(dir.path());

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  CHECK(result.has_value());
}

TEST_CASE("load_tilemap - explicit current schema_version loads fine") {
  const auto dir = temp_dir("schema_current");
  const auto map_path = make_schema_map(dir.path(), corundum::world::tilemap::k_tilemap_schema_version);
  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  CHECK(result.has_value());
}

TEST_CASE("load_tilemap - schema_version newer than supported returns error") {
  const auto dir = temp_dir("schema_future");
  const auto map_path = make_schema_map(dir.path(), corundum::world::tilemap::k_tilemap_schema_version + 1);
  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::format("Tilemap '{}' has schema_version 2, newer than this engine supports (max 1) — "
                                       "update the engine",
                                       map_path.string()));
}

TEST_CASE("load_tilemap - schema_version zero (invalid) returns error") {
  const auto dir = temp_dir("schema_zero");
  const auto map_path = make_schema_map(dir.path(), 0);
  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::format("Tilemap '{}' has invalid schema_version 0", map_path.string()));
}

TEST_CASE("load_tilemap - schema_version wrong type returns error") {
  const auto dir = temp_dir("schema_wrong_type");
  const auto ts_path = dir / "tileset_a.json";
  const auto map_path = dir / "map.json";
  write_file(ts_path, tileset_a_json());

  std::string content;
  content += R"({"id":"test","schema_version":"1","tilesets":[{"first_gid":0,"source":")";
  content += ts_path.generic_string();
  content += R"("}],"width":2,"height":1,"layers":[{"name":"ground","tiles":["0,0"]}]})";
  write_file(map_path, content);

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::format("Tilemap '{}' field 'schema_version' must be an integer", map_path.string()));
}

TEST_CASE("load_tileset - 'material' field is loaded") {
  const auto dir = temp_dir("tileset_material");
  const auto ts_path = dir / "tileset_a.json";
  const auto *const atlas = R"({"schema_version":2,"path":"game/assets/textures/tileset.png","width":16,"height":16,)"
                            R"("sprites":[{"name":"tile_0","x":0,"y":0,"w":16,"h":16}]})";
  write_file(ts_path, atlas);
  std::ifstream f(ts_path);
  nlohmann::json j = nlohmann::json::parse(f);
  j["material"] = "stone";
  write_file(ts_path, j.dump());

  const auto result = corundum::world::tilemap::load_tileset(disk(), ts_path);
  REQUIRE(result.has_value());
  CHECK(result->material == "stone");
}

TEST_CASE("load_tileset - absent 'material' field defaults to empty string") {
  const auto dir = temp_dir("tileset_material_absent");
  const auto ts_path = dir / "tileset_a.json";
  write_file(ts_path, tileset_a_json());

  const auto result = corundum::world::tilemap::load_tileset(disk(), ts_path);
  REQUIRE(result.has_value());
  CHECK(result->material.empty());
}

TEST_CASE("load_tileset - per-tile pivot is converted from spritepacker's trimmed-box, raster-y "
          "convention into full-frame, bottom-origin") {
  const auto dir = temp_dir("tileset_pivot");
  const auto ts_path = dir / "tileset_a.json";
  // No trim (trim_x/trim_y=0, source == trimmed size), so the conversion collapses to just
  // pivot_x unchanged and pivot_y inverted (spritepacker: 1.0 = bottom; this engine: 0.0 = bottom).
  write_file(ts_path, R"({"schema_version":2,"path":"game/assets/textures/tileset.png","width":128,"height":256,)"
                      R"("sprites":[{"name":"cliff","x":0,"y":0,"w":128,"h":256,)"
                      R"("trim_x":0,"trim_y":0,"source_width":128,"source_height":256,)"
                      R"("pivot_x":0.5,"pivot_y":0.57}]})");

  const auto result = corundum::world::tilemap::load_tileset(disk(), ts_path);
  REQUIRE(result.has_value());
  const auto pivot = corundum::world::tilemap::get_tile_pivot(*result, 0);
  CHECK(pivot.x == doctest::Approx(0.5));
  CHECK(pivot.y == doctest::Approx(0.43));
}

TEST_CASE("load_tileset - spritepacker's default bottom-center pivot (0.5, 1.0) converts to (0.5, 0.0)") {
  const auto dir = temp_dir("tileset_pivot_default");
  const auto ts_path = dir / "tileset_a.json";
  write_file(ts_path, tileset_a_json()); // fixture sprites all use pivot_x=0.5, pivot_y=1.0

  const auto result = corundum::world::tilemap::load_tileset(disk(), ts_path);
  REQUIRE(result.has_value());
  const auto pivot = corundum::world::tilemap::get_tile_pivot(*result, 0);
  CHECK(pivot.x == doctest::Approx(0.5));
  CHECK(pivot.y == doctest::Approx(0.0));
}

TEST_CASE("load_tileset - get_tile_pivot on an out-of-range local_id returns the {0.5,0} default") {
  const auto dir = temp_dir("tileset_pivot_oob_lookup");
  const auto ts_path = dir / "tileset_a.json";
  write_file(ts_path, tileset_a_json());

  const auto result = corundum::world::tilemap::load_tileset(disk(), ts_path);
  REQUIRE(result.has_value());
  const auto pivot = corundum::world::tilemap::get_tile_pivot(*result, 9999);
  CHECK(pivot.x == doctest::Approx(0.5));
  CHECK(pivot.y == doctest::Approx(0.0));
}

TEST_CASE("load_tileset - pivot_basis full uses the pivot directly (no trim conversion)") {
  const auto dir = temp_dir("tileset_pivot_full");
  const auto ts_path = dir / "tileset_a.json";
  // spritepacker `--pivot full-canvas`: pivots are fractions of the FULL source canvas, y from the
  // bottom — e.g. the pack's documented (0.5, 0.18). Trim must NOT shift them.
  auto atlas = nlohmann::json::parse(tileset_a_json());
  atlas["pivot_basis"] = "full";
  for (auto &s : atlas["sprites"]) {
    s["pivot_x"] = 0.5;
    s["pivot_y"] = 0.18;
  }
  write_file(ts_path, atlas.dump());

  const auto result = corundum::world::tilemap::load_tileset(disk(), ts_path);
  REQUIRE(result.has_value());
  const auto pivot = corundum::world::tilemap::get_tile_pivot(*result, 0);
  CHECK(pivot.x == doctest::Approx(0.5));
  CHECK(pivot.y == doctest::Approx(0.18));
}

TEST_CASE("load_tileset - trim_x/trim_y/source_width/source_height are loaded and resolved via "
          "get_tile_frame_offset") {
  const auto dir = temp_dir("tileset_trims");
  const auto ts_path = dir / "tileset_a.json";
  write_file(ts_path, R"({"schema_version":2,"path":"game/assets/textures/tileset.png","width":132,"height":71,)"
                      R"("sprites":[{"name":"a","x":0,"y":0,"w":132,"h":71,)"
                      R"("trim_x":62,"trim_y":93,"source_width":256,"source_height":256}]})");

  const auto result = corundum::world::tilemap::load_tileset(disk(), ts_path);
  REQUIRE(result.has_value());
  const auto frame = corundum::world::tilemap::get_tile_frame_offset(*result, 0);
  CHECK(frame.trim_x == 62);
  CHECK(frame.trim_y == 93);
  CHECK(frame.full_width == 256);
  CHECK(frame.full_height == 256);
}

TEST_CASE("load_tileset - sprite omitting trim_x/trim_y/source_width/source_height defaults sensibly") {
  const auto dir = temp_dir("tileset_trims_absent");
  const auto ts_path = dir / "tileset_a.json";
  write_file(ts_path, R"({"schema_version":2,"path":"game/assets/textures/tileset.png","width":16,"height":16,)"
                      R"("sprites":[{"name":"a","x":0,"y":0,"w":16,"h":16}]})");

  const auto result = corundum::world::tilemap::load_tileset(disk(), ts_path);
  REQUIRE(result.has_value());
  const auto frame = corundum::world::tilemap::get_tile_frame_offset(*result, 0);
  CHECK(frame.trim_x == 0);
  CHECK(frame.trim_y == 0);
  CHECK(frame.full_width == 16); // defaults to w/h when source_width/height are absent
  CHECK(frame.full_height == 16);
}

TEST_CASE("tile_source_rect - returns the atlas rect directly (already trimmed and packed, no grid "
          "cell math)") {
  const auto dir = temp_dir("tileset_source_rect");
  const auto ts_path = dir / "tileset_a.json";
  const auto map_path = dir / "map.json";
  write_file(ts_path, R"({"schema_version":2,"path":"game/assets/textures/tileset.png","width":512,"height":256,)"
                      R"("sprites":[)"
                      R"({"name":"tile_0","x":0,"y":0,"w":16,"h":16},)"
                      R"({"name":"tile_1","x":318,"y":93,"w":132,"h":71}]})");

  std::string content;
  content += R"({"id":"test","tilesets":[{"first_gid":0,"source":")";
  content += ts_path.generic_string();
  content += R"("}],"width":2,"height":1,"layers":[{"name":"ground","tiles":["0,1"]}]})";
  write_file(map_path, content);

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE(result.has_value());
  const auto *ts = corundum::world::tilemap::find_tileset(result->tilesets, 1);
  REQUIRE(ts != nullptr);
  const auto rect = corundum::world::tilemap::tile_source_rect(*ts, 1);
  CHECK(rect.x == 318);
  CHECK(rect.y == 93);
  CHECK(rect.width == 132);
  CHECK(rect.height == 71);
}

TEST_CASE("load_tilemap - layer 'material_overrides' is loaded") {
  const auto dir = temp_dir("material_overrides");
  const auto ts_path = dir / "tileset_a.json";
  const auto map_path = dir / "map.json";
  write_file(ts_path, tileset_a_json());

  std::string content;
  content += R"({"id":"test","tilesets":[{"first_gid":0,"source":")";
  content += ts_path.generic_string();
  content += R"("}],"width":2,"height":1,"layers":[{"name":"ground","tiles":["0,0"],)"
             R"("material_overrides":[{"col":1,"row":0,"material":"snow"}]}]})";
  write_file(map_path, content);

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE(result.has_value());
  const auto &layer = result->layers[0];
  REQUIRE(layer.material_overrides.contains(1)); // row 0 * width 2 + col 1
  CHECK(layer.material_overrides.at(1) == "snow");
}

TEST_CASE("load_tilemap - absent 'material_overrides' produces an empty map") {
  const auto dir = temp_dir("material_overrides_absent");
  const auto map_path = make_single_tileset_map(dir.path());

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE(result.has_value());
  CHECK(result->layers[0].material_overrides.empty());
}

TEST_CASE("load_tilemap - material_overrides entry out of bounds returns error") {
  const auto dir = temp_dir("material_overrides_oob");
  const auto ts_path = dir / "tileset_a.json";
  const auto map_path = dir / "map.json";
  write_file(ts_path, tileset_a_json());

  std::string content;
  content += R"({"id":"test","tilesets":[{"first_gid":0,"source":")";
  content += ts_path.generic_string();
  content += R"("}],"width":2,"height":1,"layers":[{"name":"ground","tiles":["0,0"],)"
             R"("material_overrides":[{"col":5,"row":0,"material":"snow"}]}]})";
  write_file(map_path, content);

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::string{"Tilemap 'test' layer 'ground' material_overrides[0] position (5, 0) out of "
                                       "bounds"});
}

TEST_CASE("load_tilemap - material_overrides entry missing 'material' returns error") {
  const auto dir = temp_dir("material_overrides_missing_field");
  const auto ts_path = dir / "tileset_a.json";
  const auto map_path = dir / "map.json";
  write_file(ts_path, tileset_a_json());

  std::string content;
  content += R"({"id":"test","tilesets":[{"first_gid":0,"source":")";
  content += ts_path.generic_string();
  content += R"("}],"width":2,"height":1,"layers":[{"name":"ground","tiles":["0,0"],)"
             R"("material_overrides":[{"col":1,"row":0}]}]})";
  write_file(map_path, content);

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::string{"Tilemap 'test' layer 'ground' material_overrides[0] missing or invalid "
                                       "'col', 'row', or 'material'"});
}

TEST_CASE("load_tileset - same path in two content sources loads each source's own tileset") {
  constexpr std::string_view k_shared_tileset_path{"cache_collision/shared_tileset.json"};
  corundum::test::MemoryContentSource source_a;
  source_a.add(k_shared_tileset_path, make_atlas_json("textures/source_a.png", 3, 16, 16));
  corundum::test::MemoryContentSource source_b;
  source_b.add(k_shared_tileset_path, make_atlas_json("textures/source_b.png", 5, 16, 16));

  const auto from_a = corundum::world::tilemap::load_tileset(source_a, k_shared_tileset_path);
  const auto from_b = corundum::world::tilemap::load_tileset(source_b, k_shared_tileset_path);

  REQUIRE_MESSAGE(from_a.has_value(), from_a.error());
  REQUIRE_MESSAGE(from_b.has_value(), from_b.error());
  CHECK_EQ(from_a->path, "textures/source_a.png");
  CHECK_EQ(from_a->tile_count, 3);
  CHECK_EQ(from_b->path, "textures/source_b.png");
  CHECK_EQ(from_b->tile_count, 5);
}

namespace {

constexpr std::string_view k_edited_tileset_path{"edited/tileset.json"};

/** A one-tileset map at `map_path` in `source`, whose 2×1 layer uses the tileset's first tile. */
void add_map_using_edited_tileset(corundum::test::MemoryContentSource &source, std::string_view map_path) {
  source.add(map_path, std::format(R"({{"id":"edited","tilesets":[{{"first_gid":0,"source":"{}"}}],)"
                                   R"("width":2,"height":1,"layers":[{{"name":"ground","tiles":["0,0"]}}]}})",
                                   k_edited_tileset_path));
}

} // namespace

TEST_CASE("TilemapLoader - a second map sharing a tileset gets the kept copy, not the edited file") {
  corundum::test::MemoryContentSource source;
  add_map_using_edited_tileset(source, "edited/map_a.json");
  add_map_using_edited_tileset(source, "edited/map_b.json");
  source.add(k_edited_tileset_path, make_atlas_json("textures/before_edit.png", 3, 16, 16));
  corundum::world::tilemap::TilemapLoader loader{source};
  const auto map_a = loader.load_tilemap("edited/map_a.json");
  REQUIRE_MESSAGE(map_a.has_value(), map_a.error());

  source.add(k_edited_tileset_path, make_atlas_json("textures/after_edit.png", 5, 16, 16));
  const auto map_b = loader.load_tilemap("edited/map_b.json");

  REQUIRE_MESSAGE(map_b.has_value(), map_b.error());
  REQUIRE_EQ(map_b->tilesets.size(), 1);
  CHECK_EQ(map_b->tilesets[0].info.path, "textures/before_edit.png");
  CHECK_EQ(map_b->tilesets[0].info.tile_count, 3);
}

TEST_CASE("load_tilemap - reloading a map sees its tileset's edited file") {
  corundum::test::MemoryContentSource source;
  add_map_using_edited_tileset(source, "edited/map.json");
  source.add(k_edited_tileset_path, make_atlas_json("textures/before_edit.png", 3, 16, 16));
  const auto before_edit = corundum::world::tilemap::load_tilemap(source, "edited/map.json");
  REQUIRE_MESSAGE(before_edit.has_value(), before_edit.error());

  source.add(k_edited_tileset_path, make_atlas_json("textures/after_edit.png", 5, 16, 16));
  const auto after_edit = corundum::world::tilemap::load_tilemap(source, "edited/map.json");

  REQUIRE_MESSAGE(after_edit.has_value(), after_edit.error());
  REQUIRE_EQ(after_edit->tilesets.size(), 1);
  CHECK_EQ(after_edit->tilesets[0].info.path, "textures/after_edit.png");
  CHECK_EQ(after_edit->tilesets[0].info.tile_count, 5);
}

namespace {

/** Builds a 2×1 single-tileset map whose `collisions` / `collision_triangles` entry carries
 *  `extra_fields` (already comma-prefixed, e.g. `,"elevation":7`).
 */
fs::path make_collision_extra_map(const fs::path &dir, std::string_view key, std::string_view extra_fields) {
  const auto ts_path = dir / "tileset_a.json";
  const auto map_path = dir / "map.json";
  write_file(ts_path, tileset_a_json());

  std::string content;
  content += R"({"id":"t","tilesets":[{"first_gid":0,"source":")";
  content += ts_path.generic_string();
  content += R"("}],"width":2,"height":1,"layers":[{"name":"g","tiles":["0,0"]}],")";
  content += key;
  content += R"(":[{"x":0,"y":0,"w":1,"h":1,"cut":"NW")";
  content += extra_fields;
  content += R"(}]})";
  write_file(map_path, content);
  return map_path;
}

/** Builds a 2×1 single-tileset map with a layer-level `elevation` value spliced in verbatim. */
fs::path make_elevation_map(const fs::path &dir, std::string_view elevation_json) {
  const auto ts_path = dir / "tileset_a.json";
  const auto map_path = dir / "map.json";
  write_file(ts_path, tileset_a_json());

  std::string content;
  content += R"({"id":"t","tilesets":[{"first_gid":0,"source":")";
  content += ts_path.generic_string();
  content += R"("}],"width":2,"height":1,"layers":[{"name":"g","tiles":["0,0"],"elevation":)";
  content += elevation_json;
  content += R"(}]})";
  write_file(map_path, content);
  return map_path;
}

} // namespace

TEST_CASE("load_tilemap - collision elevation is loaded") {
  const auto dir = temp_dir("col_elevation");
  const auto map_path = make_collision_extra_map(dir.path(), "collisions", R"(,"elevation":7)");

  const auto tm_result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE(tm_result.has_value());
  REQUIRE(tm_result->collisions.size() == 1);
  CHECK(tm_result->collisions.elevations[0] == 7);
}

TEST_CASE("load_tilemap - collision elevation wrong type returns error instead of throwing") {
  const auto dir = temp_dir("col_elevation_type");
  const auto map_path = make_collision_extra_map(dir.path(), "collisions", R"(,"elevation":"high")");

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::string{"Tilemap 't' collisions[0] 'elevation' has wrong type (expected integer)"});
}

TEST_CASE("load_tilemap - collision elevation out of range returns error") {
  const auto dir = temp_dir("col_elevation_range");
  const auto map_path = make_collision_extra_map(dir.path(), "collisions", R"(,"elevation":300)");

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::string{"Tilemap 't' collisions[0] 'elevation' value 300 out of range [0, 255]"});
}

TEST_CASE("load_tilemap - collision_triangles elevation wrong type returns error") {
  const auto dir = temp_dir("tri_elevation_type");
  const auto map_path = make_collision_extra_map(dir.path(), "collision_triangles", R"(,"elevation":"bad")");

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(),
           std::string{"Tilemap 't' collision_triangles[0] 'elevation' has wrong type (expected integer)"});
}

TEST_CASE("load_tilemap - layer elevation is loaded") {
  const auto dir = temp_dir("layer_elevation");
  const auto map_path = make_elevation_map(dir.path(), R"(["0,3"])");

  const auto tm_result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE(tm_result.has_value());
  REQUIRE(tm_result->layers[0].elevation.size() == 2);
  CHECK(tm_result->layers[0].elevation[0] == 0);
  CHECK(tm_result->layers[0].elevation[1] == 3);
}

TEST_CASE("load_tilemap - layer elevation row count mismatch returns error") {
  const auto dir = temp_dir("layer_elevation_rows");
  const auto map_path = make_elevation_map(dir.path(), R"(["0,0","1,1"])");

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::string{"Tilemap 't' layer 'g' elevation row count mismatch: expected 1, got 2"});
}

TEST_CASE("load_tilemap - layer elevation short row returns error") {
  const auto dir = temp_dir("layer_elevation_short");
  const auto map_path = make_elevation_map(dir.path(), R"(["0"])");

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::string{"Tilemap 't' layer 'g' elevation row 0 has 1 values, expected 2"});
}

TEST_CASE("load_tilemap - layer elevation non-integer value returns error") {
  const auto dir = temp_dir("layer_elevation_type");
  const auto map_path = make_elevation_map(dir.path(), R"(["0,x"])");

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::string{"Tilemap 't' layer 'g' elevation row 0 value 1: not an integer"});
}

TEST_CASE("load_tilemap - layer elevation out of range returns error") {
  const auto dir = temp_dir("layer_elevation_range");
  const auto map_path = make_elevation_map(dir.path(), R"(["0,300"])");

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::string{"Tilemap 't' layer 'g' elevation row 0 col 1: value 300 out of range [0, 255]"});
}

TEST_CASE("load_tilemap - layer elevation non-array returns error") {
  const auto dir = temp_dir("layer_elevation_not_array");
  const auto map_path = make_elevation_map(dir.path(), R"(42)");

  const auto result = corundum::world::tilemap::load_tilemap(disk(), map_path);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::string{"Tilemap 't' layer 'g' field 'elevation' must be an array"});
}
