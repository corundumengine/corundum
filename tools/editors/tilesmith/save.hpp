// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include "editor_state.hpp"
#include <corundum/world/portals/portal.hpp>
#include <expected>
#include <filesystem>
#include <string>
#include <vector>

namespace tools::tilesmith {

/** Serialize `state.map` to `path`, and `state.portals` to `portals_path(path)`, using the engine serializers.
 *
 *  Reads the JSON already at `path`, if there is any, for base-merge: every engine-managed field is overwritten,
 *  and unknown keys in that file survive unchanged.
 *
 *  @post On success, `state.map_path` is `path` and `state.dirty` is false. On failure, `state` doesn't change,
 *        but the files might: the tilemap is written before the portals, so a failed portals write leaves the new
 *        tilemap at `path`.
 *  @return An empty expected on success, or an error message string on failure.
 */
[[nodiscard]] std::expected<void, std::string> save_tilemap(EditorState &state, const std::filesystem::path &path);

/** Save to `path` via `save_tilemap()` without validating it. On a failed write, it sets `state.last_io_error` and
 *  `state.show_io_error_popup`.
 *
 *  @return True when the map was written.
 */
bool save_or_report(EditorState &state, const std::filesystem::path &path);

/** Validate `state.map`, then save it to `path` via `save_or_report()` if it's valid.
 *
 *  On validation failure it sets `state.validation_errors` and `state.show_validation_popup`, records `path` in
 *  `state.save_anyway_path` for the popup's Save Anyway, and doesn't save. `show_validation_popup()` in input.cpp
 *  draws the popup. This is the one validating save entry point: Ctrl+S (input.cpp) and File > Save, Save As and
 *  Save & Exit (menu.cpp) all call it.
 *
 *  @return True when the map was written; false when validation or the write failed, each of
 *  which raises its popup. A caller with nothing to do after a failure may ignore the result.
 */
bool try_save(EditorState &state, const std::filesystem::path &path);

/** Derive the portals file path from a tilemap path.
 *
 *  e.g. "data/tilemaps/cave.json" → "data/portals/cave.json"
 *
 *  @param map_path Path to the tilemap JSON file.
 *  @return Path to the corresponding portals JSON file.
 */
[[nodiscard]] std::filesystem::path portals_path(const std::filesystem::path &map_path);

/** The portals saved beside the tilemap at `map_path` (see portals_path()), read with the engine loader.
 *
 *  @return The portals; an empty vector when the portals file doesn't exist; or the loader's error message.
 */
[[nodiscard]] std::expected<std::vector<corundum::world::Portal>, std::string>
load_portals(const std::filesystem::path &map_path);

} // namespace tools::tilesmith
