// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <corundum/toolkit/widgets/imgui_packing.hpp>
#include <corundum/toolkit/widgets/scoped.hpp>
#include <imgui.h>

namespace corundum::toolkit::widgets {

namespace {

// What every fixed window refuses; the title bar and the caller's flags add to these. Stacking is left to
// the caller: ImGui files a NoBringToFrontOnFocus window behind every existing window when it is created,
// so a panel drawn over a full-screen backdrop must not have it.
constexpr ImGuiWindowFlags k_fixed_window_flags = imgui_flags({
    ImGuiWindowFlags_NoMove,
    ImGuiWindowFlags_NoResize,
    ImGuiWindowFlags_NoCollapse,
    ImGuiWindowFlags_NoSavedSettings,
});

// ScopedFixedWindow pushes border size, padding and rounding around Begin.
constexpr int k_fixed_window_style_vars = 3;

ImGuiWindowFlags title_bar_flags(TitleBar title_bar) {
  switch (title_bar) {
    case TitleBar::Hidden: return ImGuiWindowFlags_NoTitleBar;
    case TitleBar::Shown: return ImGuiWindowFlags_None;
  }
  return ImGuiWindowFlags_NoTitleBar;
}

} // namespace

ScopedId::ScopedId(int id) {
  ImGui::PushID(id);
}

ScopedId::ScopedId(const char *id) {
  ImGui::PushID(id);
}

ScopedId::~ScopedId() {
  ImGui::PopID();
}

ScopedChild::ScopedChild(const char *id, ImVec2 size_px, ImGuiChildFlags child_flags, ImGuiWindowFlags window_flags) {
  ImGui::BeginChild(id, size_px, child_flags, window_flags);
}

ScopedChild::~ScopedChild() {
  ImGui::EndChild();
}

ScopedFixedWindow::ScopedFixedWindow(const char *id, const ScreenRect &bounds, const PanelStyle &style,
                                     ImGuiWindowFlags extra_flags) {
  ImGui::SetNextWindowPos(bounds.position);
  ImGui::SetNextWindowSize(bounds.size);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, style.border_px);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, style.padding_px);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.f);
  // Pushed even when unset, re-pushing the current colour, so the pop below needs no matching test.
  ImGui::PushStyleColor(ImGuiCol_WindowBg, style.background.value_or(ImGui::GetStyleColorVec4(ImGuiCol_WindowBg)));
  ImGui::Begin(id, nullptr, imgui_flags({k_fixed_window_flags, title_bar_flags(style.title_bar), extra_flags}));
  ImGui::PopStyleColor();
  ImGui::PopStyleVar(k_fixed_window_style_vars);
}

ScopedFixedWindow::~ScopedFixedWindow() {
  ImGui::End();
}

ScopedDisabled::ScopedDisabled(bool disabled) {
  ImGui::BeginDisabled(disabled);
}

ScopedDisabled::~ScopedDisabled() {
  ImGui::EndDisabled();
}

ScopedStyleColor::ScopedStyleColor(ImGuiCol slot, const ImVec4 &color) {
  ImGui::PushStyleColor(slot, color);
}

ScopedStyleColor::~ScopedStyleColor() {
  ImGui::PopStyleColor();
}

ScopedPopupModal::ScopedPopupModal(const char *id, ImGuiWindowFlags flags)
    : open_{ImGui::BeginPopupModal(id, nullptr, flags)} {}

ScopedPopupModal::~ScopedPopupModal() {
  if (open_)
    ImGui::EndPopup();
}

ScopedMainMenuBar::ScopedMainMenuBar() : open_{ImGui::BeginMainMenuBar()} {}

ScopedMainMenuBar::~ScopedMainMenuBar() {
  if (open_)
    ImGui::EndMainMenuBar();
}

ScopedWindowMenuBar::ScopedWindowMenuBar() : open_{ImGui::BeginMenuBar()} {}

ScopedWindowMenuBar::~ScopedWindowMenuBar() {
  if (open_)
    ImGui::EndMenuBar();
}

ScopedMenu::ScopedMenu(const char *label) : open_{ImGui::BeginMenu(label)} {}

ScopedMenu::~ScopedMenu() {
  if (open_)
    ImGui::EndMenu();
}

} // namespace corundum::toolkit::widgets
