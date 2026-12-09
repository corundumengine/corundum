// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <corundum/gameplay/dialogue/dialogue.hpp>
#include <corundum/gameplay/dialogue/registry.hpp>
#include <corundum/gameplay/item/item.hpp>
#include <corundum/gameplay/quest/quest.hpp>
#include <corundum/gameplay/quest/registry.hpp>
#include <corundum/toolkit/editor/canvas_controller.hpp>
#include <corundum/toolkit/editor/undo.hpp>
#include <corundum/toolkit/widgets/file_browser.hpp>
#include <corundum/toolkit/widgets/form.hpp>

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Loom, the narrative editor: dialogue graphs, quests and items, one document at a time
// (DocumentKind). EditorState holds the session, and main.cpp runs it inside a ToolHost. The
// render_*.cpp files draw the panels, actions.cpp holds the menu commands (open, save), and
// file_io.cpp loads and saves through the engine's dialogue, quest and item loaders and
// serializers.
namespace tools::loom {

enum class DocumentKind : uint8_t { Dialogue, Quest, Item };

inline constexpr float k_min_scale = 0.25f;
inline constexpr float k_max_scale = 2.0f;

struct NodeLayout {
  int layer = 0;
  float x = 0.f;
  float y = 0.f;
};

struct PopupState {
  corundum::toolkit::widgets::FileBrowserState save_browser;
  corundum::toolkit::widgets::FileBrowserState open_browser;
  bool show_close_confirm = false;

  /** The kind the Unsaved Changes##new dialog starts if the user discards; set together with `show_new_confirm`. */
  DocumentKind pending_new_kind = DocumentKind::Dialogue;

  /** The file the Unsaved Changes##open dialog opens if the user discards; set together with `show_open_confirm`. */
  std::filesystem::path pending_open_path;

  bool show_new_confirm = false;

  bool show_open_confirm = false;
};

/** Pending (uncommitted) condition text for one edit field.
 *
 *  When a condition fails to compile the raw text is kept here so the buffer
 *  survives the frame-boundary re-seed, and the error is shown inline under
 *  the field. `owner` is the choice/objective index the pending edit belongs
 *  to, so switching fields re-syncs the buffer from the committed source.
 */
struct CondEditState {
  bool active = false;
  int owner = -1;
  std::string error;
  std::string text;
};

/** The inspector's scratch input: text typed into add-fields before their button is pressed, and the quick-add
 *  picks. None of it is part of the document.
 */
struct InspectorState {
  std::string action_text;

  std::string meta_key_text;

  std::string meta_value_text;

  int quick_quest_idx = 0;
  int quick_action_type = 0;
  int quick_stage_idx = 0;
  int quick_cond_type = 0;
  int quick_cond_stage_idx = 0;
  int quick_graph_idx = 0;
  std::string quick_divert_node_text;

  /** Choice-edge condition field in the inspector. */
  CondEditState choice_cond_edit;

  /** Objective done_condition field in the quest editor. */
  CondEditState objective_cond_edit;
};

struct DocSnapshot {
  corundum::gameplay::dialogue::Graph graph;
  corundum::gameplay::quest::Quest quest;
  std::vector<corundum::gameplay::item::Item> item_doc;
  DocumentKind doc_type = DocumentKind::Dialogue;
  int selected_node = -1;
  int selected_stage = -1;
  int selected_item = -1;
};

struct ToastState {
  std::string message;
  int frames_remaining = 0;

  void show(std::string msg) {
    message = std::move(msg);
    frames_remaining = 180;
  }
};

struct EditorState {
  std::filesystem::path file_path;
  bool dirty = false;

  DocumentKind doc_type_ = DocumentKind::Dialogue;

  corundum::gameplay::dialogue::Graph graph;
  corundum::gameplay::quest::Quest quest_doc_;
  std::vector<corundum::gameplay::item::Item> item_doc_;
  corundum::gameplay::item::ItemCategory item_category_ = corundum::gameplay::item::ItemCategory::Misc;

  int selected_node = -1;
  int selected_stage_ = -1;
  int selected_item_ = -1;
  bool inspector_open = false;

  int last_scroll_target_ = -1;

  bool add_node_open = false;
  int add_node_type = 0;
  std::string add_node_id_text;

  std::vector<NodeLayout> layout;
  corundum::toolkit::editor::CanvasController canvas{k_min_scale, k_max_scale};
  corundum::gameplay::quest::Registry quest_registry;
  bool quests_loaded_ = false;
  corundum::gameplay::dialogue::Registry graph_registry_;
  bool graphs_loaded_ = false;
  PopupState popups;
  InspectorState inspector_bufs;
  ToastState toast;
  corundum::toolkit::editor::UndoStack<DocSnapshot> undo_stack;

  float node_list_width_ = 260.f;
  float inspector_width_ = 380.f;
  bool show_validation_modal_ = false;
  std::vector<std::string> validation_errors_;

  float graph_width_ = 1340.f;

  /** The open document and its selection, as one undo entry. */
  [[nodiscard]] DocSnapshot make_snapshot() const {
    return {
        .graph = graph,
        .quest = quest_doc_,
        .item_doc = item_doc_,
        .doc_type = doc_type_,
        .selected_node = selected_node,
        .selected_stage = selected_stage_,
        .selected_item = selected_item_,
    };
  }

  /** Marks the document changed and records it as an undo checkpoint. Call once per finished edit, after the change. */
  void record_edit() {
    dirty = true;
    undo_stack.push(make_snapshot());
  }

  /** Starts a new undo history at the document as it is now. Call after loading or creating a document. */
  void reset_undo_history() { undo_stack.reset(make_snapshot()); }
};

/** The text a condition field shows: the rejected edit still pending for `owner`, else the committed condition's
 *  source, else nothing. The view points into `edit` or `slot`.
 */
inline std::string_view shown_condition(const std::optional<corundum::gameplay::dialogue::CompiledExpr> &slot,
                                        const CondEditState &edit, int owner) {
  if (edit.active && edit.owner == owner)
    return edit.text;
  if (slot)
    return slot->source();
  return {};
}

/** A one-line field for a document string: a commit replaces `value` and records one undo checkpoint. */
inline void edit_text_field(const char *label, std::string &value, EditorState &state) {
  if (auto edited = corundum::toolkit::widgets::edit_text(label, value)) {
    value = std::move(*edited);
    state.record_edit();
  }
}

/** Commit a condition text edit into an optional CompiledExpr slot.
 *
 *  Empty text clears the condition; valid text compiles and stores it; a
 *  malformed expression keeps the raw text in `edit` for inline feedback
 *  instead of committing. Only a real mutation records an undo checkpoint.
 */
inline void commit_condition(EditorState &state, std::optional<corundum::gameplay::dialogue::CompiledExpr> &slot,
                             const std::string &raw, CondEditState &edit, int owner) {
  auto compiled = corundum::gameplay::dialogue::compile(raw);
  if (!compiled) {
    edit = {.active = true, .owner = owner, .error = compiled.error().message, .text = raw};
    return;
  }
  if (raw.empty())
    slot.reset();
  else
    slot = std::move(*compiled);
  edit = {};
  state.record_edit();
}

} // namespace tools::loom
