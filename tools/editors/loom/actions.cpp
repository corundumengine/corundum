// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "actions.hpp"
#include "editor_state.hpp"
#include "file_io.hpp"
#include <corundum/gameplay/dialogue/dialogue.hpp>
#include <corundum/gameplay/item/item.hpp>
#include <corundum/toolkit/host/tool_host.hpp>
#include <corundum/toolkit/widgets/file_browser.hpp>
#include <filesystem>
#include <format>
#include <utility>

namespace tools::loom {

namespace {

/** Seeds a fresh document of `kind`: an id for a graph or quest, one blank item for a batch. */
void seed_new_document(EditorState &state, DocumentKind kind) {
  switch (kind) {
    case DocumentKind::Dialogue: state.graph.graph_id = "untitled_dialogue"; return;
    case DocumentKind::Quest: state.quest_doc_.quest_id = "untitled_quest"; return;
    case DocumentKind::Item:
      state.item_category_ = corundum::gameplay::item::ItemCategory::Misc;
      state.item_doc_.emplace_back();
      state.selected_item_ = 0;
      return;
  }
}

} // namespace

void action_save_as(EditorState &state) {
  const auto start = state.file_path.empty() ? std::filesystem::current_path() : state.file_path.parent_path();
  corundum::toolkit::widgets::open_browser(
      state.popups.save_browser, "Save As", start,
      corundum::toolkit::widgets::SaveRequest{.default_name = default_doc_name(state), .extension = "json"});
}

void action_open(EditorState &state) {
  const auto start = state.file_path.empty() ? std::filesystem::current_path() : state.file_path.parent_path();
  corundum::toolkit::widgets::open_browser(state.popups.open_browser, "Open", start,
                                           corundum::toolkit::widgets::OpenRequest{.extensions = {"json"}});
}

void action_save(EditorState &state, corundum::toolkit::host::ToolHost &host) {
  if (state.file_path.empty()) {
    action_save_as(state);
    return;
  }

  if (state.doc_type_ == DocumentKind::Dialogue) {
    auto errors = corundum::gameplay::dialogue::validate_graph(state.graph);
    if (!errors.empty()) {
      state.validation_errors_ = std::move(errors);
      state.show_validation_modal_ = true;
      return;
    }
  }

  auto result = save_file(state);
  if (result) {
    state.dirty = false;
    host.set_title(app_title(state));
  } else {
    state.toast.show(std::format("[Loom] Save error: {}", result.error()));
  }
}

void start_new_document(EditorState &state, DocumentKind kind) {
  state.doc_type_ = kind;
  state.graph = {};
  state.quest_doc_ = {};
  state.item_doc_.clear();
  state.layout.clear();
  state.file_path.clear();
  state.selected_node = -1;
  state.selected_stage_ = -1;
  state.selected_item_ = -1;
  state.last_scroll_target_ = -1;
  state.inspector_open = false;
  seed_new_document(state, kind);
  state.dirty = false;
  state.reset_undo_history();
}

void start_untitled_document(EditorState &state, corundum::toolkit::host::ToolHost &host, DocumentKind kind) {
  start_new_document(state, kind);
  host.set_title(app_title(state));
}

void request_new_document(EditorState &state, corundum::toolkit::host::ToolHost &host, DocumentKind kind) {
  if (state.dirty) {
    state.popups.pending_new_kind = kind;
    state.popups.show_new_confirm = true;
    return;
  }
  start_untitled_document(state, host, kind);
}

void request_quit(EditorState &state, bool &running) {
  if (state.dirty) {
    state.popups.show_close_confirm = true;
    return;
  }
  running = false;
}

} // namespace tools::loom
