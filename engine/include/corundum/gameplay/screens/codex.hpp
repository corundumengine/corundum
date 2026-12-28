// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <corundum/core/math/vec.hpp>
#include <corundum/gameplay/codex/codex.hpp>
#include <corundum/gameplay/codex/registry.hpp>
#include <corundum/input/physical_input.hpp>
#include <corundum/platform/renderer.hpp>
#include <corundum/ui/nine_patch.hpp>
#include <corundum/ui/panel_style.hpp>
#include <corundum/ui/ui_draw.hpp>
#include <corundum/world/flags.hpp>

#include <vector>

namespace corundum::gameplay::screens {

/** Every unlocked codex entry, ordered by (category, title).
 *
 *  Only entries whose `codex.<id>` flag is set are included. Pure derivation over
 *  the registry and flags; the row count is what the codex cursor wraps against.
 *
 *  @param registry Loaded codex registry.
 *  @param flags    Active FlagStore.
 *  @return One entry per unlocked codex entry, empty when none are unlocked.
 */
[[nodiscard]] std::vector<codex::CodexEntry> build_codex_entries(const codex::Registry &registry,
                                                                 const world::FlagStore &flags);

/** Codex-screen state: the highlighted row, body scroll, list scroll, and the cached
 *  unlocked-entry list.
 *
 *  A stateful class — the cached rows outlive a single call and are
 *  invalidated only by an unlock or an explicit open, mirroring WorldArea::above_z_cache.
 *  Rebuild through refresh_codex() rather than mutating `entries` directly.
 */
struct CodexState {
  int cursor{};

  /** First wrapped line of the selected entry's body to draw. */
  float body_scroll{};

  /** First visible list row, counting category headers; keeps the list still while the cursor
   *  moves inside it.
   */
  int list_scroll{};

  /** True when `entries` no longer reflects the registry + flags; refresh_codex() rebuilds. */
  bool dirty{true};

  /** Cached unlocked entries, ordered by (category, title). */
  std::vector<codex::CodexEntry> entries{};
};

/** Rebuild `state`'s cached rows when they are stale. No-cost when not dirty. */
void refresh_codex(CodexState &state, const codex::Registry &registry, const world::FlagStore &flags);

/** Mark `state`'s cached rows stale (call on open and on every codex unlock). */
inline void codex_mark_dirty(CodexState &state) noexcept {
  state.dirty = true;
}

/** One visible list row of the codex, flattened for hit-testing. */
struct CodexListRow {
  ui::RowRect rect{};

  /** Entry the row selects, or -1 for a category header (not selectable). */
  int entry_index{-1};
};

/** Screen-space geometry of the codex panel, shared by render and mouse hit-testing. */
struct CodexLayout {
  core::math::Vec2 panel_pos{};

  core::math::Vec2 panel_size{};

  /** Right-hand detail pane; wheel over it scrolls the body. */
  ui::RowRect body_rect{};

  /** Largest useful `CodexState::body_scroll`: the last body line sits at the pane's bottom. */
  float max_body_scroll{};

  /** Index of `list_rows.front()` among all list rows, counting category headers. */
  int first_row{};

  /** Only the rows currently visible, in draw order. */
  std::vector<CodexListRow> list_rows{};
};

/** Compute the codex panel's visible geometry for `viewport`. Word-wraps the selected entry's
 *  body to find `max_body_scroll`.
 */
[[nodiscard]] CodexLayout codex_panel_layout(const platform::Renderer &renderer, const ui::PanelStyle &style,
                                             const CodexState &state, core::math::Vec2 viewport,
                                             input::InputDevice last_device);

/** Draw the codex as a centered two-pane panel: unlocked entries left, body right.
 *
 *  Pure render. An empty codex renders a single "(no entries)" line. The selected entry's
 *  body is word-wrapped into the right pane; the cursor is clamped into range locally.
 *
 *  @param renderer    Platform renderer; receives DrawRect, nine-patch DrawSprite, and DrawText commands.
 *  @param style       Dialog text style; reused so the codex matches dialogue.
 *  @param border      Pre-loaded nine-patch frame; the same one the dialogue box uses.
 *  @param state       Entries, highlighted row, body scroll and list scroll; cursor and scrolls are clamped locally.
 *  @param viewport    Screen size in pixels; the panel is centered within this.
 *  @param last_device Device of the player's most recent press; picks the footer glyphs.
 */
void codex_panel_render(platform::Renderer &renderer, const ui::PanelStyle &style, const ui::NinePatchBorder &border,
                        const CodexState &state, core::math::Vec2 viewport,
                        input::InputDevice last_device = input::InputDevice::Keyboard);

} // namespace corundum::gameplay::screens
