// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include "actions.hpp"
#include "editor_state.hpp"
#include "file_io.hpp"
#include "layout.hpp"
#include "panel_limits.hpp"
#include "render_graph.hpp"
#include "render_inspector.hpp"
#include "render_item_editor.hpp"
#include "render_node_list.hpp"
#include "render_quest_editor.hpp"
#include "shortcuts.hpp"
#include "validate_quest_refs.hpp"

#include <corundum/core/content_source.hpp>
#include <corundum/gameplay/dialogue/dialogue.hpp>
#include <corundum/toolkit/editor/shortcuts.hpp>
#include <corundum/toolkit/host/tool_config.hpp>
#include <corundum/toolkit/host/tool_host.hpp>
#include <corundum/toolkit/widgets/dialog.hpp>
#include <corundum/toolkit/widgets/file_browser.hpp>
#include <corundum/toolkit/widgets/fonts.hpp>
#include <corundum/toolkit/widgets/imgui_packing.hpp>
#include <corundum/toolkit/widgets/scoped.hpp>
#include <corundum/toolkit/widgets/splitter.hpp>
#include <corundum/toolkit/widgets/ui_theme.hpp>
#include <cstdio>
#include <cstring>
#include <expected>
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
using corundum::toolkit::widgets::dialog_buttons;
using corundum::toolkit::widgets::DialogChoice;
using corundum::toolkit::widgets::imgui_flags;
using corundum::toolkit::widgets::load_theme;
using corundum::toolkit::widgets::load_tool_fonts;
using corundum::toolkit::widgets::ScopedFixedWindow;
using corundum::toolkit::widgets::ScopedMenu;
using corundum::toolkit::widgets::ScopedPopupModal;
using corundum::toolkit::widgets::ScopedWindowMenuBar;
using corundum::toolkit::widgets::SplitterLimits;
using corundum::toolkit::widgets::SplitterTarget;
using corundum::toolkit::widgets::ThemeColors;
using corundum::toolkit::widgets::vertical_splitter;
using tools::loom::action_open;
using tools::loom::action_save;
using tools::loom::action_save_as;
using tools::loom::app_title;
using tools::loom::DocumentKind;
using tools::loom::EditorState;
using tools::loom::k_default_window_h;
using tools::loom::k_default_window_w;
using tools::loom::k_node_list_width_limits;
using tools::loom::request_new_document;
using tools::loom::request_quit;
using tools::loom::start_new_document;
using tools::loom::start_untitled_document;
using tools::loom::ToastState;

namespace {

constexpr SplitterLimits k_inspector_width_limits{.max_px = 800.f, .min_px = 200.f};

constexpr float k_toast_height = 36.f;

void render_new_menu(EditorState &state, ToolHost &host) {
  const ScopedMenu new_menu{"New"};
  if (!new_menu)
    return;
  if (ImGui::MenuItem("Dialogue Graph", "Ctrl+N"))
    request_new_document(state, host, DocumentKind::Dialogue);
  if (ImGui::MenuItem("Quest", "Ctrl+Shift+N"))
    request_new_document(state, host, DocumentKind::Quest);
  if (ImGui::MenuItem("Item Batch"))
    request_new_document(state, host, DocumentKind::Item);
}

/** Clears the dirty flag after a save that succeeded, or shows why the save failed in the toast.
 *
 *  @return True when the save succeeded.
 */
bool report_save(EditorState &state, const std::expected<void, std::string> &written) {
  if (written) {
    state.dirty = false;
    return true;
  }
  state.toast.show(std::format("[Loom] Save error: {}", written.error()));
  return false;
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
  if (ImGui::MenuItem("Quit", "Ctrl+Q"))
    request_quit(state, running);
}

/** Replaces the open document with the file at `path`, or shows why it couldn't load in the toast. */
void open_document(EditorState &state, ToolHost &host, const std::filesystem::path &path) {
  if (const auto loaded = load_file(state, path.string()); !loaded) {
    state.toast.show(std::format("[Loom] Load error: {}", loaded.error()));
    return;
  }
  host.set_title(app_title(state));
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
    const bool saved = report_save(state, save_file(state));
    if (saved)
      host.set_title(app_title(state));
  }

  auto picked = corundum::toolkit::widgets::render_browser(state.popups.open_browser);
  if (!picked)
    return;
  if (state.dirty) {
    state.popups.pending_open_path = *picked;
    state.popups.show_open_confirm = true;
    return;
  }
  open_document(state, host, *picked);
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
  const DialogChoice choice = dialog_buttons({.alternative = "Don't Save", .confirm = "Save"});
  if (choice == DialogChoice::None)
    return;
  if (choice == DialogChoice::Confirm) {
    const bool saved = report_save(state, save_file(state));
    if (!saved)
      return;
  }
  ImGui::CloseCurrentPopup();
  if (choice != DialogChoice::Cancel)
    running = false;
}

/** Draws one Unsaved Changes prompt, opening it when `requested` is set, and returns whether the user chose to
 *  discard. A dismissed or cancelled prompt returns false.
 */
