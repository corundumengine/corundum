// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <array>
#include <corundum/toolkit/widgets/dialog.hpp>
#include <cstddef>
#include <doctest/doctest.h>
#include <optional>
#include <ostream>
#include <span>

using corundum::toolkit::widgets::DialogButtons;
using corundum::toolkit::widgets::DialogChoice;
using corundum::toolkit::widgets::DialogInput;
using corundum::toolkit::widgets::resolve_dialog_choice;

// doctest prints an enum as its number unless argument-dependent lookup finds an operator<< for it, so the
// operator lives in DialogChoice's namespace. The unnamed namespace keeps it internal to this file, and being
// inline keeps it visible to that lookup.
namespace corundum::toolkit::widgets {
inline namespace {

/** Prints a choice by name in a failed CHECK_EQ. */
std::ostream &operator<<(std::ostream &out, DialogChoice choice) {
  switch (choice) {
    case DialogChoice::None: return out << "None";
    case DialogChoice::Confirm: return out << "Confirm";
    case DialogChoice::Alternative: return out << "Alternative";
    case DialogChoice::Cancel: return out << "Cancel";
  }
  return out << "unknown DialogChoice";
}

} // namespace
} // namespace corundum::toolkit::widgets

namespace {

constexpr DialogButtons k_confirm_and_cancel{.cancel = "Cancel", .confirm = "OK"};

constexpr DialogButtons k_confirm_disabled{.cancel = "Cancel", .confirm = "OK", .confirm_enabled = false};

constexpr DialogButtons k_confirm_only{.cancel = std::nullopt, .confirm = "OK"};

constexpr DialogButtons k_confirm_only_disabled{.cancel = std::nullopt, .confirm = "OK", .confirm_enabled = false};

constexpr DialogButtons k_three_buttons{.alternative = "Don't Save", .cancel = "Cancel", .confirm = "Save"};

struct ChoiceRow {
  DialogButtons buttons{};

  DialogInput input{};

  DialogChoice expected{};
};

void check_choices(std::span<const ChoiceRow> rows) {
  for (std::size_t i = 0; i < rows.size(); ++i) {
    INFO("row ", i);
    const ChoiceRow &row = rows[i];
    CHECK_EQ(resolve_dialog_choice(row.buttons, row.input), row.expected);
  }
}

} // namespace

TEST_CASE("resolve_dialog_choice: a click picks its button whatever the keys and window state") {
  constexpr auto k_rows = std::to_array<ChoiceRow>({
      {
          .buttons = k_three_buttons,
          .input = {.clicked = DialogChoice::Confirm, .escape_pressed = true, .window_focused = true},
          .expected = DialogChoice::Confirm,
      },
      {
          .buttons = k_three_buttons,
          .input = {.clicked = DialogChoice::Alternative, .enter_pressed = true, .window_focused = true},
          .expected = DialogChoice::Alternative,
      },
      {
          .buttons = k_three_buttons,
          .input = {.clicked = DialogChoice::Cancel, .enter_pressed = true, .window_focused = true},
          .expected = DialogChoice::Cancel,
      },
      {
          .buttons = k_three_buttons,
          .input = {.appearing = true, .clicked = DialogChoice::Alternative, .window_focused = true},
          .expected = DialogChoice::Alternative,
      },
      {
          .buttons = k_three_buttons,
          .input = {.clicked = DialogChoice::Cancel, .window_focused = false},
          .expected = DialogChoice::Cancel,
      },
  });
  check_choices(k_rows);
}

TEST_CASE("resolve_dialog_choice: Enter picks Confirm while it is enabled, even from a text field") {
  constexpr auto k_rows = std::to_array<ChoiceRow>({
      {
          .buttons = k_confirm_and_cancel,
          .input = {.enter_pressed = true, .window_focused = true},
          .expected = DialogChoice::Confirm,
      },
      {
          .buttons = k_three_buttons,
          .input = {.enter_pressed = true, .window_focused = true},
          .expected = DialogChoice::Confirm,
      },
      {
          .buttons = k_confirm_only,
          .input = {.enter_pressed = true, .window_focused = true},
          .expected = DialogChoice::Confirm,
      },
      {
          .buttons = k_confirm_and_cancel,
          .input = {.enter_pressed = true, .text_field_was_active = true, .window_focused = true},
          .expected = DialogChoice::Confirm,
      },
      {
          .buttons = k_confirm_disabled,
          .input = {.enter_pressed = true, .window_focused = true},
          .expected = DialogChoice::None,
      },
      {
          .buttons = k_confirm_and_cancel,
          .input = {.window_focused = true},
          .expected = DialogChoice::None,
      },
  });
  check_choices(k_rows);
}

TEST_CASE("resolve_dialog_choice: keys do nothing while the dialog is appearing or another window has focus") {
  constexpr auto k_rows = std::to_array<ChoiceRow>({
      {
          .buttons = k_confirm_and_cancel,
          .input = {.appearing = true, .enter_pressed = true, .window_focused = true},
          .expected = DialogChoice::None,
      },
      {
          .buttons = k_confirm_and_cancel,
          .input = {.enter_pressed = true, .window_focused = false},
          .expected = DialogChoice::None,
      },
      {
          .buttons = k_confirm_and_cancel,
          .input = {.appearing = true, .escape_pressed = true, .window_focused = true},
          .expected = DialogChoice::None,
      },
      {
          .buttons = k_confirm_and_cancel,
          .input = {.escape_pressed = true, .window_focused = false},
          .expected = DialogChoice::None,
      },
  });
  check_choices(k_rows);
}

TEST_CASE("resolve_dialog_choice: Escape picks Cancel, whether or not Confirm is enabled") {
  constexpr auto k_rows = std::to_array<ChoiceRow>({
      {
          .buttons = k_confirm_and_cancel,
          .input = {.escape_pressed = true, .window_focused = true},
          .expected = DialogChoice::Cancel,
      },
      {
          .buttons = k_three_buttons,
          .input = {.escape_pressed = true, .window_focused = true},
          .expected = DialogChoice::Cancel,
      },
      {
          .buttons = k_confirm_disabled,
          .input = {.escape_pressed = true, .window_focused = true},
          .expected = DialogChoice::Cancel,
      },
  });
  check_choices(k_rows);
}

TEST_CASE("resolve_dialog_choice: an Escape that reverts a text field doesn't reach the row") {
  constexpr auto k_rows = std::to_array<ChoiceRow>({
      {
          .buttons = k_confirm_and_cancel,
          .input = {.escape_pressed = true, .text_field_was_active = true, .window_focused = true},
          .expected = DialogChoice::None,
      },
      {
          .buttons = k_confirm_only,
          .input = {.escape_pressed = true, .text_field_was_active = true, .window_focused = true},
          .expected = DialogChoice::None,
      },
  });
  check_choices(k_rows);
}

TEST_CASE("resolve_dialog_choice: with no Cancel button, Escape acts as Enter") {
  constexpr auto k_rows = std::to_array<ChoiceRow>({
      {
          .buttons = k_confirm_only,
          .input = {.escape_pressed = true, .window_focused = true},
          .expected = DialogChoice::Confirm,
      },
      {
          .buttons = k_confirm_only_disabled,
          .input = {.escape_pressed = true, .window_focused = true},
          .expected = DialogChoice::None,
      },
  });
  check_choices(k_rows);
}
