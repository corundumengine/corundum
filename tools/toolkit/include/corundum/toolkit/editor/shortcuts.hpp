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
 *        instead of undoing the document, and Ctrl+N can't replace the document mid-edit.
 */
inline void process_shortcuts(const ShortcutMap &map) {
  if (ImGui::GetIO().WantTextInput)
    return;
  for (const auto &[chord, action] : map) {
    if (ImGui::IsKeyChordPressed(chord)) {
      action();
      break;
    }
  }
}

} // namespace corundum::toolkit::editor
