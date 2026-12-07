// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <corundum/core/content_source.hpp>
#include <corundum/core/json_io.hpp>
#include <corundum/toolkit/widgets/ui_theme.hpp>
#include <cstdint>
#include <exception>
#include <expected>
#include <format>
#include <imgui.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <string>
#include <string_view>

namespace corundum::toolkit::widgets {

namespace {

// The built-in chrome. The bundled editor_dark.json repeats these colours as hex, rounded to whole bytes.
constexpr ChromeColors k_default_chrome{
    .button =
        {
            .danger = ImVec4{0.65f, 0.1f, 0.1f, 1.f},
            .glyph = ImVec4{50.f / 255.f, 50.f / 255.f, 70.f / 255.f, 1.f},
            .go = ImVec4{0.1f, 0.45f, 0.1f, 1.f},
            .populated = ImVec4{0.2f, 0.35f, 0.2f, 1.f},
            .selected = ImVec4{0.25f, 0.55f, 0.85f, 1.f},
        },
    .panel =
        {
            .background = ImVec4{30.f / 255.f, 30.f / 255.f, 40.f / 255.f, 1.f},
            .inset = ImVec4{22.f / 255.f, 22.f / 255.f, 32.f / 255.f, 1.f},
        },
    .row =
        {
            .active = ImVec4{60.f / 255.f, 80.f / 255.f, 120.f / 255.f, 1.f},
            .inactive = ImVec4{40.f / 255.f, 40.f / 255.f, 55.f / 255.f, 1.f},
        },
    .separator = ImVec4{80.f / 255.f, 80.f / 255.f, 100.f / 255.f, 1.f},
    .toast = ImVec4{180.f / 255.f, 40.f / 255.f, 40.f / 255.f, 220.f / 255.f},
};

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

/** The colour at `key` in the JSON object `object`. */
ImVec4 color_at(const nlohmann::json &object, const char *key) {
  return hex_to_imvec4(object.at(key).get<std::string>());
}

/** Writes the theme file's `colors` object into ImGui's style. */
void apply_style_colors(const nlohmann::json &colors) {
  ImVec4 *c = ImGui::GetStyle().Colors;
  c[ImGuiCol_Text] = color_at(colors, "text");
  c[ImGuiCol_WindowBg] = color_at(colors, "window_bg");
  c[ImGuiCol_PopupBg] = color_at(colors, "popup_bg");
  c[ImGuiCol_Border] = color_at(colors, "border");
  c[ImGuiCol_Button] = color_at(colors, "primary");
  c[ImGuiCol_ButtonHovered] = color_at(colors, "primary_hover");
  c[ImGuiCol_ButtonActive] = color_at(colors, "primary_active");
  c[ImGuiCol_FrameBg] = color_at(colors, "frame_bg");
  c[ImGuiCol_FrameBgHovered] = color_at(colors, "frame_bg_hovered");
  c[ImGuiCol_FrameBgActive] = color_at(colors, "frame_bg_active");
  c[ImGuiCol_Header] = color_at(colors, "header");
  c[ImGuiCol_HeaderHovered] = color_at(colors, "header_hovered");
  c[ImGuiCol_HeaderActive] = color_at(colors, "header_active");
}

/** The text roles from the theme file's `text` object; `normal` is the style's own text colour, `colors.text`. */
TextColors read_text_colors(const nlohmann::json &theme_file) {
  const nlohmann::json &colors = theme_file.at("colors");
  const nlohmann::json &text = theme_file.at("text");
  return TextColors{
      .accent = color_at(text, "accent"),
      .active = color_at(text, "active"),
      .disabled = color_at(text, "disabled"),
      .error = color_at(text, "error"),
      .muted = color_at(text, "muted"),
      .normal = color_at(colors, "text"),
      .success = color_at(text, "success"),
      .warning = color_at(text, "warning"),
  };
}

ChromeColors read_chrome_colors(const nlohmann::json &chrome) {
  const nlohmann::json &button = chrome.at("button");
  const nlohmann::json &panel = chrome.at("panel");
  const nlohmann::json &row = chrome.at("row");
  return ChromeColors{
      .button =
          {
              .danger = color_at(button, "danger"),
              .glyph = color_at(button, "glyph"),
              .go = color_at(button, "go"),
              .populated = color_at(button, "populated"),
              .selected = color_at(button, "selected"),
          },
      .panel =
          {
              .background = color_at(panel, "background"),
              .inset = color_at(panel, "inset"),
          },
      .row =
          {
              .active = color_at(row, "active"),
              .inactive = color_at(row, "inactive"),
          },
      .separator = color_at(chrome, "separator"),
      .toast = color_at(chrome, "toast"),
  };
}

/** Makes ImGui's own disabled text (`text_disabled`, menu shortcut labels) match the theme's `Disabled` role. */
void apply_disabled_text_color(ImVec4 disabled) {
  ImGui::GetStyle().Colors[ImGuiCol_TextDisabled] = disabled;
}

/** Writes the theme file's style colours into ImGui and returns its theme colours. */
ThemeColors apply_theme_json(const nlohmann::json &j) {
  apply_style_colors(j.at("colors"));
  const ThemeColors theme{
      .chrome = read_chrome_colors(j.at("chrome")),
      .text = read_text_colors(j),
  };
  apply_disabled_text_color(theme.text.disabled);
  return theme;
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
  const ThemeColors theme{
      .chrome = k_default_chrome,
      .text =
          {
              .accent = primary,
              .active = primary,
              .disabled = ImVec4{0.4f, 0.4f, 0.4f, 1.0f},
              .error = ImVec4{0.90f, 0.30f, 0.30f, 1.0f},
              .muted = ImVec4{0.5f, 0.52f, 0.55f, 1.0f},
              .normal = text,
              .success = ImVec4{0.30f, 0.80f, 0.45f, 1.0f},
              .warning = ImVec4{0.95f, 0.65f, 0.20f, 1.0f},
          },
  };
  apply_disabled_text_color(theme.text.disabled);
  return theme;
}

// TODO(theme-hex-message): a malformed hex value is reported with std::stoul's own message, which
// doesn't name the key.
std::expected<ThemeColors, std::string> load_theme(const std::string &path) {
  auto j = core::read_json(core::DirectoryContentSource{}, path);
  if (!j)
    return std::unexpected(std::string("Cannot open theme: ") + j.error());
  // apply_theme_json is the only step that throws; restore the style on failure so a bad file can't
  // leave it half-applied.
  const ImGuiStyle previous_style = ImGui::GetStyle();
  ImGui::StyleColorsDark();
  try {
    return apply_theme_json(*j);
  } catch (const std::exception &e) {
    // nlohmann::json::exception for a missing key or a non-string colour; std::logic_error from std::stoul.
    ImGui::GetStyle() = previous_style;
    return std::unexpected(std::format("Cannot read theme {}: {}", path, e.what()));
  }
}

ImVec4 text_color(const ThemeColors &theme, TextRole role) {
  switch (role) {
    case TextRole::Accent: return theme.text.accent;
    case TextRole::Active: return theme.text.active;
    case TextRole::Disabled: return theme.text.disabled;
    case TextRole::Error: return theme.text.error;
    case TextRole::Muted: return theme.text.muted;
    case TextRole::Normal: return theme.text.normal;
    case TextRole::Success: return theme.text.success;
    case TextRole::Warning: return theme.text.warning;
  }
  return theme.text.normal;
}

void text_role(const ThemeColors &theme, TextRole role, std::string_view text) {
  ImGui::PushStyleColor(ImGuiCol_Text, text_color(theme, role));
  ImGui::TextUnformatted(text.data(), text.data() + text.size());
  ImGui::PopStyleColor();
}

} // namespace corundum::toolkit::widgets
