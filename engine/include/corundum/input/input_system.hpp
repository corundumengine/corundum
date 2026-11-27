// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <corundum/input/actions.hpp>
#include <corundum/input/input_mapper.hpp>
#include <corundum/platform/platform_events.hpp>

namespace corundum::platform {
class Window;
}

// Player input, from physical device to game intent. Once per frame, poll() has the window report
// what the player physically did to the InputMapper (input_mapper.hpp). The mapper turns it into
// Actions through the rebindable Bindings (bindings.hpp) and accumulates them into InputState
// (actions.hpp). Each fixed step reads InputState, or the InputIntent built from it for screens
// (input_intent.hpp), then clears the presses. The mapper and the state are process-lifetime
// Engine members.
namespace corundum::input {

/** Read pending input and OS lifecycle events from `window`.
 *
 *  Brackets `Window::poll_game_input` between `mapper.begin_poll()` and
 *  `mapper.end_poll(state)`, which translates this frame's input events and
 *  reports the OS events it observed since the previous poll. Held flags are overwritten with
 *  the window's current key state; pressed flags, the mouse click, and the scroll delta
 *  accumulate, so a press survives every render frame that runs no fixed step.
 *
 *   @param mapper  Binding table and translation state; the window feeds it this poll's
 *                  physical input.
 *   @param state   Snapshot accumulated into; this call does not clear it.
 *   @param window  Source window; must be open.
 *   @param events  Freshly-observed OS lifecycle events; caller supplies a fresh struct.
 *   @pre Must be called once per frame before any system reads `state`.
 *   @pre `state` must be cleared with `clear_pressed` each simulation step, or a
 *        latched press is re-observed on every subsequent read.
 *   @note Not thread-safe; call it from the main thread only.
 */
void poll(InputMapper &mapper, InputState &state, platform::Window &window, platform::PlatformEvents &events) noexcept;

} // namespace corundum::input
