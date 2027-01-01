// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <corundum/engine.hpp>         // IWYU pragma: export
#include <corundum/engine_factory.hpp> // IWYU pragma: export
#include <corundum/entities/entity.hpp>
#include <corundum/gameplay/codex/registry.hpp>
#include <corundum/gameplay/combat/battle.hpp>   // IWYU pragma: export
#include <corundum/gameplay/dialogue/action.hpp> // IWYU pragma: export
#include <corundum/gameplay/dialogue/conversation.hpp>
#include <corundum/gameplay/dialogue/dialogue_npc.hpp>
#include <corundum/gameplay/dialogue/registry.hpp>
#include <corundum/gameplay/item/registry.hpp>
#include <corundum/gameplay/layer_conditions.hpp>
#include <corundum/gameplay/location/registry.hpp>
#include <corundum/gameplay/player_flags.hpp> // IWYU pragma: export
#include <corundum/gameplay/quest/registry.hpp>
#include <corundum/gameplay/rules/rules.hpp> // IWYU pragma: export
#include <corundum/gameplay/runtime.hpp>     // IWYU pragma: export
#include <corundum/gameplay/screens/barter.hpp>
#include <corundum/gameplay/screens/character_sheet.hpp>
#include <corundum/gameplay/screens/codex.hpp>
#include <corundum/gameplay/screens/confirm.hpp>
#include <corundum/gameplay/screens/credits.hpp>
#include <corundum/gameplay/screens/dialog_box.hpp>
#include <corundum/gameplay/screens/game_over.hpp>
#include <corundum/gameplay/screens/inventory_panel.hpp>
#include <corundum/gameplay/screens/journal.hpp>
#include <corundum/gameplay/screens/loot.hpp>
#include <corundum/gameplay/screens/map.hpp>
#include <corundum/gameplay/screens/modes.hpp>
#include <corundum/gameplay/screens/save_load.hpp>
#include <corundum/gameplay/screens/splash.hpp>
#include <corundum/gameplay/screens/title.hpp>
#include <corundum/gameplay/shop/registry.hpp>
#include <corundum/world/flags.hpp> // IWYU pragma: export
#include <corundum/world/ui_stack.hpp>

#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace corundum {

struct Engine;

} // namespace corundum

namespace corundum::input {
struct InputIntent;
}

// The gameplay framework: optional, data-driven CRPG systems layered on the engine runtime, which
// never includes them. make_runtime() (runtime.hpp) builds the engine, then a Gameplay over it.
// Gameplay loads each content module (dialogue, quest, item, codex, location, shop) into a
// process-lifetime registry, registers its screens (screens/) and one fixed-step system with the
// engine, and runs the playthrough: new game, save, load and return to title. Runtime state
// (quest stages, held items, unlocked entries) lives in Engine::flags under each module's key
// prefix, so saves carry it. Game rules (stats, combat maths, checks) stay out of the framework,
// which calls them through the ruleset (rules/rules.hpp). This header is the umbrella that game
// entry points include: it re-exports engine.hpp and engine_factory.hpp, and the using-declarations
// at the bottom lift the names game code names directly.
namespace corundum::gameplay {

/** State that belongs to one playthrough. Replaced wholesale (never field by field) when
 *  a playthrough begins or ends, so no value can leak into the next one. The playthrough's game
 *  state proper lives in Engine::flags, bounded by the same calls.
 */
struct Playthrough {
  /** Seconds of gameplay so far; written into every save's SaveMeta and restored on load.
   *  Advanced by the gameplay fixed-step system, so it does not advance while a step-owning
   *  screen or the pause menu is open.
   */
  double playtime_seconds{};

  /** Slot id of the most recent save or load (`quicksave`, `autosave`, `slot_03` …),
   *  or empty when this playthrough has neither saved nor loaded.
   */
  std::string last_slot{};
};

/** The reusable-but-optional CRPG gameplay framework, layered above the engine runtime.
 *
 *  Owns the data-driven content registries, the gameplay screen state, and the per-step
 *  gameplay systems. Constructed with the `Engine&` it drives (constructor injection) and
 *  registers its screens, render-layer hooks and fixed-step system with that engine. Every
 *  hook it registers captures `this`, so a Gameplay must outlive its engine — the Runtime
 *  member order guarantees that.
 *
 *  Game-specific rules (stats, combat, skill checks) do not belong here; they layer above the
 *  framework, in the game itself, and reach it through ruleset.
 */
class Gameplay {
public:
  /** Load content from `engine`'s config and register with it.
   *
   *  @param engine The engine to drive; must outlive this Gameplay.
   */
  explicit Gameplay(Engine &engine);

