// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <flat_map>
#include <functional>
#include <imgui.h>

namespace corundum::toolkit::editor {

/** A shortcut action bound to a chord. */
using ShortcutAction = std::function<void()>;

/** Map of key chords to actions, checked by process_shortcuts() each frame. */
using ShortcutMap = std::flat_map<ImGuiKeyChord, ShortcutAction>;

/** Fires the action of the first chord in `map` pressed this frame.
 *
 *  @note Does nothing while a text field has keyboard focus, so Ctrl+Z edits the field's text
 *        instead of undoing the document, and Ctrl+N can't replace the document mid-edit. Also
 *        does nothing while any popup is open (a menu, a file browser, a modal), so a shortcut
 *        can't act on the document behind a dialog or replace the dialog with another.
 */
inline void process_shortcuts(const ShortcutMap &map) {
  const bool text_field_focused = ImGui::GetIO().WantTextInput;
  const bool any_popup_open = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
  if (text_field_focused || any_popup_open)
    return;
  for (const auto &[chord, action] : map) {
    if (ImGui::IsKeyChordPressed(chord)) {
      action();
      break;
    }
  }
}

} // namespace corundum::toolkit::editor
