// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <cstdint>
#include <optional>
#include <string_view>

// Pieces of modal dialogs: the button row at a dialog's foot, and the Error popup. The header doesn't include
// imgui.h, so tests that never see ImGui can check which choice a frame's click and key presses make, in
// resolve_dialog_choice.
namespace corundum::toolkit::widgets {

// Forward-declared so this header stays free of imgui.h; ui_theme.hpp defines it.
struct ThemeColors;

/** What the user picked in a dialog's button row this frame. */
enum class DialogChoice : std::uint8_t { None, Confirm, Alternative, Cancel };

/** The buttons in a dialog's row, left to right: Confirm, then Alternative, then Cancel. The labels are read
 *  only during the `dialog_buttons` call.
 */
struct DialogButtons {
  /** The middle button, such as "Don't Save"; std::nullopt for none. */
  std::optional<const char *> alternative{};

  /** The rightmost button, which Escape picks; std::nullopt for a row with no Cancel. */
  std::optional<const char *> cancel{"Cancel"};

  /** The leftmost button, which Enter picks. */
  const char *confirm{"OK"};

  /** False draws Confirm disabled, and Enter then does nothing. */
  bool confirm_enabled{true};
};

/** One frame's click, key presses and window state for a dialog's button row. */
struct DialogInput {
  /** True in the frame the dialog opens. A key pressed then belongs to whatever opened the dialog. */
  bool appearing{};

  DialogChoice clicked{DialogChoice::None};

  bool enter_pressed{};

  bool escape_pressed{};

  /** True when a text field had keyboard focus as the frame began, so this frame's Escape reverts that field. */
  bool text_field_was_active{};

  /** True when the dialog's window, or a child of it, has focus. False while a combo list or another popup
   *  over the dialog has it, and owns the keys.
   */
  bool window_focused{};
};

/** The choice `input` makes in a row of `buttons`. A click wins. Keys count only while the window has focus
 *  and isn't appearing. Escape picks Cancel unless it is reverting a text field, Enter picks Confirm while it
 *  is enabled, and with no Cancel button an Escape that counts acts as Enter.
 */
[[nodiscard]] constexpr DialogChoice resolve_dialog_choice(const DialogButtons &buttons, const DialogInput &input) {
  if (input.clicked != DialogChoice::None)
    return input.clicked;
  const bool keys_reach_row = input.window_focused && !input.appearing;
  if (!keys_reach_row)
    return DialogChoice::None;
  const bool escape_reaches_row = input.escape_pressed && !input.text_field_was_active;
  if (escape_reaches_row && buttons.cancel.has_value())
    return DialogChoice::Cancel;
  const bool confirm_key_pressed = input.enter_pressed || escape_reaches_row;
  if (confirm_key_pressed && buttons.confirm_enabled)
    return DialogChoice::Confirm;
  return DialogChoice::None;
}

/** Draws the button row at the foot of a modal. Each button is at least the standard dialog-button width,
 *  and wider when its label needs it.
 *
 *  @pre Called inside the modal's own window, not a child of it: it asks that window whether it is appearing
 *       and whether it has focus.
 *  @return The choice made this frame, or `DialogChoice::None`. The caller closes the popup, because some
 *          choices keep it open (a failed save, a rejected name).
 */
[[nodiscard]] DialogChoice dialog_buttons(const DialogButtons &buttons);

/** Draws the modal `Error` popup: `message` in the theme's error colour, above an OK button that closes it (Enter
 *  and Escape press that button too). A frame where `open_requested` is true opens the popup first, and clears
 *  `open_requested`.
 *
 *  @note Call it every frame, in the same ID scope and after all code that can set `open_requested`, so the popup
 *        opens in the frame the error is raised.
 */
void error_popup(const ThemeColors &theme, bool &open_requested, std::string_view message);

} // namespace corundum::toolkit::widgets
