// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
// Shared geometry and drawing for the framing screens (Title, Game over): a centered panel
// over an opaque backdrop with a heading, a uniform column of rows and a footer hint. Title
// and Game over differ only in their row labels and which rows are enabled, so both defer to
// this file rather than maintaining two near-identical panel builders.

#include <corundum/core/math/vec.hpp>
#include <corundum/platform/renderer.hpp>
#include <corundum/ui/nine_patch.hpp>
#include <corundum/ui/panel_style.hpp>
#include <corundum/ui/ui_draw.hpp>

#include <cstddef>
#include <span>
#include <string_view>

namespace corundum::gameplay::screens::detail {

/** Screen-space geometry of a framing menu: the centered panel and its row hit rects. */
struct FramingMenuLayout {
  core::math::Vec2 panel_pos{};

  core::math::Vec2 panel_size{};

  ui::ListHit rows{};
};

/** Compute a framing menu's panel and row geometry for `viewport`.
 *
 *  The panel is centered and wide enough for `heading`, `footer` and the widest `label`.
 *  Row height is the panel style's line spacing; the row count is `labels.size()`.
 */
[[nodiscard]] FramingMenuLayout framing_menu_layout(const platform::Renderer &renderer, const ui::PanelStyle &style,
                                                    core::math::Vec2 viewport, std::span<const std::string_view> labels,
                                                    std::string_view heading, std::string_view footer);

/** Draw a framing menu: opaque backdrop, panel chrome, heading, rows and footer.
 *
 *  @param labels   Row labels, in draw order; must match the layout's row count.
 *  @param enabled  Parallel to `labels`; a disabled row never draws the selection cursor.
 *  @param cursor   Highlighted row index; clamped into range locally.
 *  @param viewport Screen size in logical pixels, filled by the opaque backdrop.
 */
void framing_menu_render(platform::Renderer &renderer, const ui::PanelStyle &style, const ui::NinePatchBorder &border,
                         const FramingMenuLayout &layout, std::span<const std::string_view> labels,
                         std::span<const bool> enabled, int cursor, std::string_view heading, std::string_view footer,
                         core::math::Vec2 viewport);

/** Row a framing menu's cursor lands on after moving `delta` enabled rows from `cursor`.
 *
 *  Wraps at both ends and passes over disabled rows without counting them. Stays put when no
 *  other row is enabled.
 *
 *  @param cursor  Starting row; clamped into range.
 *  @param enabled One flag per row.
 *  @pre `enabled` is not empty.
 */
[[nodiscard]] int move_framing_cursor(int cursor, int delta, std::span<const bool> enabled) noexcept;

} // namespace corundum::gameplay::screens::detail
