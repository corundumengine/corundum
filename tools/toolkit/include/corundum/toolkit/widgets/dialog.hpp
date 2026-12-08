// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <cstdint>
#include <optional>

// The button row at the foot of a modal dialog. The header doesn't include imgui.h, so tests that never see
// ImGui can check which choice a frame's clicks and key presses make, in resolve_dialog_choice.
namespace corundum::toolkit::widgets {

/** What the user picked in a dialog's button row this frame. */
enum class DialogChoice : std::uint8_t { None, Confirm, Alternative, Cancel };

/** The buttons in a dialog's row, left to right: Confirm, then Alternative, then Cancel. */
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

/** One frame's click and key presses in a dialog's button row. */
struct DialogInput {
  /** True in the frame the dialog opens. A key pressed then belongs to whatever opened the dialog. */
  bool appearing{};

  DialogChoice clicked{DialogChoice::None};

  bool enter_pressed{};

  bool escape_pressed{};
};

/** The choice `input` makes in a row of `buttons`. A click wins. Otherwise Escape picks Cancel, Enter picks
 *  Confirm while it's enabled, and with no Cancel button Escape acts as Enter. Keys do nothing in the frame
 *  the dialog appears.
 */
[[nodiscard]] constexpr DialogChoice resolve_dialog_choice(const DialogButtons &buttons, const DialogInput &input) {
  if (input.clicked != DialogChoice::None)
    return input.clicked;
  if (input.appearing)
    return DialogChoice::None;
  const bool escape_cancels = input.escape_pressed && buttons.cancel.has_value();
  if (escape_cancels)
    return DialogChoice::Cancel;
  const bool confirm_key_pressed = input.enter_pressed || input.escape_pressed;
  if (confirm_key_pressed && buttons.confirm_enabled)
    return DialogChoice::Confirm;
  return DialogChoice::None;
}

/** Draws the button row at the foot of a modal. Each button is at least the standard dialog-button width,
 *  and wider when its label needs it.
 *
 *  @pre Called inside the modal's own window, not a child of it: it asks that window whether it appeared
 *       this frame.
 *  @return The choice made this frame, or `DialogChoice::None`. The caller closes the popup, because some
 *          choices keep it open (a failed save, a rejected name).
 */
[[nodiscard]] DialogChoice dialog_buttons(const DialogButtons &buttons);

} // namespace corundum::toolkit::widgets
