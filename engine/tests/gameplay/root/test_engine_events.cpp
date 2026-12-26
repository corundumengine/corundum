// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <corundum/gameplay/dialogue/action.hpp>
#include <doctest/doctest.h>

#include "null_platform.hpp"
#include <corundum/engine.hpp>
#include <corundum/gameplay/gameplay.hpp>
#include <corundum/gameplay/quest/quest.hpp>
#include <corundum/gameplay/quest/registry.hpp>
#include <corundum/gameplay/quest/system.hpp>
#include <corundum/ui/toast.hpp>
#include <corundum/world/flags.hpp>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace dialogue = corundum::gameplay::dialogue;

namespace {

/** Adopt the null platform: building a Gameplay opens the Title, which reads the renderer, and
 *  every case here asserts event dispatch, never drawing.
 */
void adopt_null_platform(corundum::Engine &engine) {
  corundum::platform::null::NullPlatform platform = corundum::platform::null::make_null_platform(320, 240);
  corundum::platform::null::adopt_null_platform(engine, platform);
}

} // namespace

// NOLINTNEXTLINE(readability-function-cognitive-complexity): CHECK expands to branches.
TEST_CASE("engine events: on_event hook handles custom event and returns true") {
  corundum::Engine engine;
  adopt_null_platform(engine);
  corundum::gameplay::Gameplay gameplay{engine};
  auto &pending = gameplay.pending_dialogue_events;

  pending.push_back(dialogue::EventAction{.name = "my_custom_event", .args = {"arg1", "arg2"}});

  std::string captured_name;
  std::vector<std::string> captured_args;
  bool hook_called = false;

  gameplay.on_event = [&hook_called, &captured_name, &captured_args](corundum::Engine &,
                                                                     const dialogue::EventAction &event) {
    hook_called = true;
    captured_name = event.name;
    captured_args = event.args;
    return true;
  };

  gameplay.process_events();

  CHECK(hook_called);
  CHECK(captured_name == "my_custom_event");
  REQUIRE(captured_args.size() == 2);
  CHECK(captured_args[0] == "arg1");
  CHECK(captured_args[1] == "arg2");
  CHECK(pending.empty());
}

TEST_CASE("engine events: on_event hook returning false falls through to WARN") {
  corundum::Engine engine;
  adopt_null_platform(engine);
  corundum::gameplay::Gameplay gameplay{engine};
  auto &pending = gameplay.pending_dialogue_events;

  pending.push_back(dialogue::EventAction{.name = "my_custom_event", .args = {"arg1"}});

  bool hook_called = false;
  gameplay.on_event = [&hook_called](corundum::Engine &, const dialogue::EventAction &) {
    hook_called = true;
    return false;
  };

  gameplay.process_events();

  CHECK(hook_called);
  CHECK(pending.empty());
}

TEST_CASE("engine events: on_event hook unset - pending cleared and built-in dispatch works") {
  corundum::Engine engine;
  adopt_null_platform(engine);
  corundum::gameplay::Gameplay gameplay{engine};

  auto &pending = gameplay.pending_dialogue_events;
  pending.push_back(dialogue::EventAction{.name = "unhandled_event", .args = {}});
  pending.push_back(dialogue::EventAction{.name = "quest_start", .args = {"test_quest"}});

  {
    corundum::gameplay::quest::Quest q;
    q.quest_id = "test_quest";
    q.name = "Test Quest";
    q.stages.push_back({.name = "start", .sequence = 1});
    q.stages.push_back({.name = "complete", .resolved = true, .sequence = 2});
    gameplay.quests.add(std::move(q));
  }

  gameplay.process_events();

  CHECK(pending.empty());
  CHECK(corundum::world::has_flag(engine.flags, "quest.test_quest"));
}

TEST_CASE("engine events: quest_start enqueues a start toast with the quest name") {
  corundum::Engine engine;
  adopt_null_platform(engine);
  corundum::gameplay::Gameplay gameplay{engine};
  corundum::gameplay::quest::Quest q;
  q.quest_id = "ember";
  q.name = "Ember of Greyhollow";
  q.stages.push_back({.name = "start", .sequence = 1});
  q.stages.push_back({.name = "done", .resolved = true, .sequence = 2});
  gameplay.quests.add(std::move(q));

  gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = "quest_start", .args = {"ember"}});
  gameplay.process_events();

  REQUIRE(engine.toasts.size() == 1);
  CHECK(engine.toasts.at(0).text == "Quest started: Ember of Greyhollow");
}

TEST_CASE("engine events: re-starting an underway quest does not toast again") {
  corundum::Engine engine;
  adopt_null_platform(engine);
  corundum::gameplay::Gameplay gameplay{engine};
  corundum::gameplay::quest::Quest q;
  q.quest_id = "ember";
  q.name = "Ember";
  q.stages.push_back({.name = "start", .sequence = 1});
  q.stages.push_back({.name = "done", .resolved = true, .sequence = 2});
  gameplay.quests.add(std::move(q));

  gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = "quest_start", .args = {"ember"}});
  gameplay.process_events();
  REQUIRE(engine.toasts.size() == 1);

  gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = "quest_start", .args = {"ember"}});
  gameplay.process_events();
  CHECK(engine.toasts.size() == 1);
}

