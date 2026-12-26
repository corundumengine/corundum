// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
// FlagStore item-count helpers: `adjust_flag` is the add-or-remove step used by give_item,
// take_item and the loot and barter screens; `item_count_key` names the player's count key.

#include <corundum/world/flags.hpp>

#include <string>

namespace corundum::gameplay {

/** Add `delta` to `key`'s count, creating it when positive and erasing it once it reaches
 *  zero, so the FlagStore never holds a zero or negative count.
 */
inline void adjust_flag(world::FlagStore &flags, const std::string &key, int delta) {
  if (delta == 0)
    return;
  const auto it = flags.find(key);
  if (it == flags.end()) {
    if (delta > 0)
      flags.emplace(key, delta);
    return;
  }
  it->second += delta;
  if (it->second <= 0)
    flags.erase(it);
}

} // namespace corundum::gameplay