bool render_discard_confirm(bool &requested, const char *popup_id, const char *prompt, const char *discard_label) {
  if (requested) {
    ImGui::OpenPopup(popup_id);
    requested = false;
  }
  const ScopedPopupModal confirm{popup_id};
  if (!confirm)
    return false;

  ImGui::TextUnformatted(prompt);
  const DialogChoice choice = dialog_buttons({.confirm = discard_label});
  if (choice == DialogChoice::None)
    return false;
  ImGui::CloseCurrentPopup();
  return choice == DialogChoice::Confirm;
}

/** Asks before New discards unsaved changes. */
void render_new_confirm_modal(EditorState &state, ToolHost &host) {
  const bool discarded = render_discard_confirm(
      state.popups.show_new_confirm, "Unsaved Changes##new",
      "This document has unsaved changes. Start a new document anyway and discard them?", "Discard & New");
  if (discarded)
    start_untitled_document(state, host, state.popups.pending_new_kind);
}

/** Asks before Open discards unsaved changes. */
void render_open_confirm_modal(EditorState &state, ToolHost &host) {
  const bool discarded = render_discard_confirm(
      state.popups.show_open_confirm, "Unsaved Changes##open",
      "This document has unsaved changes. Open the new file anyway and discard them?", "Discard & Open");
  if (discarded)
    open_document(state, host, state.popups.pending_open_path);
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
  const DialogChoice choice = dialog_buttons({.confirm = "Save Anyway"});
  if (choice == DialogChoice::None)
    return;
  if (choice == DialogChoice::Confirm) {
    const bool saved = report_save(state, save_file(state));
    if (!saved)
      return;
    host.set_title(app_title(state));
  }
  state.validation_errors_.clear();
  ImGui::CloseCurrentPopup();
}

/** Node list, graph and inspector side by side, with a splitter after the node list and before the inspector. */
void render_dialogue_layout(EditorState &state, const ThemeColors &theme) {
  const ImVec2 root_avail = ImGui::GetContentRegionAvail();
  state.graph_width_ = root_avail.x - state.node_list_width_ - (state.inspector_open ? state.inspector_width_ : 0.f);

  render_node_list(state);
  ImGui::SameLine();
  state.node_list_width_ =
      vertical_splitter("##splitter_nl", state.node_list_width_, SplitterTarget::LeftPanel, k_node_list_width_limits);
  render_graph(state);

  if (!state.inspector_open)
    return;

  ImGui::SameLine();
  state.inspector_width_ = vertical_splitter("##splitter_right", state.inspector_width_, SplitterTarget::RightPanel,
                                             k_inspector_width_limits);
  ImGui::SameLine();
  render_inspector(state, theme, state.inspector_width_);
}

void render_document(EditorState &state, const ThemeColors &theme) {
  switch (state.doc_type_) {
    case DocumentKind::Dialogue: render_dialogue_layout(state, theme); break;
    case DocumentKind::Quest: render_quest_editor(state, theme); break;
    case DocumentKind::Item: render_item_editor(state, theme); break;
  }
}

/** The full-screen backdrop that holds the menu bar, the file browsers, the modals and the open document. */
void render_root_window(EditorState &state, ToolHost &host, const ThemeColors &theme, bool &running) {
  const ImGuiViewport *viewport = ImGui::GetMainViewport();
  const ScopedFixedWindow root_window{
      "##root",
      {.position = viewport->WorkPos, .size = viewport->WorkSize},
      {},
      imgui_flags({ImGuiWindowFlags_MenuBar, ImGuiWindowFlags_NoScrollbar, ImGuiWindowFlags_NoBringToFrontOnFocus})};

  render_menu_bar(state, host, running);
  apply_file_browser_picks(state, host);
  render_unsaved_changes_modal(state, running);
  render_new_confirm_modal(state, host);
  render_open_confirm_modal(state, host);
  render_validation_modal(state, host);
  render_document(state, theme);
}

/** The message bar along the bottom of the screen while a toast is showing. Counts the toast's frames down. */
void render_toast(ToastState &toast, const ThemeColors &theme) {
  if (toast.frames_remaining <= 0)
    return;
  toast.frames_remaining--;

  const ImGuiViewport *viewport = ImGui::GetMainViewport();
  const ImVec2 top_left{viewport->WorkPos.x, viewport->WorkPos.y + viewport->WorkSize.y - k_toast_height};
  const ScopedFixedWindow toast_bar{"##toast",
                                    {.position = top_left, .size = {viewport->WorkSize.x, k_toast_height}},
                                    {.background = theme.chrome.toast, .padding_px = ImGui::GetStyle().WindowPadding},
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
    start_new_document(state, DocumentKind::Dialogue);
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
    if (host->take_close_request())
      request_quit(state, running);

    if (!running) {
      host->request_close();
      return;
    }

    render_root_window(state, *host, theme, running);
    render_toast(state.toast, theme);
    process_shortcuts(shortcuts);
  });

  return 0;
}