TEST_CASE("engine events: quest_start auto-tracks the quest when nothing else is tracked") {
  corundum::Engine engine;
  adopt_null_platform(engine);
  corundum::gameplay::Gameplay gameplay{engine};
  corundum::gameplay::quest::Quest q;
  q.quest_id = "ember";
  q.name = "Ember";
  q.stages.push_back({.name = "start", .sequence = 1});
  q.stages.push_back({.name = "done", .resolved = true, .sequence = 2});
  gameplay.quests.add(std::move(q));

  gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = "quest_start", .args = {"ember"}});
  gameplay.process_events();

  CHECK(corundum::world::has_flag(engine.flags, corundum::gameplay::quest::tracked_flag_key("ember")));
}

TEST_CASE("engine events: quest_start does not override an existing tracked quest") {
  corundum::Engine engine;
  adopt_null_platform(engine);
  corundum::gameplay::Gameplay gameplay{engine};
  for (const std::string &id : {std::string{"ember"}, std::string{"salt"}}) {
    corundum::gameplay::quest::Quest q;
    q.quest_id = id;
    q.name = id;
    q.stages.push_back({.name = "start", .sequence = 1});
    q.stages.push_back({.name = "done", .resolved = true, .sequence = 2});
    gameplay.quests.add(std::move(q));
  }
  gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = "quest_start", .args = {"salt"}});
  gameplay.process_events();
  REQUIRE(corundum::world::has_flag(engine.flags, corundum::gameplay::quest::tracked_flag_key("salt")));

  gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = "quest_start", .args = {"ember"}});
  gameplay.process_events();

  CHECK(corundum::world::has_flag(engine.flags, corundum::gameplay::quest::tracked_flag_key("salt")));
  CHECK_FALSE(corundum::world::has_flag(engine.flags, corundum::gameplay::quest::tracked_flag_key("ember")));
}

TEST_CASE("engine events: quest_advance to a live stage toasts an update") {
  corundum::Engine engine;
  adopt_null_platform(engine);
  corundum::gameplay::Gameplay gameplay{engine};
  corundum::gameplay::quest::Quest q;
  q.quest_id = "ember";
  q.name = "Ember";
  q.stages.push_back({.name = "start", .sequence = 1});
  q.stages.push_back({.name = "investigate", .sequence = 2});
  q.stages.push_back({.name = "done", .resolved = true, .sequence = 3});
  gameplay.quests.add(std::move(q));
  engine.flags["quest.ember"] = 1;

  gameplay.pending_dialogue_events.push_back(
      dialogue::EventAction{.name = "quest_advance", .args = {"ember", "investigate"}});
  gameplay.process_events();

  REQUIRE(engine.toasts.size() == 1);
  CHECK(engine.toasts.at(0).text == "Quest updated: Ember");
  CHECK(engine.toasts.at(0).colour.r == corundum::ui::k_toast_updated_colour.r);
}

TEST_CASE("engine events: quest_advance to a resolved stage toasts completion") {
  corundum::Engine engine;
  adopt_null_platform(engine);
  corundum::gameplay::Gameplay gameplay{engine};
  corundum::gameplay::quest::Quest q;
  q.quest_id = "ember";
  q.name = "Ember";
  q.stages.push_back({.name = "start", .sequence = 1});
  q.stages.push_back({.name = "done", .resolved = true, .sequence = 2});
  gameplay.quests.add(std::move(q));
  engine.flags["quest.ember"] = 1;

  gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = "quest_advance", .args = {"ember", "done"}});
  gameplay.process_events();

  REQUIRE(engine.toasts.size() == 1);
  CHECK(engine.toasts.at(0).text == "Quest complete: Ember");
}

TEST_CASE("engine events: quest_advance to a failed stage toasts failure") {
  corundum::Engine engine;
  adopt_null_platform(engine);
  corundum::gameplay::Gameplay gameplay{engine};
  corundum::gameplay::quest::Quest q;
  q.quest_id = "ember";
  q.name = "Ember";
  q.stages.push_back({.name = "start", .sequence = 1});
  q.stages.push_back({.failed = true, .name = "lost", .resolved = true, .sequence = 2});
  gameplay.quests.add(std::move(q));
  engine.flags["quest.ember"] = 1;

  gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = "quest_advance", .args = {"ember", "lost"}});
  gameplay.process_events();

  REQUIRE(engine.toasts.size() == 1);
  CHECK(engine.toasts.at(0).text == "Quest failed: Ember");
}

TEST_CASE("engine events: an unknown advance stage does not toast") {
  corundum::Engine engine;
  adopt_null_platform(engine);
  corundum::gameplay::Gameplay gameplay{engine};
  corundum::gameplay::quest::Quest q;
  q.quest_id = "ember";
  q.name = "Ember";
  q.stages.push_back({.name = "start", .sequence = 1});
  q.stages.push_back({.name = "done", .resolved = true, .sequence = 2});
  gameplay.quests.add(std::move(q));
  engine.flags["quest.ember"] = 1;

  gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = "quest_advance", .args = {"ember", "nope"}});
  gameplay.process_events();

  CHECK(engine.toasts.empty());
}

