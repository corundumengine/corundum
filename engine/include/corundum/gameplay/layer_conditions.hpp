// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <corundum/gameplay/dialogue/compiled_expr.hpp>
#include <corundum/world/flags.hpp>

#include <flat_map>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace corundum::gameplay::quest {
class Registry;
}

namespace corundum::gameplay {

/** Evaluates the `when` conditions of map layers, compiling each distinct text once. */
class LayerConditions {
public:
  /** Whether `when` holds for the current flags and quests.
   *
   *  A condition that doesn't compile logs one warning and never holds, so its layer stays hidden.
   *  One that names an unknown quest or stage logs one warning and is evaluated as written.
   *
   *  @param zone_id Current zone; `local.<key>` resolves against it.
   */
  [[nodiscard]] bool holds(std::string_view when, const world::FlagStore &flags, const quest::Registry &quests,
                           std::string_view zone_id);

private:
  using CompiledConditions = std::flat_map<std::string, std::optional<dialogue::CompiledExpr>, std::less<>>;

  /** Condition text → its compiled form, or std::nullopt when it doesn't compile. */
  CompiledConditions compiled_;
};

} // namespace corundum::gameplay