  ~Gameplay();

  Gameplay(const Gameplay &) = delete;
  Gameplay &operator=(const Gameplay &) = delete;
  Gameplay(Gameplay &&) = delete;
  Gameplay &operator=(Gameplay &&) = delete;

  dialogue::Registry graphs;

  item::Registry items;

  codex::Registry codex;

  location::Registry locations;

  quest::Registry quests;

  shop::Registry shops;

  /** Codex-screen state: highlighted row and the dirty-flagged unlocked-entry cache. */
  screens::CodexState codex_screen;

  /** Map-screen state: highlighted fast-travel destination. */
  screens::MapState map_screen;

  /** Loot-screen state: active pane and highlighted row. */
  screens::LootState loot_screen;

  /** Barter-screen state: the highlighted row. */
  screens::BarterState barter_screen;

  /** Shared yes/no confirmation modal; pushed by open_confirm(). */
  screens::ConfirmState confirm;

  /** Splash-screen state: the boot images, the one showing and how long it has held.
   *  Empty once the splash has closed.
   */
  screens::SplashState splash_screen;

  /** Title screen state: highlighted row, Continue availability and whether the
   *  configured credits file loaded (which decides whether the Credits row is shown).
   */
  screens::TitleState title_screen;

  /** Credits-screen state: sections loaded when the Title opened and the scroll offset. */
  screens::CreditsState credits_screen;

  /** Game-over screen state: highlighted row and Reload availability. */
  screens::GameOverState game_over_screen;

  /** Save/Load screen state: mode, highlighted row and the buffered slot rows. */
  screens::SaveLoadState save_load_screen;

  /** Character-sheet state: the highlighted cell and the values the sheet shows. */
  screens::CharacterSheetState character_sheet_screen;

  /** Dialogue-box reveal/layout state; stepped by the gameplay fixed-step system. */
  screens::DialogBoxState dialog_box;

  /** Active dialogue conversation; disengaged while not in a dialogue. Owned here so the
   *  presentation layer can query it read-only; stepped by the gameplay fixed-step system.
   *  Engaged only while the Dialogue layer is on the UI stack; fixed_step() drops it on the first
   *  step the layer is gone (an area change replaced the scene).
   */
  std::optional<dialogue::Conversation> dialogue;

  /** The NPC bound to the active dialogue, saved so its facing/animation can be restored. */
  std::optional<dialogue::DialogueNpc> dialogue_npc;

  /** Events waiting for the next `process_events()` call, oldest first. The open conversation, a
   *  finished fight and the game's hooks all add to it, so append and never assign.
   */
  std::vector<dialogue::EventAction> pending_dialogue_events;

  /** The fight in progress; disengaged outside a fight. Engaged only while the Combat layer
   *  is on the UI stack; fixed_step() drops it on the first step the layer is gone (an area change
   *  replaced the scene).
   */
  std::optional<combat::Battle> battle;

  /** A fight start_encounter asked for, started once the mode is back to Exploring (the
   *  dialogue that asked for it has closed).
   */
  std::optional<combat::EncounterRequest> pending_encounter;

  /** Inventory hub tab state: highlighted row, scroll position and the rows it shows. */
  screens::InventoryState inventory_screen;

  /** State of the Journal hub tab: its active sub-tab and highlighted row. The cursor
   *  wraps against the rows of the active sub-tab.
   */
  screens::JournalState journal_screen;

  /** Hub tab the Hub button (gamepad Y) reopens; the last tab that was opened or switched
   *  to.
   */
  world::GameMode last_hub_mode{screens::Inventory};

  /** The current playthrough's own state; reset by new_game(), load_from_slot() and
   *  return_to_title().
   */
  Playthrough playthrough{};

  /** Container whose contents the loot screen shows; empty when no loot screen is open. */
  std::string active_container_id;

  /** Shop the barter screen trades with; empty when no barter screen is open. */
  std::string active_shop_id;

