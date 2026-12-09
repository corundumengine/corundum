// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include "editor_state.hpp"

namespace tools::spritesmith {

/** Quits at once when the sheet has no unsaved changes; otherwise asks first, through the Unsaved Changes##exit
 *  dialog the frame loop draws. Used by File > Exit, Ctrl+Q (Cmd+Q on macOS), and the window's close request.
 */
void request_exit(EditorState &state, bool &running);

/** Process all editor input for one frame using ImGui IO.
 *
 *  Reads key and mouse state from ImGui::GetIO() and mutates `state`
 *  accordingly. Sets `running` to false when the user requests quit.
 *
 *  @pre Must be called inside an active ImGui frame (after simgui_new_frame).
 *
 *  @param state    Editor state to modify.
 *  @param running  Set to false to exit the application.
 */
void handle_input(EditorState &state, bool &running);

} // namespace tools::spritesmith
