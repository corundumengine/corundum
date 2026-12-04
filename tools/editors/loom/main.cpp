// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "actions.hpp"
#include "editor_state.hpp"
#include "file_io.hpp"
#include "layout.hpp"
#include "render_graph.hpp"
#include "render_inspector.hpp"
#include "render_item_editor.hpp"
#include "render_node_list.hpp"
#include "render_quest_editor.hpp"
#include "shortcuts.hpp"
#include "validate_quest_refs.hpp"
#include <corundum/gameplay/item/item.hpp>

#include <algorithm>
#include <corundum/core/content_source.hpp>
#include <corundum/gameplay/dialogue/dialogue.hpp>
#include <corundum/toolkit/editor/shortcuts.hpp>
#include <corundum/toolkit/host/tool_config.hpp>
#include <corundum/toolkit/host/tool_host.hpp>
#include <corundum/toolkit/widgets/file_browser.hpp>
#include <corundum/toolkit/widgets/fonts.hpp>
#include <corundum/toolkit/widgets/imgui_packing.hpp>
#include <corundum/toolkit/widgets/scoped.hpp>
#include <corundum/toolkit/widgets/ui_theme.hpp>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <format>
#include <imgui.h>
#include <print>
#include <string>
#include <utility>

using corundum::toolkit::editor::process_shortcuts;
using corundum::toolkit::editor::ShortcutMap;
using corundum::toolkit::host::ToolHost;
using corundum::toolkit::widgets::apply_default_theme;
using corundum::toolkit::widgets::imgui_flags;
using corundum::toolkit::widgets::load_theme;
using corundum::toolkit::widgets::load_tool_fonts;
using corundum::toolkit::widgets::ScopedFixedWindow;
using corundum::toolkit::widgets::ScopedMenu;
using corundum::toolkit::widgets::ScopedPopupModal;
using corundum::toolkit::widgets::ScopedWindowMenuBar;
using corundum::toolkit::widgets::ThemeColors;
using tools::loom::action_open;
using tools::loom::action_save;
using tools::loom::action_save_as;
using tools::loom::app_title;
using tools::loom::DocumentKind;
using tools::loom::EditorState;
using tools::loom::k_default_window_h;
using tools::loom::k_default_window_w;
using tools::loom::ToastState;