  /** The game's single dialogue-event hook, consulted for actions the built-in
   *  dispatch does not handle. Return `true` to mark the event handled.
   *
   *  This is the game's slot, never overwritten by the framework.
   */
  std::function<bool(Engine &, const dialogue::EventAction &)> on_event;

  /** The game's ruleset: the values (stats and combat, and later checks) the framework
   *  shows but never computes. An empty callback means the game supplies nothing for it.
   *
   *  This is the game's slot, never overwritten by the framework.
   */
  rules::Ruleset ruleset;

  /** Process every pending dialogue EventAction (built-in dispatch + on_event).
   *
   *  Takes the whole batch out of pending_dialogue_events before dispatching, so an event a
   *  hook queues meanwhile waits for the next call. When a hook resets the session
   *  (return_to_title(), new_game(), load_from_slot(), or anything else that calls
   *  reset_session_state()), the rest of the batch is dropped: it was raised in the session
   *  that just ended. Exposed for testability; fixed_step() calls it once per step.
   *
   *  @post pending_dialogue_events holds only the events queued during this call.
   */
  void process_events() noexcept;

  /** The gameplay framework's per-fixed-step entry point: the quick-save and quick-load keys,
   *  playtime, the fight, dropping a conversation an area change left behind, the dialogue update or
   *  interaction hand-off, event processing, starting a fight an event queued, the dialogue-box
   *  advance, the quest tick, then showing and hiding the map's conditional layers.
   *
   *  Registered as the engine's single gameplay fixed-step system, so the engine runtime never
   *  names a gameplay registry. Runs after `world::update` and before the game's
   *  `on_fixed_update`.
   */
  void fixed_step(float dt);

  /** Save the current state to the `quicksave` slot and toast the outcome.
   *
   *  fixed_step() calls this on the QuickSave action (F5); game code may also call it directly.
   *
   *  @return ok, or the save error (also surfaced as a failure toast).
   *  @post On success playthrough.last_slot is `quicksave`.
   */
  [[nodiscard]] std::expected<void, std::string> quick_save();

  /** Load the `quicksave` slot and toast the outcome.
   *
   *  fixed_step() calls this on the QuickLoad action (F9); game code may also call it directly.
   *
   *  @return ok, or the load error (also surfaced as a failure toast).
   *  @post On success playthrough.last_slot is `quicksave`.
   */
  [[nodiscard]] std::expected<void, std::string> quick_load();

  /** Write the `autosave` slot.
   *
   *  The framework never calls this; the game decides when to autosave (e.g. on a completed
   *  area transition). Writes no toast — the game decides whether to surface one.
   *
   *  @return ok, or the save error.
   *  @post On success playthrough.last_slot is `autosave`.
   */
  [[nodiscard]] std::expected<void, std::string> autosave();

  /** Open the shared yes/no confirmation modal carrying `question`.
   *
   *  Pushes GameMode Confirm; Yes runs `on_yes` and No and Back close it without running
   *  anything. Game code and the framework's Quit-to-Title path both route through here.
   *
   *  @param question Prompt drawn on the top line; shown verbatim in one line.
   *  @param on_yes   Called with this Gameplay after Confirm is popped; may be empty.
   *  @post scene.ui.top() is screens::Confirm.
   */
  void open_confirm(std::string question, std::function<void(Gameplay &)> on_yes);

  /** Open the two-pane loot screen on a container's contents.
   *
   *  Pushed over whatever is open (a dialogue included), so closing it returns there.
   *
   *  @param container_id Names the `container.<id>.item.<item id>` flags to list. There is no
   *                      container registry, so an unknown id opens an empty container.
   *  @post scene.ui.top() is screens::Loot.
   */
  void open_container(std::string container_id);

  /** Open the barter screen on a loaded shop.
   *
   *  Pushed over whatever is open (a dialogue included), so closing it returns there.
   *
   *  @return ok, or `unknown shop '<id>'` with no screen opened and no state changed.
   *  @post On success scene.ui.top() is screens::Barter.
   */
  [[nodiscard]] std::expected<void, std::string> open_shop(std::string_view shop_id);

  /** Queue `work` behind the Loading overlay and push GameMode Loading.
   *
   *  Loads are synchronous, so the work is run only after the Loading screen has drawn once:
   *  the player sees "Loading..." before a potentially slow scene rebuild. The work runs on
   *  the next step that follows a render (see advance_loading()), never before. Used by New
   *  Game, Continue and Load; portal transitions do not use it.
   *
   *  @param work Called with this Gameplay once the overlay has rendered; returns ok, or an
   *              error surfaced as a failure toast after Loading is popped.
   *  @post scene.ui.top() is screens::Loading and the work has not run.
   */
  void begin_load(std::function<std::expected<void, std::string>(Gameplay &)> work);

