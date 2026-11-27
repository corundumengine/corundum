// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <string>
#include <vector>

// Shops: merchant definitions (stock, with optional price overrides), loaded from batch files into
// the process-lifetime Registry. An open_shop dialogue event opens the barter screen on one. Stock
// is static, so a shop keeps no runtime state.
namespace corundum::gameplay::shop {

/** Current on-disk shop batch file format version; every batch file must declare it. */
inline constexpr int k_shop_schema_version = 1;

/** One item a shop offers, with an optional price override.
 *
 *  Stock is static by design: the quantity a merchant carries is not tracked or decremented
 *  when the player buys, so a shop's inventory is effectively infinite.
 *
 *  A `price` of 0 means "use the item definition's own price".
 */
struct StockEntry {
  /** Item id. */
  std::string item{};

  /** Unit price; 0 falls back to Item::price. */
  int price{};
};

/** A merchant definition authored in data/shops/<file>.json. */
struct Shop {
  /** Unique key. */
  std::string id{};

  /** Display heading. */
  std::string name{};

  /** Items offered for sale. */
  std::vector<StockEntry> stock{};
};

} // namespace corundum::gameplay::shop
