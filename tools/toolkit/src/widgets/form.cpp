// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <corundum/toolkit/widgets/form.hpp>
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <optional>
#include <string>
#include <string_view>

// Both fields turn off ImGui's live editing. Without it, ImGui writes the text back, and the input call
// returns true, only when an edit commits, so a field re-seeded from the model every frame reports each
// edit once. imgui_stdlib's std::string overloads grow the buffer to fit the text.
namespace corundum::toolkit::widgets {

std::optional<std::string> edit_text(const char *label, std::string_view shown) {
  std::string text{shown};
  ImGui::PushItemFlag(ImGuiItemFlags_LiveEditOnInputText, false);
  const bool committed = ImGui::InputText(label, &text);
  ImGui::PopItemFlag();
  if (!committed)
    return std::nullopt;
  return text;
}

std::optional<std::string> edit_multiline_text(const char *label, std::string_view shown, ImVec2 size_px) {
  std::string text{shown};
  ImGui::PushItemFlag(ImGuiItemFlags_LiveEditOnInputText, false);
  const bool committed = ImGui::InputTextMultiline(label, &text, size_px);
  ImGui::PopItemFlag();
  if (!committed)
    return std::nullopt;
  return text;
}

} // namespace corundum::toolkit::widgets