  /** Record that the Loading overlay has been drawn.
   *
   *  Called by the Loading screen's render; without it a long frame that runs several fixed
   *  steps before the first render would run the pending work with nothing on screen.
   */
  void notify_loading_rendered() noexcept;

  /** Run the pending load once the overlay has rendered, popping Loading first.
   *
   *  Called by the Loading screen's update. A no-op until notify_loading_rendered() has been
   *  called and a load is pending. On failure an error toast is raised with the work's
   *  message; Loading is already popped, so the player returns to the screen that started it.
   */
  void advance_loading();

  /** Move the splash past the image that has just faded out to black.
   *
   *  Fades the next image in. After the last image, releases every splash texture, pops
   *  GameMode Splash, opens the first screen (the Title, or a new playthrough when
   *  GameConfig::show_title is false) and fades it in from black.
   *
   *  @pre scene.ui.top() is screens::Splash and Engine::screen_transition is at black.
   */
  void advance_splash();

  /** Show the Credits screen with the sections loaded when the Title opened.
   *
   *  Pushes GameMode Credits. Only reachable from the Title, and only when
   *  TitleState::credits_available is true (open_title() hides the row otherwise).
   *
   *  @post scene.ui.top() is screens::Credits.
   */
  void open_credits();

  /** Show the title screen with no world loaded.
   *
   *  Refreshes Continue availability from the saves directory, puts the cursor on the first
   *  enabled row, and pushes GameMode Title. Called at boot (after any splash) when GameConfig::show_title
   *  is set and again whenever the player returns to the title.
   *
   *  @note The title runs with no world loaded: boot builds none, and return_to_title() unloads
   *  it. The screen still draws an opaque backdrop.
   *  @post engine.scene.ui.top() is screens::Title.
   */
  void open_title();

  /** Show the character sheet over the current scene.
   *
   *  Samples the character sheet's values from the FlagStore and the ruleset, then pushes
   *  GameMode Character. Only reachable from Exploring (the hotkey handler ignores it while
   *  another screen is open).
   *
   *  @post engine.scene.ui.top() is screens::Character.
   */
  void open_character_sheet();

  /** Show the game-over screen.
   *
   *  The game raises it (from a dialogue event or its own `on_fixed_update`), never the
   *  framework. Reload availability follows `playthrough.last_slot`.
   *
   *  @post `engine.scene.ui.top()` is `screens::GameOver`.
   */
  void open_game_over();

  /** Show the Save/Load slot browser in save (SaveLoadIntent::Save) or load mode.
   *
   *  Buffers the slot rows for the engine's saves directory and pushes GameMode SaveLoad on
   *  top of whatever is currently open, so Back returns there.
   *
   *  @post engine.scene.ui.top() is screens::SaveLoad.
   */
  void open_save_load(SaveLoadIntent intent);

  /** End the playthrough and show the title: clear session state, unload the world, clear
   *  the flags and the Playthrough record, then open_title(). Used by Quit to Title, Game over
   *  "Return to Title", and as the fallback when a new game or load cannot build its world.
   *
   *  @post render::mode(engine.render) is RenderMode::None, engine.flags is empty and
   *        engine.scene.ui.top() is screens::Title.
   */
  void return_to_title();

  /** Start a fresh playthrough (begin_new_playthrough), then fade it in with a toast.
   *
   *  On failure, return_to_title() and a failure toast.
   *
   *  @return ok, or the scene-rebuild error.
   *  @post On success engine.scene.ui is empty and the scene is the configured initial scene.
   */
  [[nodiscard]] std::expected<void, std::string> new_game();

  /** Load the newest valid save slot and toast the outcome.
   *
   *  @return ok when a slot was loaded, or the error; an empty save list is an error.
   *  @post On success playthrough.last_slot is the loaded slot's id.
   */
  [[nodiscard]] std::expected<void, std::string> continue_game();

