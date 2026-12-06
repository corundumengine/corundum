// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <cstdint>
#include <expected>
#include <imgui.h>
#include <string>
#include <string_view>

// Editor colour themes. A theme sets ImGui's style colours, and gives each kind of status or
// validation text and each piece of editor chrome that ImGui's style has no slot for (panel fills,
// list rows, meaningful button tints, the canvas separator, the toast) a colour. It comes from a
// theme JSON file (tools/toolkit/assets/editor_dark.json) or, when none is configured or the file
// fails to load, from apply_default_theme.
namespace corundum::toolkit::widgets {

/** What a run of editor text means; each role has its own colour in `TextColors`. */
enum class TextRole : std::uint8_t { Accent, Active, Disabled, Error, Muted, Normal, Success, Warning };

/** The colour of each `TextRole`, keyed as in the theme file's `text` object, except `normal`: that is the style's
 *  own text colour, the file's `colors.text`.
 */
struct TextColors {
  ImVec4 accent{};

  ImVec4 active{};

  ImVec4 disabled{};

  ImVec4 error{};

  ImVec4 muted{};

  ImVec4 normal{};

  ImVec4 success{};

  ImVec4 warning{};
};

/** Button fills that say what a button does or holds. */
struct ButtonColors {
  /** A stopping or destructive action, such as Stop while recording. */
  ImVec4 danger{};

  /** A small button that shows one glyph, such as the layer strip's + and -. */
  ImVec4 glyph{};

  /** A starting action, such as Record. */
  ImVec4 go{};

  /** A slot that holds content, such as an animation direction that has frames. */
  ImVec4 populated{};

  /** The selected slot of a button group. */
  ImVec4 selected{};
};

/** Fills of the fixed panels beside the canvas. */
struct PanelColors {
  ImVec4 background{};

  /** A band set into a panel, such as the pivot editor or the layer strip's title row. */
  ImVec4 inset{};
};

/** Fills of the rows of a hand-drawn list, such as the layer strip. */
struct RowColors {
  ImVec4 active{};

  ImVec4 inactive{};
};

/** Colours of editor chrome that ImGui's style has no slot for, keyed as in the theme file's `chrome` object. */
struct ChromeColors {
  ButtonColors button{};

  PanelColors panel{};

  RowColors row{};

  /** The one-pixel line between the canvas and the side panel. */
  ImVec4 separator{};

  /** The fill of the message bar along the bottom of the screen. */
  ImVec4 toast{};
};

/** The colours a theme gives the editors: chrome that ImGui's style has no slot for, and the text roles. */
struct ThemeColors {
  ChromeColors chrome{};

  TextColors text{};
};

/** Sets ImGui's dark style with the built-in editor colours and rounding, and returns the matching theme colours. */
[[nodiscard]] ThemeColors apply_default_theme();

/** Reads the theme JSON at `path`, applies its colours over ImGui's dark style and returns its theme colours.
 *  @return The theme colours, or an error naming the file when it can't be read or parsed.
 *  @note A missing colour key or a malformed hex value throws instead of returning an error; a TODO in
 *  ui_theme.cpp tracks the fix.
 */
[[nodiscard]] std::expected<ThemeColors, std::string> load_theme(const std::string &path);

[[nodiscard]] ImVec4 text_color(const ThemeColors &theme, TextRole role);

/** Draws `text`, unformatted, in `role`'s colour. */
void text_role(const ThemeColors &theme, TextRole role, std::string_view text);

} // namespace corundum::toolkit::widgets
