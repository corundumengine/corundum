// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "editor_state.hpp"

#include <corundum/gameplay/dialogue/dialogue.hpp>
#include <corundum/gameplay/item/item.hpp>
#include <corundum/gameplay/quest/quest.hpp>

#include <expected>
#include <filesystem>
#include <span>
#include <string>

namespace tools::loom {

[[nodiscard]] std::expected<void, std::string> save_graph(const corundum::gameplay::dialogue::Graph &graph,
                                                          const std::filesystem::path &path);
[[nodiscard]] std::expected<void, std::string> load_graph_file(EditorState &state, const std::string &path);

/** Writes `quest` to `path`. A quest the quest validator rejects isn't written, and the error is the validator's
 *  first message.
 */
[[nodiscard]] std::expected<void, std::string> save_quest_file(const corundum::gameplay::quest::Quest &quest,
                                                               const std::filesystem::path &path);
[[nodiscard]] std::expected<void, std::string> load_quest_file(EditorState &state, const std::string &path);

[[nodiscard]] std::expected<void, std::string> save_item_file_doc(std::span<const corundum::gameplay::item::Item> items,
                                                                  corundum::gameplay::item::ItemCategory category,
                                                                  const std::filesystem::path &path);
[[nodiscard]] std::expected<void, std::string> load_item_file_doc(EditorState &state, const std::string &path);

[[nodiscard]] std::expected<void, std::string> load_file(EditorState &state, const std::string &path);

/** Writes the open document to `state.file_path`. An empty path is an error that says to use Save As. */
[[nodiscard]] std::expected<void, std::string> save_file(const EditorState &state);

/** Writes the open document to `path`, renamed after the file: a dialogue's or quest's id becomes `path`'s stem.
 *  An item batch has no id and is written as it is.
 *
 *  @post On success, a dialogue or quest has the new id, `state.file_path` is `path`, and a changed id is the newest
 *        undo step. On failure, `state` is unchanged.
 */
[[nodiscard]] std::expected<void, std::string> save_file_as(EditorState &state, const std::filesystem::path &path);

[[nodiscard]] std::string default_doc_name(const EditorState &state);
[[nodiscard]] std::string app_title(const EditorState &state);

} // namespace tools::loom
