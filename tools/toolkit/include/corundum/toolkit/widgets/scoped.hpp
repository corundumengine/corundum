// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <cstdint>
#include <imgui.h>
#include <optional>

// Scope guards for ImGui's paired calls. Each guard begins its pair in the constructor and ends it in
// the destructor, so a return or `continue` can't skip the end call. ImGui pairs calls two ways.
// Some end calls always follow their begin (PushID, Begin, BeginChild, BeginDisabled,
// PushStyleColor), and those guards end unconditionally. Others may follow only a begin that
// returned true (BeginPopupModal, BeginMainMenuBar, BeginMenuBar, BeginMenu). Those guards remember
// the result and convert to it, so the caller declares the guard as the `if` condition and draws the
// contents only while open:
//
//   if (const ScopedPopupModal error_modal{"Error"}) { ... }
//   if (const ScopedMainMenuBar menu_bar{}) { ... }
//
// Name a guard after what it opens or the condition it carries (`file_menu`, `no_sprite_selected`).
// No guard can be copied or moved, so no pair can end twice.
namespace corundum::toolkit::widgets {

/** Pushes an ID onto ImGui's ID stack for this scope, so equal labels in different scopes don't collide. */
class [[nodiscard]] ScopedId {
public:
  explicit ScopedId(int id);

  explicit ScopedId(const char *id);

  ~ScopedId();

  ScopedId(const ScopedId &) = delete;
  ScopedId &operator=(const ScopedId &) = delete;
  ScopedId(ScopedId &&) = delete;
  ScopedId &operator=(ScopedId &&) = delete;
};

/** A child region for this scope. */
class [[nodiscard]] ScopedChild {
public:
  /** @param size_px Width and height in pixels: 0 fills the remaining space, and a negative value leaves
   *  that much room, as ImGui::BeginChild reads them.
   */
  ScopedChild(const char *id, ImVec2 size_px, ImGuiChildFlags child_flags = ImGuiChildFlags_None,
              ImGuiWindowFlags window_flags = ImGuiWindowFlags_None);

  ~ScopedChild();

  ScopedChild(const ScopedChild &) = delete;
  ScopedChild &operator=(const ScopedChild &) = delete;
  ScopedChild(ScopedChild &&) = delete;
  ScopedChild &operator=(ScopedChild &&) = delete;
};

/** Whether a fixed window shows ImGui's title bar. */
enum class TitleBar : std::uint8_t { Hidden, Shown };

/** Where a `ScopedFixedWindow` sits, in screen pixels. */
struct ScreenRect {
  /** Top-left corner. */
  ImVec2 position{};

  ImVec2 size{};
};

/** The look of a `ScopedFixedWindow`. ImGui reads all of these when the window begins, so the guard
 *  pushes them only around ImGui::Begin, and none leaks into the contents or into windows begun inside.
 */
struct PanelStyle {
  /** Window background; std::nullopt keeps the current style's. */
  std::optional<ImVec4> background{};

  /** Border thickness; zero by default, unlike ImGui's style. */
  float border_px{0.f};

  /** Space between the window's edge and its contents; zero by default, unlike ImGui's style. */
  ImVec2 padding_px{};

  TitleBar title_bar{TitleBar::Hidden};
};

/** A window pinned in place for this scope. It can't move, resize, collapse or save settings, and has
 *  square corners.
 *  @note Always calls ImGui::End(), whatever ImGui::Begin() returned, as ImGui requires.
 */
class [[nodiscard]] ScopedFixedWindow {
public:
  /** @param extra_flags More `ImGuiWindowFlags_` for this window, such as MenuBar or NoScrollbar;
   *  combine several with `imgui_flags`. Pass NoBringToFrontOnFocus for a backdrop that other windows sit
   *  on, and leave it off those windows: ImGui files a window with it behind every window that exists
   *  when it is created.
   */
  ScopedFixedWindow(const char *id, const ScreenRect &bounds, const PanelStyle &style,
                    ImGuiWindowFlags extra_flags = ImGuiWindowFlags_None);

  ~ScopedFixedWindow();