namespace {

void new_dialogue(EditorState &state) {
  state.doc_type_ = DocumentKind::Dialogue;
  state.graph = {};
  state.graph.graph_id = "untitled_dialogue";
  state.quest_doc_ = {};
  state.layout.clear();
  state.file_path.clear();
  state.selected_node = -1;
  state.selected_stage_ = -1;
  state.last_scroll_target_ = -1;
  state.inspector_open = false;
  state.dirty = false;
  state.reset_undo_history();
}

void new_quest(EditorState &state) {
  state.doc_type_ = DocumentKind::Quest;
  state.graph = {};
  state.quest_doc_ = {};
  state.quest_doc_.quest_id = "untitled_quest";
  state.layout.clear();
  state.file_path.clear();
  state.selected_node = -1;
  state.selected_stage_ = -1;
  state.inspector_open = false;
  state.dirty = false;
  state.reset_undo_history();
}

void new_item(EditorState &state) {
  state.doc_type_ = DocumentKind::Item;
  state.graph = {};
  state.quest_doc_ = {};
  state.item_doc_.clear();
  state.item_category_ = corundum::gameplay::item::ItemCategory::Misc;
  state.item_doc_.emplace_back();
  state.layout.clear();
  state.file_path.clear();
  state.selected_node = -1;
  state.selected_stage_ = -1;
  state.selected_item_ = 0;
  state.inspector_open = false;
  state.dirty = false;
  state.reset_undo_history();
}

constexpr ImVec4 k_toast_background{180.f / 255.f, 40.f / 255.f, 40.f / 255.f, 220.f / 255.f};

constexpr float k_toast_height = 36.f;

void render_new_menu(EditorState &state, ToolHost &host) {
  const ScopedMenu new_menu{"New"};
  if (!new_menu)
    return;
  if (ImGui::MenuItem("Dialogue Graph", "Ctrl+N")) {
    new_dialogue(state);
    host.set_title(app_title(state));
  }
  if (ImGui::MenuItem("Quest", "Ctrl+Shift+N")) {
    new_quest(state);
    host.set_title(app_title(state));
  }
  if (ImGui::MenuItem("Item Batch")) {
    new_item(state);
    host.set_title(app_title(state));
  }
}

/** Saves the open document and clears the dirty flag, or shows why the save failed in the toast. */
bool save_or_report(EditorState &state) {
  const auto result = save_file(state);
  if (!result) {
    state.toast.show(std::format("[Loom] Save error: {}", result.error()));
    return false;
  }
  state.dirty = false;
  return true;
}

void render_menu_bar(EditorState &state, ToolHost &host, bool &running) {
  const ScopedWindowMenuBar menu_bar{};
  if (!menu_bar)
    return;
  const ScopedMenu file_menu{"File"};
  if (!file_menu)
    return;

  render_new_menu(state, host);
  if (ImGui::MenuItem("Open...", "Ctrl+O"))
    action_open(state);
  ImGui::Separator();
  if (ImGui::MenuItem("Save", "Ctrl+S", /*selected=*/false, /*enabled=*/!state.file_path.empty() || state.dirty))
    action_save(state, host);
  if (ImGui::MenuItem("Save As...", "Ctrl+Shift+S"))
    action_save_as(state);
  ImGui::Separator();
  if (ImGui::MenuItem("Quit", "Ctrl+Q")) {
    if (state.dirty)
      state.popups.show_close_confirm = true;
    else
      running = false;
  }
}

/** Saves to, or opens, the path a file browser returned this frame. */
void apply_file_browser_picks(EditorState &state, ToolHost &host) {
  if (auto picked = corundum::toolkit::widgets::render_browser(state.popups.save_browser)) {
    state.file_path = *picked;
    const std::string stem = state.file_path.stem().string();
    if (state.doc_type_ == DocumentKind::Quest) {
      state.quest_doc_.quest_id = stem;
    } else if (state.doc_type_ == DocumentKind::Dialogue) {
      state.graph.graph_id = stem;
    }
    if (save_or_report(state))
      host.set_title(app_title(state));
  }

  if (auto picked = corundum::toolkit::widgets::render_browser(state.popups.open_browser)) {
    auto result = load_file(state, picked->string());
    if (result) {
      host.set_title(app_title(state));
    } else {
      state.toast.show(std::format("[Loom] Load error: {}", result.error()));
    }
  }
}

/** The save-before-quitting prompt that Quit opens when the document has unsaved changes. */
void render_unsaved_changes_modal(EditorState &state, bool &running) {
  if (state.popups.show_close_confirm) {
    ImGui::OpenPopup("Unsaved Changes");
    state.popups.show_close_confirm = false;
  }
  const ScopedPopupModal unsaved_changes_modal{"Unsaved Changes"};
  if (!unsaved_changes_modal)
    return;

  ImGui::TextUnformatted("You have unsaved changes. Save before closing?");
  if (ImGui::Button("Save")) {
    const bool saved = save_or_report(state);
    if (saved) {
      ImGui::CloseCurrentPopup();
      running = false;
    }
  }
  ImGui::SameLine();
  if (ImGui::Button("Don't Save")) {
    ImGui::CloseCurrentPopup();
    running = false;
  }
  ImGui::SameLine();
  if (ImGui::Button("Cancel")) {
    ImGui::CloseCurrentPopup();
  }
}

/** The list of problems a save found in the graph, with Save Anyway and Cancel. */
void render_validation_modal(EditorState &state, ToolHost &host) {
  if (state.show_validation_modal_) {
    ImGui::OpenPopup("Validation Errors");
    state.show_validation_modal_ = false;
  }
  const ScopedPopupModal validation_modal{"Validation Errors"};
  if (!validation_modal)
    return;

  ImGui::TextUnformatted("The graph has the following issues:");
  ImGui::Separator();
  for (const auto &err : state.validation_errors_) {
    ImGui::Bullet();
    ImGui::SameLine();
    ImGui::TextUnformatted(err.c_str());
  }
  ImGui::Separator();
  if (ImGui::Button("Save Anyway")) {
    if (save_or_report(state)) {
      host.set_title(app_title(state));
      ImGui::CloseCurrentPopup();
    }
    state.validation_errors_.clear();
  }
  ImGui::SameLine();
  if (ImGui::Button("Cancel")) {
    state.validation_errors_.clear();
    ImGui::CloseCurrentPopup();
  }
}

/** A draggable vertical bar that resizes `width_px` from horizontal mouse drag, clamped to the two bounds. */
void render_width_splitter(const char *id, float &width_px, float min_width_px, float max_width_px) {
  ImGui::SameLine();
  ImGui::InvisibleButton(id, {4.f, ImGui::GetContentRegionAvail().y});
  if (ImGui::IsItemActive())
    width_px = std::clamp(width_px + ImGui::GetIO().MouseDelta.x, min_width_px, max_width_px);
  if (ImGui::IsItemHovered())
    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
}

/** Node list, graph and inspector side by side, with a splitter after the node list and before the inspector. */
void render_dialogue_layout(EditorState &state) {
  const ImVec2 root_avail = ImGui::GetContentRegionAvail();
  state.graph_width_ = root_avail.x - state.node_list_width_ - (state.inspector_open ? state.inspector_width_ : 0.f);

  render_node_list(state);
  render_width_splitter("##splitter_nl", state.node_list_width_, 160.f, 500.f);
  render_graph(state);

  if (!state.inspector_open)
    return;

  // TODO(backwards-splitter): dragging right widens the inspector, so the bar moves against the mouse.
  render_width_splitter("##splitter_right", state.inspector_width_, 200.f, 800.f);
  ImGui::SameLine();
  render_inspector(state, state.inspector_width_);
}

void render_document(EditorState &state) {
  switch (state.doc_type_) {
    case DocumentKind::Dialogue: render_dialogue_layout(state); break;
    case DocumentKind::Quest: render_quest_editor(state); break;
    case DocumentKind::Item: render_item_editor(state); break;
  }
}

/** The full-screen backdrop that holds the menu bar, the file browsers, the modals and the open document. */
void render_root_window(EditorState &state, ToolHost &host, bool &running) {
  const ImGuiViewport *viewport = ImGui::GetMainViewport();
  const ScopedFixedWindow root_window{
      "##root",
      {.position = viewport->WorkPos, .size = viewport->WorkSize},
      {},
      imgui_flags({ImGuiWindowFlags_MenuBar, ImGuiWindowFlags_NoScrollbar, ImGuiWindowFlags_NoBringToFrontOnFocus})};

  render_menu_bar(state, host, running);
  apply_file_browser_picks(state, host);
  render_unsaved_changes_modal(state, running);
  render_validation_modal(state, host);
  render_document(state);
}

/** The message bar along the bottom of the screen while a toast is showing. Counts the toast's frames down. */
void render_toast(ToastState &toast) {
  if (toast.frames_remaining <= 0)
    return;
  toast.frames_remaining--;

  const ImGuiViewport *viewport = ImGui::GetMainViewport();
  const ImVec2 top_left{viewport->WorkPos.x, viewport->WorkPos.y + viewport->WorkSize.y - k_toast_height};
  const ScopedFixedWindow toast_bar{"##toast",
                                    {.position = top_left, .size = {viewport->WorkSize.x, k_toast_height}},
                                    {.background = k_toast_background, .padding_px = ImGui::GetStyle().WindowPadding},
                                    imgui_flags({ImGuiWindowFlags_NoScrollbar, ImGuiWindowFlags_NoInputs})};
  ImGui::TextUnformatted(toast.message.c_str());
}

} // namespace

