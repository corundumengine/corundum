// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <imgui.h>
#include <optional>
#include <string>
#include <string_view>

// Text fields that hand an edit back only once the user finishes it. Each frame they show the text the caller
// passes in, so the caller's model stays the one copy of the value, and the returned text is the whole edit,
// however long. The caller applies it, so it decides where the undo checkpoint goes.
namespace corundum::toolkit::widgets {

/** A one-line text field showing `shown`. It returns the edited text in the frame the user commits it.
 *
 *  An edit commits on Enter, Tab or losing focus, and only when the text changed; Escape reverts it.
 *  @param label Visible label and the field's ID; add `##suffix` to tell repeated labels apart.
 *  @param shown The text to display: the model's value, or a rejected edit the caller keeps showing.
 *  @return The edited text in the commit frame; std::nullopt in every other frame.
 */
[[nodiscard]] std::optional<std::string> edit_text(const char *label, std::string_view shown);

/** A multi-line text box `size_px` in size, showing `shown`. It commits like `edit_text`, except that Enter starts
 *  a new line, so an edit commits on Tab or losing focus.
 *  @param size_px Width and height in pixels, as ImGui::InputTextMultiline reads them: 0 picks a default.
 */
[[nodiscard]] std::optional<std::string> edit_multiline_text(const char *label, std::string_view shown, ImVec2 size_px);

} // namespace corundum::toolkit::widgets
