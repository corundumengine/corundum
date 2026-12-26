// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <doctest/doctest.h>

#include "memory_content_source.hpp"
#include "temp_dir.hpp"

#include <corundum/world/portals/portal.hpp>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <string_view>

using corundum::test::disk;

namespace fs = std::filesystem;

namespace {

void write_file(const fs::path &p, std::string_view content) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p);
  f << content;
}

corundum::test::TempDir temp_dir(std::string_view tag) {
  return corundum::test::TempDir{"crpg_test_portals_", tag};
}

} // namespace

using corundum::world::load_portals;
using corundum::world::serialize;

TEST_CASE("load_portals - missing file returns empty vector") {
  auto result = load_portals(disk(), "/nonexistent/path/portals.json");
  REQUIRE(result.has_value());
  CHECK(result->empty());
}

TEST_CASE("load_portals - malformed JSON returns error containing the path") {
  const auto dir = temp_dir("malformed");
  const auto p = dir / "portals.json";
  write_file(p, "{bad json");
  auto result = load_portals(disk(), p);
  REQUIRE(!result.has_value());
  CHECK(result.error().find("malformed JSON") != std::string::npos);
  CHECK(result.error().find(p.string()) != std::string::npos);
}

TEST_CASE("load_portals - a directory path reads as absent") {
  const auto dir = temp_dir("directory");
  // A directory is not a regular file, so the content source reports it absent and the
  // loader returns an empty list rather than trying (and failing) to parse it as JSON.
  const auto as_dir = dir / "a_directory";
  std::filesystem::create_directory(as_dir);
  auto result = load_portals(disk(), as_dir);
  REQUIRE(result.has_value());
  CHECK(result->empty());
}

TEST_CASE("load_portals - accepts an explicit schema_version") {
  const auto dir = temp_dir("schema_version");
  const auto p = dir / "portals.json";
  write_file(p, R"({
    "schema_version": 1,
    "portals": [
      { "col": 0, "row": 0, "w": 1, "h": 1, "target_map": "m.json", "spawn_col": 0, "spawn_row": 0 }
    ]
  })");
  auto result = load_portals(disk(), p);
  REQUIRE(result.has_value());
  CHECK(result->size() == 1);
}

TEST_CASE("load_portals - rejects a newer schema_version") {
  const auto dir = temp_dir("schema_too_new");
  const auto p = dir / "portals.json";
  write_file(p, R"({ "schema_version": 999, "portals": [] })");
  auto result = load_portals(disk(), p);
  REQUIRE(!result.has_value());
  CHECK(result.error().find("999") != std::string::npos);
}

TEST_CASE("load_portals - valid file round-trip via serialize") {
  const auto dir = temp_dir("roundtrip");
  const auto p = dir / "portals.json";
  write_file(p, R"({
    "portals": [
      { "col": 0, "row": 1, "w": 2, "h": 3, "target_map": "other.json", "spawn_col": 4, "spawn_row": 5 }
    ]
  })");
  auto result = load_portals(disk(), p);
  REQUIRE(result.has_value());
  REQUIRE(result->size() == 1);
  const auto portal = (*result)[0];
  CHECK(portal.col == 0.f);
  CHECK(portal.row == 1.f);
  CHECK(portal.w == 2.f);
  CHECK(portal.h == 3.f);
  CHECK(portal.target_map == "other.json");
  CHECK(portal.spawn_col == 4);
  CHECK(portal.spawn_row == 5);
  CHECK_FALSE(portal.return_to_world);

  const auto json = serialize(*result);
  REQUIRE(json.contains("portals"));
  REQUIRE(json["portals"].size() == 1);
  CHECK(json["schema_version"] == 1);
  CHECK(json["portals"][0]["col"] == 0);
  CHECK(json["portals"][0]["row"] == 1);
  CHECK(json["portals"][0]["target_map"] == "other.json");
  CHECK_FALSE(json["portals"][0].contains("return_to_world"));
}

TEST_CASE("load_portals - target_chunk_col/row name the target chunk") {
  const auto dir = temp_dir("chunk_keys");
  const auto p = dir / "portals.json";
  write_file(p, R"({
    "portals": [
      { "col": 0, "row": 0, "w": 1, "h": 1, "spawn_col": 0, "spawn_row": 0,
        "target_chunk_col": 2, "target_chunk_row": 3 }
    ]
  })");
  auto result = load_portals(disk(), p);
  REQUIRE(result.has_value());
  REQUIRE(result->size() == 1);
  CHECK((*result)[0].target_chunk_col == 2);
  CHECK((*result)[0].target_chunk_row == 3);
}