  ScopedFixedWindow(const ScopedFixedWindow &) = delete;
  ScopedFixedWindow &operator=(const ScopedFixedWindow &) = delete;
  ScopedFixedWindow(ScopedFixedWindow &&) = delete;
  ScopedFixedWindow &operator=(ScopedFixedWindow &&) = delete;
};

/** Draws this scope's widgets greyed out, and ignores their input, while `disabled` is true. */
class [[nodiscard]] ScopedDisabled {
public:
  explicit ScopedDisabled(bool disabled);

  ~ScopedDisabled();

  ScopedDisabled(const ScopedDisabled &) = delete;
  ScopedDisabled &operator=(const ScopedDisabled &) = delete;
  ScopedDisabled(ScopedDisabled &&) = delete;
  ScopedDisabled &operator=(ScopedDisabled &&) = delete;
};

/** Overrides one style colour, such as `ImGuiCol_Button`, for this scope. */
class [[nodiscard]] ScopedStyleColor {
public:
  ScopedStyleColor(ImGuiCol slot, const ImVec4 &color);

  ~ScopedStyleColor();

  ScopedStyleColor(const ScopedStyleColor &) = delete;
  ScopedStyleColor &operator=(const ScopedStyleColor &) = delete;
  ScopedStyleColor(ScopedStyleColor &&) = delete;
  ScopedStyleColor &operator=(ScopedStyleColor &&) = delete;
};

/** A modal popup's contents for this scope, opened earlier with ImGui::OpenPopup(`id`). */
class [[nodiscard]] ScopedPopupModal {
public:
  explicit ScopedPopupModal(const char *id, ImGuiWindowFlags flags = ImGuiWindowFlags_AlwaysAutoResize);

  ~ScopedPopupModal();

  ScopedPopupModal(const ScopedPopupModal &) = delete;
  ScopedPopupModal &operator=(const ScopedPopupModal &) = delete;
  ScopedPopupModal(ScopedPopupModal &&) = delete;
  ScopedPopupModal &operator=(ScopedPopupModal &&) = delete;

  /** True while the modal is open this frame; draw its contents only then. */
  [[nodiscard]] explicit operator bool() const noexcept { return open_; }

private:
  bool open_{};
};

/** The menu bar across the top of the screen, for this scope. */
class [[nodiscard]] ScopedMainMenuBar {
public:
  ScopedMainMenuBar();

  ~ScopedMainMenuBar();

  ScopedMainMenuBar(const ScopedMainMenuBar &) = delete;
  ScopedMainMenuBar &operator=(const ScopedMainMenuBar &) = delete;
  ScopedMainMenuBar(ScopedMainMenuBar &&) = delete;
  ScopedMainMenuBar &operator=(ScopedMainMenuBar &&) = delete;

  /** True while the bar is open this frame; add menus only then. */
  [[nodiscard]] explicit operator bool() const noexcept { return open_; }

private:
  bool open_{};
};

/** The current window's menu bar, for this scope; the window needs ImGuiWindowFlags_MenuBar. */
class [[nodiscard]] ScopedWindowMenuBar {
public:
  ScopedWindowMenuBar();

  ~ScopedWindowMenuBar();

  ScopedWindowMenuBar(const ScopedWindowMenuBar &) = delete;
  ScopedWindowMenuBar &operator=(const ScopedWindowMenuBar &) = delete;
  ScopedWindowMenuBar(ScopedWindowMenuBar &&) = delete;
  ScopedWindowMenuBar &operator=(ScopedWindowMenuBar &&) = delete;

  /** True while the bar is open this frame; add menus only then. */
  [[nodiscard]] explicit operator bool() const noexcept { return open_; }

private:
  bool open_{};
};

/** A menu in the enclosing menu bar or menu, for this scope. */
class [[nodiscard]] ScopedMenu {
public:
  explicit ScopedMenu(const char *label);

  ~ScopedMenu();

  ScopedMenu(const ScopedMenu &) = delete;
  ScopedMenu &operator=(const ScopedMenu &) = delete;
  ScopedMenu(ScopedMenu &&) = delete;
  ScopedMenu &operator=(ScopedMenu &&) = delete;

  /** True while the menu is open this frame; add its items only then. */
  [[nodiscard]] explicit operator bool() const noexcept { return open_; }

private:
  bool open_{};
};

} // namespace corundum::toolkit::widgets