  /** Write `slot_id` under the saves directory, stamping location and playtime.
   *
   *  Refused during a fight ("can't save during a fight"): a fight's state lives only in the
   *  battle, which a save doesn't hold.
   *
   *  Exposed so the Save/Load screen can write a player-chosen slot; quick_save()/autosave()
   *  route through it.
   *
   *  @post On success playthrough.last_slot is `slot_id`.
   */
  [[nodiscard]] std::expected<void, std::string> save_to_slot(std::string_view slot_id);

  /** Load `slot_id` from the saves directory.
   *
   *  Exposed so the Save/Load screen can load a player-chosen slot; quick_load() routes
   *  through it.
   *
   *  @post On success playthrough.last_slot is `slot_id`.
   */
  [[nodiscard]] std::expected<void, std::string> load_from_slot(std::string_view slot_id);

  /** Return every *screen*-scoped member to its freshly-constructed state.
   *
   *  Called after every scene replacement the framework triggers (New Game, Continue, Load,
   *  Return to Title, Game over Reload). Clears the active conversation and bound NPC, the
   *  active container and shop ids, every screen cursor and cache, the confirm modal and the
   *  UI stack. Content registries and scene flags are deliberately untouched — they are
   *  loaded content and world state, not screen state. The playthrough tier ends in
   *  return_to_title(), not here.
   *
   *  @post engine.scene.ui is empty and no screen holds a stale cursor or cache.
   */
  void reset_session_state();

private:
  /** Begin a fresh playthrough: reset flags to GameConfig::starting_flags, clear the
   *  Playthrough record and entered_from_world, build the configured initial scene, and clear
   *  session state. Shows no fade or toast; new_game() and the no-title boot add those.
   *  @return ok, or the scene-build error (the world may then be half-built).
   */
  [[nodiscard]] std::expected<void, std::string> begin_new_playthrough();

  /** Load GameConfig's splash_images; when at least one loads, push GameMode Splash and
   *  start its fade-in from black after k_splash_initial_delay_seconds of black. An image that
   *  fails to load is skipped with one warning.
   *  @return true when the splash opened, false when there is nothing to show (or no renderer).
   */
  [[nodiscard]] bool open_splash();

  /** Open what the boot leads to: the Title, or with GameConfig::show_title false a new
   *  playthrough, falling back to the Title when its scene cannot be built. Shows no fade or toast.
   */
  void open_first_screen();

  /** Play GameConfig::title_music, fading in. A no-op when no track is configured or it is
   *  already playing; a track that cannot start logs one warning.
   */
  void play_title_music();

  /** Fade the title music out; called once a playthrough's world has loaded. */
  void stop_title_music() noexcept;

  /** Load `config.paths.credits_file` into credits_screen, recording whether it succeeded
   *  in TitleState::credits_available. A missing path, unreadable file or malformed document
   *  hides the Credits row; a non-empty path that fails logs one warning. A non-empty
   *  background path is loaded through the renderer, logging one warning and leaving the flat
   *  backdrop when the image fails.
   */
  void refresh_credits();

  /** The location registry's display name for the current zone, or the raw zone id
   *  when unknown.
   */
  [[nodiscard]] std::string current_location_name() const;

  /** Advance the active dialogue conversation, restoring the bound NPC's facing and
   *  animation when it ends and closing the Dialogue screen.
   *
   *  @pre The top UI mode is screens::Dialogue.
   */
  void update_dialogue(const input::InputIntent &intent);

  /** Start a dialogue with `target`: bind it, face it toward the player, and open the
   *  Dialogue screen. A target with no loaded graph is ignored.
   *
   *  @pre The top UI mode is Exploring and `target` names a live interactable entity.
   */
  void try_interact(entities::EntityId target);

  Engine *engine_{nullptr};

  /** The compiled `when` conditions of every map layer seen so far. */
  LayerConditions layer_conditions_;

  /** Work queued by begin_load(), run by advance_loading() after the first Loading
   *  render. Empty when no load is pending.
   */
  std::function<std::expected<void, std::string>(Gameplay &)> pending_load_{};

  /** True once the Loading screen has rendered its first frame; gates advance_loading(). */
  bool loading_rendered_{false};

  /** Bumped by every reset_session_state(), so process_events() can tell that a hook
   *  ended the session partway through a batch.
   */
  std::uint64_t session_generation_{};
};

using dialogue::EventAction;

} // namespace corundum::gameplay

namespace corundum {

using gameplay::EventAction;

using world::set_flag;

} // namespace corundum