TEST_CASE("load_portals - a portal whose only target is target_chunk_x/y is refused") {
  const auto dir = temp_dir("chunk_keys_unknown");
  const auto p = dir / "portals.json";
  write_file(p, R"({
    "portals": [
      { "col": 0, "row": 0, "w": 1, "h": 1, "spawn_col": 0, "spawn_row": 0,
        "target_chunk_x": 5, "target_chunk_y": 6 }
    ]
  })");
  const auto result = load_portals(disk(), p);
  REQUIRE_FALSE(result.has_value());
  CHECK_EQ(result.error(), std::format("Portals '{}' portals[0] must have 'target_map' or "
                                       "'target_chunk_col'/'target_chunk_row' or 'return_to_world'",
                                       p.string()));
}

TEST_CASE("load_portals - serialize writes the target chunk") {
  const auto dir = temp_dir("serialize_chunk_keys");
  const auto p = dir / "portals.json";
  write_file(p, R"({
    "portals": [
      { "col": 0, "row": 0, "w": 1, "h": 1, "target_map": "m.json", "spawn_col": 2, "spawn_row": 3,
        "target_chunk_col": 7, "target_chunk_row": 8 }
    ]
  })");
  auto result = load_portals(disk(), p);
  REQUIRE(result.has_value());

  const auto json = serialize(*result);
  const auto &portals = json["portals"];
  REQUIRE(portals.size() == 1);
  CHECK(portals[0].contains("target_chunk_col"));
  CHECK(portals[0].contains("target_chunk_row"));
  CHECK(portals[0]["target_chunk_col"] == 7);
  CHECK(portals[0]["target_chunk_row"] == 8);
}

TEST_CASE("load_portals - return_to_world=true portal (bare, no target) is accepted") {
  const auto dir = temp_dir("return_bare");
  const auto p = dir / "portals.json";
  write_file(p, R"({
    "portals": [
      { "col": 0, "row": 0, "w": 1, "h": 1, "spawn_col": 9, "spawn_row": 10, "return_to_world": true }
    ]
  })");
  auto result = load_portals(disk(), p);
  REQUIRE(result.has_value());
  REQUIRE(result->size() == 1);
  const auto portal = (*result)[0];
  CHECK(portal.return_to_world);
  CHECK(portal.target_map.empty());
  CHECK(portal.spawn_col == 9);
  CHECK(portal.spawn_row == 10);

  const auto json = serialize(*result);
  const auto &portals = json["portals"];
  REQUIRE(portals.size() == 1);
  CHECK(portals[0].contains("return_to_world"));
  CHECK(portals[0]["return_to_world"] == true);
}

TEST_CASE("load_portals - return_to_world defaults to false") {
  const auto dir = temp_dir("return_default");
  const auto p = dir / "portals.json";
  write_file(p, R"({
    "portals": [
      { "col": 0, "row": 0, "w": 1, "h": 1, "target_map": "m.json", "spawn_col": 0, "spawn_row": 0 }
    ]
  })");
  auto result = load_portals(disk(), p);
  REQUIRE(result.has_value());
  CHECK_FALSE((*result)[0].return_to_world);
}

TEST_CASE("load_portals - invalid return_to_world type returns error") {
  const auto dir = temp_dir("return_badtype");
  const auto p = dir / "portals.json";
  write_file(p, R"({
    "portals": [
      { "col": 0, "row": 0, "w": 1, "h": 1, "spawn_col": 0, "spawn_row": 0, "return_to_world": "yes" }
    ]
  })");
  auto result = load_portals(disk(), p);
  REQUIRE(!result.has_value());
  CHECK(result.error().find("invalid 'return_to_world'") != std::string::npos);
}

TEST_CASE("load_portals - returns error when no target and return_to_world is false") {
  const auto dir = temp_dir("return_no_target");
  const auto p = dir / "portals.json";
  write_file(p, R"({
    "portals": [
      { "col": 0, "row": 0, "w": 1, "h": 1, "spawn_col": 0, "spawn_row": 0, "return_to_world": false }
    ]
  })");
  auto result = load_portals(disk(), p);
  REQUIRE(!result.has_value());
  CHECK(result.error().find("must have 'target_map'") != std::string::npos);
}