// NOLINTNEXTLINE(readability-function-size, readability-function-cognitive-complexity)
int main(int argc, char *argv[]) {
  if (argc > 2) {
    std::println(stderr, "Usage: loom [file.json]");
    std::println(stderr, "  Run from the project root directory.");
    return 1;
  }

  auto config_result = corundum::toolkit::host::load_tool_config({argv, static_cast<std::size_t>(argc)});
  if (!config_result) {
    std::println(stderr, "[Loom] FATAL: {}", config_result.error());
    return 1;
  }
  const corundum::toolkit::host::ToolConfig config = std::move(*config_result);

  EditorState state;

  if (!config.quests_dir.empty() && std::filesystem::is_directory(config.quests_dir)) {
    [[maybe_unused]] const auto quest_count =
        state.quest_registry.load_all(corundum::core::DirectoryContentSource{}, config.quests_dir.string());
    state.quests_loaded_ = true;
  }

  if (!config.dialogue_dir.empty() && std::filesystem::is_directory(config.dialogue_dir)) {
    [[maybe_unused]] const auto graph_count =
        state.graph_registry_.load_all(corundum::core::DirectoryContentSource{}, config.dialogue_dir.string());
    state.graphs_loaded_ = true;
  }

  if (argc == 2) {
    auto load_result = load_file(state, argv[1]);
    if (!load_result) {
      std::println(stderr, "[Loom] FATAL: {}", load_result.error());
      return 1;
    }
    if (state.doc_type_ == DocumentKind::Dialogue && state.quests_loaded_) {
      const auto errors = validate_quest_refs(state);
      if (!errors.empty()) {
        state.toast.show(
            std::format("Quest validation: {} warning(s) — check quest references in dialogue actions", errors.size()));
      }
    }
  } else {
    new_dialogue(state);
  }

  const std::string title = app_title(state);

  auto host_result = corundum::toolkit::host::ToolHost::create({
      .width = static_cast<int>(k_default_window_w),
      .height = static_cast<int>(k_default_window_h),
      .title = title,
  });
  if (!host_result) {
    std::println(stderr, "[Loom] FATAL: {}", host_result.error());
    return 1;
  }
  auto host = std::move(*host_result);

  [[maybe_unused]] const auto _ = load_tool_fonts(config);

  ThemeColors theme = apply_default_theme();
  if (!config.theme_path.empty()) {
    if (auto t = load_theme(config.theme_path.string()))
      theme = *t;
    else
      state.toast.show(std::format("[Loom] Theme load failed: {} — using fallback", t.error()));
  }

  bool running = true;

  ShortcutMap shortcuts;
  build_shortcuts(shortcuts, state, *host, running);

  host->run([&] {
    if (!running) {
      host->request_close();
      return;
    }

    render_root_window(state, *host, running);
    render_toast(state.toast);
    process_shortcuts(shortcuts);
  });

  return 0;
}
