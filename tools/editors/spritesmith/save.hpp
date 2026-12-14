// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include "editor_state.hpp"
#include <expected>
#include <filesystem>
#include <string>

namespace tools::spritesmith {

/** Serialize the editor state to `path`.
 *
 *  Writes the character or sprite sheet JSON format depending on state.mode.
 *  In Atlas mode, `path` names the (read-only) atlas file; only its
 *  authored clips sidecar (`<stem>.spritedata.json`) is ever written.
 *
 *  @post On success, `state.json_path` is `path` and `state.dirty` is false. On failure, neither changes.
 *  @return Empty expected on success; error message string on failure, including for an empty `path`.
 */
[[nodiscard]] std::expected<void, std::string> save_sheet(EditorState &state, const std::filesystem::path &path);

/** Open the Save As browser, pre-filled with a sensible default filename.
 */
void open_save_as_browser(EditorState &state);

/** Save to `path` via `save_sheet()`. On a failed write, it sets `state.last_io_error` and
 *  `state.show_io_error_popup`.
 *
 *  @return True when the sheet was written.
 *  @note Not `[[nodiscard]]`, unlike `save_sheet()`: a caller with nothing to do after a failure may ignore
 *        the result.
 */
bool save_or_report(EditorState &state, const std::filesystem::path &path);

/** Save if state.json_path is set; otherwise open the Save As browser instead of erroring.
 */
void action_save(EditorState &state);

} // namespace tools::spritesmith
