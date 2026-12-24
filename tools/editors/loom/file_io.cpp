// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "file_io.hpp"
#include "editor_state.hpp"
#include "graph_layout.hpp"
#include <corundum/gameplay/item/item.hpp>
#include <nlohmann/json_fwd.hpp>

#include <corundum/core/content_source.hpp>
#include <corundum/core/json_io.hpp>
#include <corundum/gameplay/dialogue/loader.hpp>
#include <corundum/gameplay/dialogue/serialize.hpp>
#include <corundum/gameplay/item/loader.hpp>
#include <corundum/gameplay/item/serialize.hpp>
#include <corundum/gameplay/quest/loader.hpp>
#include <corundum/gameplay/quest/quest.hpp>
#include <corundum/gameplay/quest/serialize.hpp>

#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <nlohmann/json.hpp>
#include <optional>
#include <span>
#include <string>
#include <utility>

namespace tools::loom {

using nlohmann::json;

std::string default_doc_name(const EditorState &state) {
  if (!state.file_path.empty())
    return state.file_path.filename().string();
  if (state.doc_type_ == DocumentKind::Quest)
    return state.quest_doc_.quest_id + ".json";
  if (state.doc_type_ == DocumentKind::Item)
    return "items.json";
  return state.graph.graph_id + ".json";
}

std::string app_title(const EditorState &state) {
  std::string t = "Loom";
  if (!state.file_path.empty()) {
    t += " :: " + state.file_path.filename().string();
  } else if (state.doc_type_ == DocumentKind::Quest) {
    t += " :: Untitled Quest";
  } else if (state.doc_type_ == DocumentKind::Item) {
    t += " :: Untitled Item Batch";
  } else {
    t += " :: Untitled Dialogue";
  }
  return t;
}

std::expected<void, std::string> save_graph(const corundum::gameplay::dialogue::Graph &graph,
                                            const std::filesystem::path &path) {
  return corundum::core::write_json(path, corundum::gameplay::dialogue::serialize(graph));
}

std::expected<void, std::string> load_graph_file(EditorState &state, const std::string &path) {
  auto result = corundum::gameplay::dialogue::Loader{}.load(corundum::core::DirectoryContentSource{}, path);
  if (!result)
    return std::unexpected(result.error());

  state.doc_type_ = DocumentKind::Dialogue;
  state.graph = std::move(*result);
  state.quest_doc_ = {};
  state.file_path = path;
  state.selected_node = -1;
  state.selected_stage_ = -1;
  state.inspector_open = false;
  state.dirty = false;
  state.last_scroll_target_ = -1;
  state.reset_undo_history();
  recompute_layout(state.graph, state.layout, state.graph_width_);
  return {};
}

std::expected<void, std::string> save_quest_file(const corundum::gameplay::quest::Quest &quest,
                                                 const std::filesystem::path &path) {
  // Never write a quest the loader would reject — the file format is a contract.
  const corundum::gameplay::quest::ValidationResult validation = corundum::gameplay::quest::validate(quest);
  if (!validation.ok())
    return std::unexpected(validation.errors.front());

  return corundum::core::write_json(path, corundum::gameplay::quest::serialize(quest));
}

std::expected<void, std::string> load_quest_file(EditorState &state, const std::string &path) {
  auto result = corundum::gameplay::quest::Loader{}.load(corundum::core::DirectoryContentSource{}, path);
  if (!result)
    return std::unexpected(result.error());

  state.doc_type_ = DocumentKind::Quest;
  state.quest_doc_ = std::move(*result);
  state.graph = {};
  state.file_path = path;
  state.selected_node = -1;
  state.selected_stage_ = -1;
  state.inspector_open = false;
  state.dirty = false;
  state.reset_undo_history();
  return {};
}

std::expected<void, std::string> save_item_file_doc(std::span<const corundum::gameplay::item::Item> items,
                                                    corundum::gameplay::item::ItemCategory category,
                                                    const std::filesystem::path &path) {
  return corundum::core::write_json(path, corundum::gameplay::item::serialize(items, category));
}

std::expected<void, std::string> load_item_file_doc(EditorState &state, const std::string &path) {
  const auto category_name = std::filesystem::path(path).parent_path().filename().string();
  const auto category = corundum::gameplay::item::category_from_dir_name(category_name);
  if (!category)
    return std::unexpected(
        std::format("'{}' is not an item category folder (expected weapons/apparel/potions/misc)", category_name));

  auto result = corundum::gameplay::item::Loader{}.load(corundum::core::DirectoryContentSource{}, path, *category);
  if (!result)
    return std::unexpected(result.error());

  state.doc_type_ = DocumentKind::Item;
  state.item_doc_ = std::move(*result);
  state.item_category_ = *category;
  state.graph = {};
  state.quest_doc_ = {};
  state.file_path = path;
  state.selected_node = -1;
  state.selected_stage_ = -1;
  state.selected_item_ = -1;
  state.inspector_open = false;
  state.dirty = false;
  state.reset_undo_history();
  return {};
}

std::expected<void, std::string> load_file(EditorState &state, const std::string &path) {
  // Open and peek at top-level "type" to determine file type
  std::ifstream f(path);
  if (!f)
    return std::unexpected(std::format("Cannot open {}", path));
  json j;
  try {
    j = json::parse(f, nullptr, true, true);
  } catch (const json::parse_error &e) {
    return std::unexpected(std::format("JSON parse error in {}: {}", path, e.what()));
  }
  f.close();

  if (j.contains("type") && j["type"] == "quest")
    return load_quest_file(state, path);
  if (j.contains("items"))
    return load_item_file_doc(state, path);
  return load_graph_file(state, path);
}

std::expected<void, std::string> save_file(const EditorState &state) {
  if (state.file_path.empty())
    return std::unexpected("No file path set. Use Save As.");
  if (state.doc_type_ == DocumentKind::Quest)
    return save_quest_file(state.quest_doc_, state.file_path);
  if (state.doc_type_ == DocumentKind::Item)
    return save_item_file_doc(state.item_doc_, state.item_category_, state.file_path);
  return save_graph(state.graph, state.file_path);
}

namespace {

/** Records a Save As rename as an undo step. Without it, every snapshot on the stack holds the old id, so Undo or
 *  Redo would put the old id back while the file path stays new.
 */
void record_rename(EditorState &state) {
  state.undo_stack.push(state.make_snapshot());
}

/** Writes a copy of the open graph whose id is `path`'s stem. The copy becomes the open graph only if the write
 *  succeeds.
 */
std::expected<void, std::string> save_graph_renamed(EditorState &state, const std::filesystem::path &path) {
  corundum::gameplay::dialogue::Graph renamed = state.graph;
  renamed.graph_id = path.stem().string();
  std::expected<void, std::string> written = save_graph(renamed, path);
  if (!written)
    return written;
  const bool id_changed = renamed.graph_id != state.graph.graph_id;
  state.graph = std::move(renamed);
  if (id_changed)
    record_rename(state);
  return written;
}

/** Writes a copy of the open quest whose id is `path`'s stem. The copy becomes the open quest only if the write
 *  succeeds.
 */
std::expected<void, std::string> save_quest_renamed(EditorState &state, const std::filesystem::path &path) {
  corundum::gameplay::quest::Quest renamed = state.quest_doc_;
  renamed.quest_id = path.stem().string();
  std::expected<void, std::string> written = save_quest_file(renamed, path);
  if (!written)
    return written;
  const bool id_changed = renamed.quest_id != state.quest_doc_.quest_id;
  state.quest_doc_ = std::move(renamed);
  if (id_changed)
    record_rename(state);
  return written;
}

/** Writes the open document to `path`, renaming a dialogue or quest after the file. An item batch has no id to
 *  rename.
 */
std::expected<void, std::string> write_renamed_document(EditorState &state, const std::filesystem::path &path) {
  switch (state.doc_type_) {
    case DocumentKind::Dialogue: return save_graph_renamed(state, path);
    case DocumentKind::Quest: return save_quest_renamed(state, path);
    case DocumentKind::Item: return save_item_file_doc(state.item_doc_, state.item_category_, path);
  }
  return std::unexpected("Unknown document kind.");
}

} // namespace

std::expected<void, std::string> save_file_as(EditorState &state, const std::filesystem::path &path) {
  std::expected<void, std::string> written = write_renamed_document(state, path);
  if (written)
    state.file_path = path;
  return written;
}

} // namespace tools::loom
