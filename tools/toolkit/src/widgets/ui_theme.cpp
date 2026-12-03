// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <corundum/core/content_source.hpp>
#include <corundum/core/json_io.hpp>
#include <corundum/toolkit/widgets/ui_theme.hpp>
#include <cstdint>
#include <expected>
#include <imgui.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <string>
#include <string_view>

namespace corundum::toolkit::widgets {

namespace {

ImVec4 hex_to_imvec4(const std::string &hex) {
  const std::string h = hex[0] == '#' ? hex.substr(1) : hex;
  const uint32_t value = std::stoul(h, nullptr, 16);
  float r{};
  float g{};
  float b{};
  float a{1.0f};
  if (h.length() == 6) {
    r = static_cast<float>((value >> 16U) & 0xFFU) / 255.0f;
    g = static_cast<float>((value >> 8U) & 0xFFU) / 255.0f;
    b = static_cast<float>((value >> 0U) & 0xFFU) / 255.0f;
  } else {
    r = static_cast<float>((value >> 24U) & 0xFFU) / 255.0f;
    g = static_cast<float>((value >> 16U) & 0xFFU) / 255.0f;
    b = static_cast<float>((value >> 8U) & 0xFFU) / 255.0f;
    a = static_cast<float>((value >> 0U) & 0xFFU) / 255.0f;
  }
  return ImVec4{r, g, b, a};
}

/** Writes the theme file's style colours into ImGui and returns its text colours. */
ThemeColors apply_theme_json(const nlohmann::json &j) {
  ImGuiStyle &style = ImGui::GetStyle();
  ImVec4 *c = style.Colors;
  const auto get = [&](const char *key) { return hex_to_imvec4(j["colors"].at(key)); };
  c[ImGuiCol_Text] = get("text");
  c[ImGuiCol_WindowBg] = get("window_bg");
  c[ImGuiCol_PopupBg] = get("popup_bg");
  c[ImGuiCol_Border] = get("border");
  c[ImGuiCol_Button] = get("primary");
  c[ImGuiCol_ButtonHovered] = get("primary_hover");
  c[ImGuiCol_ButtonActive] = get("primary_active");
  c[ImGuiCol_FrameBg] = get("frame_bg");
  c[ImGuiCol_FrameBgHovered] = get("frame_bg_hovered");
  c[ImGuiCol_FrameBgActive] = get("frame_bg_active");
  c[ImGuiCol_Header] = get("header");
  c[ImGuiCol_HeaderHovered] = get("header_hovered");
  c[ImGuiCol_HeaderActive] = get("header_active");
  const auto &t = j["text"];
  const auto role_color = [&](const char *key) { return hex_to_imvec4(t.at(key)); };
  return ThemeColors{
      .text_accent = role_color("accent"),
      .text_active = role_color("active"),
      .text_disabled = role_color("disabled"),
      .text_error = role_color("error"),
      .text_muted = role_color("muted"),
      .text_normal = role_color("normal"),
      .text_success = role_color("success"),
      .text_warning = role_color("warning"),
  };
}

} // namespace

ThemeColors apply_default_theme() {
  ImGui::StyleColorsDark();
  ImGuiStyle &style = ImGui::GetStyle();
  ImVec4 *c = style.Colors;
  style.WindowRounding = 6.0f;
  style.FrameRounding = 4.0f;
  const ImVec4 text{0.90f, 0.90f, 0.92f, 1.00f};
  c[ImGuiCol_Text] = text;
  c[ImGuiCol_WindowBg] = ImVec4{0.095f, 0.10f, 0.105f, 1.00f};
  const ImVec4 primary{0.26f, 0.59f, 0.98f, 1.0f};
  c[ImGuiCol_Button] = primary;
  c[ImGuiCol_ButtonHovered] = ImVec4{0.36f, 0.69f, 1.0f, 1.0f};
  c[ImGuiCol_ButtonActive] = ImVec4{0.20f, 0.50f, 0.90f, 1.0f};
  return ThemeColors{
      .text_accent = primary,
      .text_active = primary,
      .text_disabled = ImVec4{0.4f, 0.4f, 0.4f, 1.0f},
      .text_error = ImVec4{0.90f, 0.30f, 0.30f, 1.0f},
      .text_muted = ImVec4{0.5f, 0.52f, 0.55f, 1.0f},
      .text_normal = text,
      .text_success = ImVec4{0.30f, 0.80f, 0.45f, 1.0f},
      .text_warning = ImVec4{0.95f, 0.65f, 0.20f, 1.0f},
  };
}

// TODO(load-theme-throws): a missing key throws json::out_of_range from .at() (a missing "colors"
// or "text" object is worse: const operator[] on a missing key is undefined), and a malformed hex
// value throws from std::stoul. Each should become std::unexpected naming the key.
std::expected<ThemeColors, std::string> load_theme(const std::string &path) {
  auto j = core::read_json(core::DirectoryContentSource{}, path);
  if (!j)
    return std::unexpected(std::string("Cannot open theme: ") + j.error());
  ImGui::StyleColorsDark();
  return apply_theme_json(*j);
}

ImVec4 text_color(const ThemeColors &theme, TextRole role) {
  switch (role) {
    case TextRole::Accent: return theme.text_accent;
    case TextRole::Active: return theme.text_active;
    case TextRole::Disabled: return theme.text_disabled;
    case TextRole::Error: return theme.text_error;
    case TextRole::Muted: return theme.text_muted;
    case TextRole::Normal: return theme.text_normal;
    case TextRole::Success: return theme.text_success;
    case TextRole::Warning: return theme.text_warning;
  }
  return theme.text_normal;
}

void text_role(const ThemeColors &theme, TextRole role, std::string_view text) {
  ImGui::PushStyleColor(ImGuiCol_Text, text_color(theme, role));
  ImGui::TextUnformatted(text.data(), text.data() + text.size());
  ImGui::PopStyleColor();
}

} // namespace corundum::toolkit::widgets
