// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <corundum/toolkit/widgets/scoped.hpp>
#include <corundum/toolkit/widgets/text.hpp>
#include <imgui.h>
#include <string_view>

namespace corundum::toolkit::widgets {

void text_disabled(std::string_view text) {
  const ScopedStyleColor disabled_text{ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled)};
  ImGui::TextUnformatted(text.data(), text.data() + text.size());
}

void show_tooltip(std::string_view text) {
  if (!ImGui::BeginTooltip())
    return;
  ImGui::TextUnformatted(text.data(), text.data() + text.size());
  ImGui::EndTooltip();
}

} // namespace corundum::toolkit::widgets