TEST_CASE("engine events: give_item adds item.<id> count to flags") {
  corundum::Engine engine;
  adopt_null_platform(engine);
  corundum::gameplay::Gameplay gameplay{engine};
  gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = "give_item", .args = {"gold", "5"}});
  gameplay.process_events();

  CHECK(engine.flags["item.gold"] == 5);
}

TEST_CASE("engine events: give_item without a count defaults to +1") {
  corundum::Engine engine;
  adopt_null_platform(engine);
  corundum::gameplay::Gameplay gameplay{engine};
  gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = "give_item", .args = {"salt"}});
  gameplay.process_events();

  CHECK(engine.flags["item.salt"] == 1);
}

TEST_CASE("engine events: take_item subtracts and erases the key at or below zero") {
  corundum::Engine engine;
  adopt_null_platform(engine);
  corundum::gameplay::Gameplay gameplay{engine};
  engine.flags["item.gold"] = 5;

  gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = "take_item", .args = {"gold", "2"}});
  gameplay.process_events();
  CHECK(engine.flags["item.gold"] == 3);

  gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = "take_item", .args = {"gold", "10"}});
  gameplay.process_events();
  CHECK(!engine.flags.contains("item.gold"));
}

TEST_CASE("engine events: take_item on a missing item is a no-op") {
  corundum::Engine engine;
  adopt_null_platform(engine);
  corundum::gameplay::Gameplay gameplay{engine};
  gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = "take_item", .args = {"gold", "1"}});
  gameplay.process_events();

  CHECK(!engine.flags.contains("item.gold"));
}

TEST_CASE("engine events: give_item and take_item ignore a count below 1") {
  struct Case {
    std::string event{};

    std::string count{};

    /** The player's `item.gold` row before the event; empty for no row. */
    std::optional<int> held{};
  };

  const std::vector<Case> cases{
      {.event = "give_item", .count = "0", .held = std::nullopt},
      {.event = "give_item", .count = "-2", .held = std::nullopt},
      {.event = "give_item", .count = "-2", .held = 5},
      {.event = "take_item", .count = "-2", .held = std::nullopt},
      {.event = "take_item", .count = "-2", .held = 5},
  };

  const auto engine = std::make_unique<corundum::Engine>();
  adopt_null_platform(*engine);
  corundum::gameplay::Gameplay gameplay{*engine};

  for (const Case &row : cases) {
    INFO(row.event, " count ", row.count, ", held ", row.held ? std::to_string(*row.held) : "none");
    corundum::world::FlagStore before;
    if (row.held)
      before["item.gold"] = *row.held;
    engine->flags = before;

    gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = row.event, .args = {"gold", row.count}});
    gameplay.process_events();

    CHECK(engine->flags == before);
  }
}

TEST_CASE("engine events: reputation accumulates rep.<faction> and can go negative") {
  corundum::Engine engine;
  adopt_null_platform(engine);
  corundum::gameplay::Gameplay gameplay{engine};
  gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = "reputation", .args = {"village", "3"}});
  gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = "reputation", .args = {"village", "-1"}});
  gameplay.process_events();

  CHECK(engine.flags["rep.village"] == 2);
}

TEST_CASE("engine events: grant_xp is no built-in, so it reaches on_event") {
  corundum::Engine engine;
  adopt_null_platform(engine);
  corundum::gameplay::Gameplay gameplay{engine};
  std::vector<std::string> received;
  gameplay.on_event = [&received](corundum::Engine &, const dialogue::EventAction &event) {
    received.push_back(event.name);
    return true;
  };

  gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = "grant_xp", .args = {"30"}});
  gameplay.process_events();

  CHECK_EQ(received, std::vector<std::string>{"grant_xp"});
  CHECK(engine.flags.empty());
}

TEST_CASE("engine events: an event a hook queues during dispatch waits for the next process_events") {
  // Engine is ~0.5 MB: build it on the heap, never on the stack.
  const std::unique_ptr<corundum::Engine> engine = std::make_unique<corundum::Engine>();
  adopt_null_platform(*engine);
  corundum::gameplay::Gameplay gameplay{*engine};
  std::vector<std::string> dispatched;
  gameplay.on_event = [&gameplay, &dispatched](corundum::Engine &, const dialogue::EventAction &event) {
    dispatched.push_back(event.name);
    if (event.name == "first")
      gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = "second", .args = {"queued"}});
    return true;
  };
  gameplay.pending_dialogue_events.push_back(dialogue::EventAction{.name = "first", .args = {}});

  gameplay.process_events();

  CHECK_EQ(dispatched, std::vector<std::string>{"first"});
  REQUIRE_EQ(gameplay.pending_dialogue_events.size(), 1U);
  CHECK_EQ(gameplay.pending_dialogue_events[0].name, "second");
  REQUIRE_EQ(gameplay.pending_dialogue_events[0].args.size(), 1U);
  CHECK_EQ(gameplay.pending_dialogue_events[0].args[0], "queued");
}
