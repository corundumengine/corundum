// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <corundum/gameplay/layer_conditions.hpp>

#include <corundum/gameplay/dialogue/compiled_expr.hpp>
#include <corundum/gameplay/dialogue/validate_refs.hpp>
#include <corundum/gameplay/quest/registry.hpp>
#include <corundum/world/flags.hpp>

#include "core/warn_log.hpp"

#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace corundum::gameplay {

namespace {

/** Compile `when`, logging what is wrong with it; std::nullopt when it doesn't compile. */
std::optional<dialogue::CompiledExpr> compile_or_warn(std::string_view when, const quest::Registry &quests) {
  std::expected<dialogue::CompiledExpr, dialogue::ExprError> compiled = dialogue::compile(when);
  if (!compiled) {
    detail::warn_log("[gameplay] WARN: map layer condition '{}' is invalid, so its layer stays hidden: {}", when,
                     compiled.error().message);
    return std::nullopt;
  }
  for (const std::string &error : dialogue::validate_condition_quest_refs(*compiled, quests))
    detail::warn_log("[gameplay] WARN: map layer condition '{}': {}", when, error);
  return std::move(*compiled);
}

} // namespace

bool LayerConditions::holds(std::string_view when, const world::FlagStore &flags, const quest::Registry &quests,
                            std::string_view zone_id) {
  auto [entry, inserted] = compiled_.try_emplace(std::string{when});
  if (inserted)
    entry->second = compile_or_warn(when, quests);

  const std::optional<dialogue::CompiledExpr> &condition = entry->second;
  return condition && dialogue::evaluate(*condition, flags, &quests, /*graph_id=*/{}, zone_id);
}

} // namespace corundum::gameplay
