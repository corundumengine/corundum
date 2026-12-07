// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include "editor_state.hpp"
#include <corundum/toolkit/editor/canvas_controller.hpp>
#include <corundum/toolkit/widgets/ui_theme.hpp>

namespace tools::tilesmith {

using corundum::toolkit::editor::MouseState;

/** Process all editor input for one frame using ImGui IO.
 *
 *  Reads key and mouse state from ImGui::GetIO() and mutates `state`
 *  accordingly. Sets `running` to false when the user requests quit.
 *
 *  @pre Must be called inside an active ImGui frame (after simgui_new_frame).
 *
 *  @param state    Editor state to modify.
 *  @param mouse    Mouse button state to update.
 *  @param theme    Colour of the validation report's heading.
 *  @param running  Set to false to exit the application.
 */
void handle_input(EditorState &state, MouseState &mouse, const corundum::toolkit::widgets::ThemeColors &theme,
                  bool &running);

} // namespace tools::tilesmith
