// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <doctest/doctest.h>

#include "null_platform.hpp"
#include <corundum/engine.hpp>
#include <corundum/gameplay/gameplay.hpp>
#include <corundum/gameplay/layer_conditions.hpp>
#include <corundum/gameplay/quest/quest.hpp>
#include <corundum/gameplay/quest/registry.hpp>
#include <corundum/render/layer_render_cache.hpp>
#include <corundum/render/render_state.hpp>
#include <corundum/world/flags.hpp>

#include <memory>
#include <string>
#include <utility>

namespace {

namespace quest = corundum::gameplay::quest;
using corundum::gameplay::LayerConditions;
using corundum::world::FlagStore;

constexpr float k_step_seconds = 1.f / 60.f;

/** One quest, `wolves`, with a `hunt` stage and a resolved `done` stage. */
quest::Registry make_quests() {
  quest::Quest wolves;
  wolves.quest_id = "wolves";
  wolves.name = "Wolves";
  wolves.stages.push_back({.name = "hunt", .sequence = 10});
  wolves.stages.push_back({.name = "done", .resolved = true, .sequence = 20});
  quest::Registry quests;
  quests.add(std::move(wolves));
  return quests;
}

/** Give `engine` a single map whose one layer is shown while `when` holds. */
void load_conditional_layer(corundum::Engine &engine, std::string when) {
  auto &single = engine.render.area.emplace<corundum::render::SingleMapArea>();
  single.map.tilemap.layers.resize(1);
  single.map.tilemap.layers[0].when = std::move(when);
  single.map.layer_caches = corundum::render::build_layer_render_caches(single.map.tilemap);
}

[[nodiscard]] bool layer_visible(const corundum::Engine &engine) {
  return std::get<corundum::render::SingleMapArea>(engine.render.area).map.layer_caches.at(0).visible;
}

} // namespace

TEST_CASE("LayerConditions: a flag condition follows the flag") {
  LayerConditions conditions;
  const quest::Registry quests;
  FlagStore flags;

  CHECK_FALSE(conditions.holds("hearth_lit", flags, quests, ""));
  corundum::world::set_flag(flags, "hearth_lit");
  CHECK(conditions.holds("hearth_lit", flags, quests, ""));
}

TEST_CASE("LayerConditions: a quest condition reads the quest registry") {
  LayerConditions conditions;
  const quest::Registry quests = make_quests();
  const FlagStore hunting{{"quest.wolves", 10}};
  const FlagStore resolved{{"quest.wolves", 20}};

  CHECK_FALSE(conditions.holds("quest_is_resolved(wolves)", hunting, quests, ""));
  CHECK(conditions.holds("quest_is_resolved(wolves)", resolved, quests, ""));
}

TEST_CASE("LayerConditions: a local flag resolves against the current zone") {
  LayerConditions conditions;
  const quest::Registry quests;
  const FlagStore flags{{"zone.mill.door_open", 1}};

  CHECK(conditions.holds("local.door_open", flags, quests, "mill"));
  CHECK_FALSE(conditions.holds("local.door_open", flags, quests, "village"));
}

TEST_CASE("LayerConditions: a condition that doesn't compile never holds and leaves the others working") {
  LayerConditions conditions;
  const quest::Registry quests;
  const FlagStore flags{{"hearth_lit", 1}};

  CHECK_FALSE(conditions.holds("hearth_lit &&", flags, quests, ""));
  CHECK_FALSE(conditions.holds("hearth_lit &&", flags, quests, ""));
  CHECK(conditions.holds("hearth_lit", flags, quests, ""));
}

TEST_CASE("LayerConditions: a quest the registry doesn't know counts as not resolved") {
  LayerConditions conditions;
  const quest::Registry quests = make_quests();
  const FlagStore flags{{"quest.no_such_quest", 20}};

  CHECK_FALSE(conditions.holds("quest_is_resolved(no_such_quest)", flags, quests, ""));
  CHECK(conditions.holds("!quest_is_resolved(no_such_quest)", flags, quests, ""));
}

TEST_CASE("Gameplay: a flag set in a fixed step shows its map layer in that same step") {
  const auto engine = std::make_unique<corundum::Engine>();
  corundum::platform::null::NullPlatform platform = corundum::platform::null::make_null_platform(320, 240);
  corundum::platform::null::adopt_null_platform(*engine, platform);
  corundum::gameplay::Gameplay gameplay{*engine};
  load_conditional_layer(*engine, "hearth_lit");
  gameplay.on_event = [](corundum::Engine &hooked_engine, const corundum::gameplay::EventAction &event) {
    corundum::set_flag(hooked_engine.flags, event.args.front());
    return true;
  };

  gameplay.fixed_step(k_step_seconds);
  CHECK_FALSE(layer_visible(*engine));

  gameplay.pending_dialogue_events.push_back({.name = "set_flag", .args = {"hearth_lit"}});
  gameplay.fixed_step(k_step_seconds);
  CHECK(layer_visible(*engine));
}
