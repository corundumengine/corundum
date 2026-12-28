// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <doctest/doctest.h>

#include "memory_content_source.hpp"
#include "temp_dir.hpp"
#include <corundum/core/math/vec.hpp>
#include <corundum/gameplay/codex/codex.hpp>
#include <corundum/gameplay/codex/loader.hpp>
#include <corundum/gameplay/codex/registry.hpp>
#include <corundum/gameplay/screens/codex.hpp>
#include <corundum/input/physical_input.hpp>
#include <corundum/platform/renderer.hpp>
#include <corundum/ui/font_family.hpp>
#include <corundum/ui/panel_style.hpp>
#include <corundum/world/flags.hpp>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "ui/recording_renderer.hpp"

using corundum::test::disk;

namespace fs = std::filesystem;
namespace codex = corundum::gameplay::codex;

namespace {

void write_file(const fs::path &p, std::string_view content) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p);
  f << content;
}

corundum::test::TempDir temp_dir(std::string_view tag) {
  return corundum::test::TempDir{"crpg_test_codex_", tag};
}

} // namespace

TEST_CASE("codex loader: parses entries and preserves category and body") {
  const auto dir = temp_dir("load");
  const auto path = dir / "greyhollow.json";
  write_file(path, R"({
    "schema_version": 1,
    "entries": [
      { "id": "village", "title": "Greyhollow", "category": "Places", "body": "A frontier village." },
      { "id": "ember", "title": "The Hearth-Ember", "body": "A warm stone." }
    ]
  })");

  const auto result = codex::Loader{}.load(disk(), path);
  REQUIRE(result.has_value());
  REQUIRE(result->size() == 2);
  CHECK((*result)[0].id == "village");
  CHECK((*result)[0].title == "Greyhollow");
  CHECK((*result)[0].category == "Places");
  CHECK((*result)[0].body == "A frontier village.");
  // An entry with no category loads with an empty one; the UI groups it under "Lore".
  CHECK((*result)[1].category.empty());
}

TEST_CASE("codex loader: schema failures are reported") {
  const auto dir = temp_dir("errors");
  const auto bad_version_path = dir / "bad_version.json";
  const auto missing_title_path = dir / "missing_title.json";
  const auto no_entries_path = dir / "no_entries.json";
  write_file(bad_version_path, R"({"schema_version":2,"entries":[]})");
  write_file(missing_title_path, R"({"schema_version":1,"entries":[{"id":"x"}]})");
  write_file(no_entries_path, R"({"schema_version":1})");

  const auto bad_version = codex::Loader{}.load(disk(), bad_version_path);
  REQUIRE_FALSE(bad_version.has_value());
  CHECK_EQ(bad_version.error(),
           std::format("Codex '{}' has schema_version 2, newer than this engine supports (max 1) — update the engine",
                       bad_version_path.string()));

  const auto missing_title = codex::Loader{}.load(disk(), missing_title_path);
  REQUIRE_FALSE(missing_title.has_value());
  CHECK_MESSAGE(missing_title.error().starts_with(std::format("[schema] {}: ", missing_title_path.string())),
                missing_title.error());
  CHECK_MESSAGE(missing_title.error().find("required property 'title' not found") != std::string::npos,
                missing_title.error());

  const auto no_entries = codex::Loader{}.load(disk(), no_entries_path);
  REQUIRE_FALSE(no_entries.has_value());
  CHECK_MESSAGE(no_entries.error().starts_with(std::format("[schema] {}: ", no_entries_path.string())),
                no_entries.error());
  CHECK_MESSAGE(no_entries.error().find("required property 'entries' not found") != std::string::npos,
                no_entries.error());
}

TEST_CASE("codex registry: loads a directory and skips duplicates") {
  const auto dir = temp_dir("registry");
  write_file(dir / "a.json", R"({
    "schema_version": 1,
    "entries": [ { "id": "a", "title": "A" }, { "id": "shared", "title": "First" } ]
  })");
  write_file(dir / "b.json", R"({
    "schema_version": 1,
    "entries": [ { "id": "b", "title": "B" }, { "id": "shared", "title": "Second" } ]
  })");

  codex::Registry registry;
  CHECK(registry.load_all(disk(), dir.path()) == 3);
  REQUIRE(registry.find("shared") != nullptr);
  CHECK(registry.find("shared")->title == "First");
}

TEST_CASE("build_codex_entries: only unlocked entries, ordered by (category, title)") {
  codex::Registry registry;
  registry.add(codex::CodexEntry{.category = "Places", .id = "z", .title = "Zeta"});
  registry.add(codex::CodexEntry{.category = "Places", .id = "a", .title = "Alpha"});
  registry.add(codex::CodexEntry{.category = "Lore", .id = "m", .title = "Mu"});
  registry.add(codex::CodexEntry{.id = "locked", .title = "Hidden"});

  corundum::world::FlagStore flags;
  corundum::world::set_flag(flags, codex::flag_key("z"));
  corundum::world::set_flag(flags, codex::flag_key("a"));
  corundum::world::set_flag(flags, codex::flag_key("m"));

  const std::vector<codex::CodexEntry> entries = corundum::gameplay::screens::build_codex_entries(registry, flags);
  REQUIRE(entries.size() == 3);
  CHECK(entries[0].title == "Mu");    // category "Lore" sorts before "Places"
  CHECK(entries[1].title == "Alpha"); // then title order within Places
  CHECK(entries[2].title == "Zeta");
}

