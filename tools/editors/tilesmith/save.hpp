// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include "editor_state.hpp"
#include <expected>
#include <filesystem>
#include <string>

namespace tools::tilesmith {

/** Serialize state.map to state.map_path using engine serializers.
 *
 *  Reads the original JSON for base-merge (preserves unknown keys), then
 *  calls the engine's tilemap and portals serializers for the portal file.
 *  All engine-managed fields are overwritten; unknown keys in the source
 *  JSON survive unchanged.
 *
 *  Sets state.dirty = false on success.
 *
 *  @param state Editor state to save.
 *  @return An empty expected on success, or an error message string on failure.
 */
[[nodiscard]] std::expected<void, std::string> save_tilemap(EditorState &state);

/** Save via save_tilemap() without validating; on a failed write, set state.last_io_error and
 *  state.show_io_error_popup.
 *
 *  @return True when the map was written.
 */
bool save_or_report(EditorState &state);

/** Validate state.map, then save via save_or_report() if valid.
 *
 *  On validation failure, sets state.show_validation_popup/state.validation_errors instead of
 *  saving (the popup itself is rendered by handle_input() — see input.cpp). This is the single
 *  validating save entry point — both Ctrl+S (input.cpp) and File > Save/Save As/Save & Exit
 *  (menu.cpp) call this instead of each re-implementing "validate, then save".
 *
 *  @return True when the map was written; false when validation or the write failed, each of
 *  which raises its popup. A caller with nothing to do after a failure may ignore the result.
 */
bool try_save(EditorState &state);

/** Derive the portals file path from a tilemap path.
 *
 *  e.g. "data/tilemaps/cave.json" → "data/portals/cave.json"
 *
 *  @param map_path Path to the tilemap JSON file.
 *  @return Path to the corresponding portals JSON file.
 */
[[nodiscard]] std::filesystem::path portals_path(const std::filesystem::path &map_path);

/** Load portals via the engine loader into state.portals.
 *
 *  Silently succeeds with an empty vector if the file does not exist.
 *
 *  @param state Editor state to populate.
 *  @return An empty expected on success, or an error message string on failure.
 */
[[nodiscard]] std::expected<void, std::string> load_portals(EditorState &state);

} // namespace tools::tilesmith
