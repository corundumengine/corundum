// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <string_view>

// Unformatted stand-ins for ImGui's printf-style text calls, which are C varargs. Format the text
// with std::format first, then draw it with these.
namespace corundum::toolkit::widgets {

/** Draws `text` in the style's disabled-text colour, as ImGui::TextDisabled does. */
void text_disabled(std::string_view text);

/** Shows `text` in a tooltip at the mouse this frame, as ImGui::SetTooltip does. Call it while the item
 *  it explains is hovered.
 */
void show_tooltip(std::string_view text);

} // namespace corundum::toolkit::widgets
