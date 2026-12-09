// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <corundum/toolkit/widgets/dialog.hpp>
#include <corundum/toolkit/widgets/imgui_packing.hpp>
#include <corundum/toolkit/widgets/scoped.hpp>
#include <corundum/toolkit/widgets/ui_theme.hpp>
#include <imgui.h>
#include <optional>
#include <string_view>

namespace corundum::toolkit::widgets {

namespace {

// The width most dialogs used before they shared this row; a longer label widens its button.
constexpr float k_min_button_width_px = 120.f;

/** A row button at least `k_min_button_width_px` wide, wider when its label needs it. */
[[nodiscard]] bool dialog_button(const char *label) {
  const float label_width_px = ImGui::CalcTextSize(label, nullptr, /*hide_text_after_double_hash=*/true).x;
  const float padded_width_px = label_width_px + (2.f * ImGui::GetStyle().FramePadding.x);
  return ImGui::Button(label, {std::max(k_min_button_width_px, padded_width_px), 0.f});
}

/** Draws the row's buttons and returns the one clicked this frame, or `DialogChoice::None`. */
[[nodiscard]] DialogChoice draw_buttons(const DialogButtons &buttons) {
  DialogChoice clicked = DialogChoice::None;
  {
    const ScopedDisabled confirm_unavailable{!buttons.confirm_enabled};
    if (dialog_button(buttons.confirm))
      clicked = DialogChoice::Confirm;
  }
  if (buttons.alternative) {
    ImGui::SameLine();
    if (dialog_button(*buttons.alternative))
      clicked = DialogChoice::Alternative;
  }
  if (buttons.cancel) {
    ImGui::SameLine();
    if (dialog_button(*buttons.cancel))
      clicked = DialogChoice::Cancel;
  }
  return clicked;
}

} // namespace

DialogChoice dialog_buttons(const DialogButtons &buttons) {
  // Child windows count as the dialog (the file browser's listing); popups over it, such as a combo list, don't.
  const int dialog_focus_flags = imgui_flags({ImGuiFocusedFlags_ChildWindows, ImGuiFocusedFlags_NoPopupHierarchy});
  const bool enter_pressed = ImGui::IsKeyPressed(ImGuiKey_Enter, /*repeat=*/false) ||
                             ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, /*repeat=*/false);
  const DialogInput input{
      .appearing = ImGui::IsWindowAppearing(),
      .clicked = draw_buttons(buttons),
      .enter_pressed = enter_pressed,
      .escape_pressed = ImGui::IsKeyPressed(ImGuiKey_Escape, /*repeat=*/false),
      .text_field_was_active = ImGui::GetIO().WantTextInput,
      .window_focused = ImGui::IsWindowFocused(dialog_focus_flags),
  };
  return resolve_dialog_choice(buttons, input);
}

void error_popup(const ThemeColors &theme, bool &open_requested, std::string_view message) {
  if (open_requested) {
    ImGui::OpenPopup("Error");
    open_requested = false;
  }
  const ScopedPopupModal error_modal{"Error"};
  if (!error_modal)
    return;
  text_role(theme, TextRole::Error, message);
  const DialogChoice choice = dialog_buttons({.cancel = std::nullopt});
  if (choice == DialogChoice::None)
    return;
  ImGui::CloseCurrentPopup();
}

} // namespace corundum::toolkit::widgets