TEST_CASE("refresh_codex: rebuilds only while dirty") {
  codex::Registry registry;
  registry.add(codex::CodexEntry{.id = "a", .title = "A"});

  corundum::world::FlagStore flags;
  corundum::gameplay::screens::CodexState state{};
  corundum::gameplay::screens::refresh_codex(state, registry, flags);
  CHECK(state.entries.empty());
  CHECK_FALSE(state.dirty);

  // An unlock without marking dirty is deliberately not observed — the cache stands.
  corundum::world::set_flag(flags, codex::flag_key("a"));
  corundum::gameplay::screens::refresh_codex(state, registry, flags);
  CHECK(state.entries.empty());

  corundum::gameplay::screens::codex_mark_dirty(state);
  corundum::gameplay::screens::refresh_codex(state, registry, flags);
  REQUIRE(state.entries.size() == 1);
  CHECK(state.entries[0].title == "A");
}

TEST_CASE("codex_panel_render: title uses UI font, body markup uses Quest family styles") {
  using corundum::test::make_border;
  using corundum::test::RecordingRenderer;

  RecordingRenderer renderer;
  corundum::ui::PanelStyle style{};
  const corundum::ui::FontFamily quest_fonts = corundum::test::make_font_family(5);
  const corundum::ui::FontFamily ui_fonts = corundum::test::make_font_family(10);
  style.fonts[static_cast<std::size_t>(corundum::ui::FontRole::Quest)] = quest_fonts;
  style.fonts[static_cast<std::size_t>(corundum::ui::FontRole::Ui)] = ui_fonts;

  const corundum::gameplay::screens::CodexState state{
      .entries = {{.body = "A **quiet** village.", .id = "village", .title = "Greyhollow"}},
  };

  corundum::gameplay::screens::codex_panel_render(renderer, style, make_border(), state, {.x = 1280.f, .y = 720.f});

  const auto find_text = [&](std::string_view text) -> const corundum::platform::DrawText * {
    for (const auto &call : renderer.log) {
      if (const auto *drawn = std::get_if<corundum::platform::DrawText>(&call); drawn != nullptr && drawn->text == text)
        return drawn;
    }
    return nullptr;
  };

  const auto *title = find_text("Codex");
  REQUIRE(title != nullptr);
  CHECK(title->font_id == ui_fonts.get(corundum::ui::FontStyle::Bold));

  const auto *bold = find_text("quiet");
  const auto *regular = find_text("A ");
  REQUIRE(bold != nullptr);
  REQUIRE(regular != nullptr);
  CHECK(bold->font_id == quest_fonts.get(corundum::ui::FontStyle::Bold));
  CHECK(regular->font_id == quest_fonts.get(corundum::ui::FontStyle::Regular));
  CHECK(find_text("**quiet**") == nullptr); // markup stripped from the drawn text
}

TEST_CASE("codex_panel_render: the footer offers only Close, since the cursor already shows an entry") {
  corundum::test::RecordingRenderer renderer;
  const corundum::gameplay::screens::CodexState state{
      .entries = {{.body = "A quiet village.", .id = "village", .title = "Greyhollow"}},
  };

  corundum::gameplay::screens::codex_panel_render(renderer, {}, corundum::test::make_border(), state,
                                                  {.x = 1280.f, .y = 720.f});

  CHECK(std::ranges::any_of(renderer.log, [](const auto &call) {
    const auto *drawn = std::get_if<corundum::platform::DrawText>(&call);
    return drawn != nullptr && drawn->text == "Esc Close";
  }));
}

TEST_CASE("codex_panel_render: a long body stays inside its pane") {
  using corundum::platform::DrawText;

  corundum::test::RecordingRenderer renderer;
  const corundum::ui::PanelStyle style{};
  const corundum::core::math::Vec2 viewport{.x = 1280.f, .y = 720.f};
  const std::string word(60, 'x');
  std::string body;
  for (int i = 0; i < 40; ++i)
    body += word + " ";
  const corundum::gameplay::screens::CodexState state{
      .entries = {{.body = body, .id = "village", .title = "Greyhollow"}},
  };

  corundum::gameplay::screens::codex_panel_render(renderer, style, corundum::test::make_border(), state, viewport);

  const corundum::gameplay::screens::CodexLayout layout = corundum::gameplay::screens::codex_panel_layout(
      renderer, style, state, viewport, corundum::input::InputDevice::Keyboard);
  int drawn_lines = 0;
  float last_line_y = 0.f;
  for (const auto &call : renderer.log) {
    if (const auto *drawn = std::get_if<DrawText>(&call); drawn != nullptr && drawn->text.starts_with(word)) {
      ++drawn_lines;
      last_line_y = drawn->position.y;
    }
  }
  CHECK_EQ(drawn_lines, 14);
  CHECK_EQ(layout.max_body_scroll, 26.f); // 40 lines, 14 of them visible
  CHECK(last_line_y + style.line_spacing <= layout.body_rect.pos.y + layout.body_rect.height);
}

TEST_CASE("codex::Registry: load_all reads entries from an in-memory content source") {
  corundum::test::MemoryContentSource source;
  source.add("codex/a.json", R"({"schema_version":1,"entries":[{"id":"a","title":"A"}]})");

  codex::Registry registry;
  CHECK(registry.load_all(source, "codex") == 1);
}
