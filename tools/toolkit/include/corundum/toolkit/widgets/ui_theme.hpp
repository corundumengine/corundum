// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <cstdint>
#include <expected>
#include <imgui.h>
#include <string>
#include <string_view>

// Editor colour themes. A theme sets ImGui's style colours and gives each kind of status or
// validation text a colour. It comes from a theme JSON file (tools/toolkit/assets/editor_dark.json)
// or, when none is configured or the file fails to load, from apply_default_theme.
namespace corundum::toolkit::widgets {

/** What a run of editor text means; each role has its own colour in `ThemeColors`. */
enum class TextRole : std::uint8_t { Accent, Active, Disabled, Error, Muted, Normal, Success, Warning };

/** The colour of each `TextRole`, in the order of the theme file's `text` object. */
struct ThemeColors {
  ImVec4 text_accent{};

  ImVec4 text_active{};

  ImVec4 text_disabled{};

  ImVec4 text_error{};

  ImVec4 text_muted{};

  ImVec4 text_normal{};

  ImVec4 text_success{};

  ImVec4 text_warning{};
};

/** Sets ImGui's dark style with the built-in editor colours and rounding, and returns the matching text colours. */
[[nodiscard]] ThemeColors apply_default_theme();

/** Reads the theme JSON at `path`, applies its colours over ImGui's dark style and returns its text colours.
 *  @return The text colours, or an error naming the file when it can't be read or parsed.
 *  @note A missing colour key or a malformed hex value throws instead of returning an error; a TODO in
 *  ui_theme.cpp tracks the fix.
 */
[[nodiscard]] std::expected<ThemeColors, std::string> load_theme(const std::string &path);

[[nodiscard]] ImVec4 text_color(const ThemeColors &theme, TextRole role);

/** Draws `text`, unformatted, in `role`'s colour. */
void text_role(const ThemeColors &theme, TextRole role, std::string_view text);

} // namespace corundum::toolkit::widgets
