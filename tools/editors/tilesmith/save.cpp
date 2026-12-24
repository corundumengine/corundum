// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "save.hpp"
#include "editor_state.hpp"
#include <nlohmann/json_fwd.hpp>

#include <corundum/core/content_source.hpp>
#include <corundum/core/json_io.hpp>
#include <corundum/world/portals/portal.hpp>
#include <corundum/world/tilemap/serialize.hpp>
#include <corundum/world/tilemap/tilemap.hpp>

#include <cstdio>
#include <expected>
#include <filesystem>
#include <format>
#include <nlohmann/json.hpp>
#include <print>
#include <string>
#include <system_error>
#include <vector>

namespace tools::tilesmith {

namespace {

/** The JSON already at `path`, so a save over an existing file keeps the keys the serializer doesn't manage; an
 *  empty object when nothing is there yet (Save As to a new name). A file that holds anything but a JSON object is an
 *  error, because the serializer can only merge onto an object.
 */
std::expected<nlohmann::json, std::string> read_merge_base(const std::filesystem::path &path) {
  std::error_code status_error;
  const bool file_exists = std::filesystem::exists(path, status_error);
  if (status_error)
    return std::unexpected(std::format("Cannot check {}: {}", path.string(), status_error.message()));
  if (!file_exists)
    return nlohmann::json::object();

  std::expected<nlohmann::json, std::string> base =
      corundum::core::read_json(corundum::core::DirectoryContentSource{}, path, "tilemap JSON");
  if (base && !base->is_object())
    return std::unexpected(std::format("Not a tilemap: {} doesn't hold a JSON object", path.string()));
  return base;
}

/** Writes `portals` to `portals_path(map_path)`, creating its folder if it's missing. */
std::expected<void, std::string> write_portals(const std::vector<corundum::world::Portal> &portals,
                                               const std::filesystem::path &map_path) {
  const std::filesystem::path path = portals_path(map_path);
  std::error_code folder_error;
  std::filesystem::create_directories(path.parent_path(), folder_error);
  if (folder_error)
    return std::unexpected(
        std::format("Cannot create folder {}: {}", path.parent_path().string(), folder_error.message()));
  return corundum::core::write_json(path, corundum::world::serialize(portals));
}

} // namespace

std::expected<void, std::string> save_tilemap(EditorState &state, const std::filesystem::path &path) {
  const std::expected<nlohmann::json, std::string> base = read_merge_base(path);
  if (!base)
    return std::unexpected(base.error());

  if (const auto map_written =
          corundum::core::write_json(path, corundum::world::tilemap::serialize(state.map, &*base));
      !map_written)
    return std::unexpected(map_written.error());

  if (const auto portals_written = write_portals(state.portals, path); !portals_written)
    return std::unexpected(portals_written.error());

  state.map_path = path;
  state.dirty = false;
  return {};
}

std::filesystem::path portals_path(const std::filesystem::path &map_path) {
  return std::filesystem::path("data/portals") / map_path.filename();
}

bool save_or_report(EditorState &state, const std::filesystem::path &path) {
  const auto saved = save_tilemap(state, path);
  if (saved) {
    std::println("[Tilesmith] Saved: {}", path.string());
    return true;
  }
  state.last_io_error = saved.error();
  state.show_io_error_popup = true;
  std::println(stderr, "[Tilesmith] Save failed: {}", state.last_io_error);
  return false;
}

bool try_save(EditorState &state, const std::filesystem::path &path) {
  state.validation_errors = corundum::world::tilemap::validate(state.map);
  if (!state.validation_errors.empty()) {
    state.save_anyway_path = path;
    state.show_validation_popup = true;
    return false;
  }
  return save_or_report(state, path);
}

std::expected<std::vector<corundum::world::Portal>, std::string> load_portals(const std::filesystem::path &map_path) {
  // The engine's load_portals returns an empty vector when the file is absent, not an error.
  return corundum::world::load_portals(corundum::core::DirectoryContentSource{}, portals_path(map_path));
}

} // namespace tools::tilesmith
