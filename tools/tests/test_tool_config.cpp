// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <doctest/doctest.h>

#include <corundum/core/environment.hpp>
#include <corundum/toolkit/host/tool_config.hpp>

#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
using corundum::toolkit::host::load_tool_config;

namespace {

fs::path make_temp_dir() {
  static int counter = 0;
  const fs::path path =
      fs::temp_directory_path() / std::format("corundum_tool_config_{}_{}", std::random_device{}(), counter++);
  fs::create_directories(path);
  return path;
}

void write_file(const fs::path &path, const std::string &contents) {
  std::ofstream out(path);
  REQUIRE(out.good());
  out << contents;
}

/** Arguments plus the argv view load_tool_config() expects.
 *
 *  A copy would leave `argv_` pointing into the source's strings, so copying is deleted, and moving
 *  too since nothing needs it.
 */
class Args {
public:
  explicit Args(std::vector<std::string> values) : values_(std::move(values)) {
    for (const std::string &value : values_)
      argv_.push_back(value.c_str());
  }

  Args(const Args &) = delete;
  Args &operator=(const Args &) = delete;
  Args(Args &&) = delete;
  Args &operator=(Args &&) = delete;
  ~Args() = default;

  [[nodiscard]] std::span<const char *const> argv() const { return argv_; }

private:
  // Declared first: `argv_` holds pointers into `values_`'s strings.
  std::vector<std::string> values_;

  std::vector<const char *> argv_;
};

/** Set an environment variable for the test's duration and restore the prior value. */
class ScopedEnv {
public:
  ScopedEnv(const char *name, const std::string &value) : name_(name), prior_(corundum::core::read_env(name)) {
    set(value);
  }

  ~ScopedEnv() {
    if (prior_)
      set(*prior_);
    else
      clear();
  }

  ScopedEnv(const ScopedEnv &) = delete;
  ScopedEnv &operator=(const ScopedEnv &) = delete;
  ScopedEnv(ScopedEnv &&) = delete;
  ScopedEnv &operator=(ScopedEnv &&) = delete;

private:
  void set(const std::string &value) {
#ifdef _WIN32
    _putenv_s(name_.c_str(), value.c_str());
#else
    // NOLINTNEXTLINE(misc-include-cleaner) — POSIX setenv lives in <stdlib.h>, pulled in via <cstdlib>.
    ::setenv(name_.c_str(), value.c_str(), 1);
#endif
  }

  void clear() {
#ifdef _WIN32
    _putenv_s(name_.c_str(), "");
#else
    // NOLINTNEXTLINE(misc-include-cleaner) — POSIX unsetenv lives in <stdlib.h>, pulled in via <cstdlib>.
    ::unsetenv(name_.c_str());
#endif
  }

  std::string name_;
  std::optional<std::string> prior_;
};

} // namespace

TEST_CASE("load_tool_config - --config resolves paths against the config's directory") {
  const fs::path dir = make_temp_dir();
  const fs::path config_path = dir / "tools.json";
  write_file(config_path, R"({
    "data_root": "data",
    "dialogue_dir": "dialogue",
    "elevation_step_px": 7.5,
    "tile_diamond_w": 96,
    "tile_diamond_h": 48
  })");

  const Args args({"tool", "--config", config_path.string()});
  const auto config = load_tool_config(args.argv());
  REQUIRE(config.has_value());

  const fs::path config_dir = fs::weakly_canonical(config_path).parent_path();
  CHECK(config->data_root == fs::weakly_canonical(config_dir / "data"));
  CHECK(config->dialogue_dir == fs::weakly_canonical(config_dir / "dialogue"));
  CHECK(config->elevation_step_px == doctest::Approx(7.5f));
  CHECK(config->tile_diamond_w == 96);
  CHECK(config->tile_diamond_h == 48);

  fs::remove_all(dir);
}

TEST_CASE("load_tool_config - missing fields fall back to defaults") {
  const fs::path dir = make_temp_dir();
  const fs::path config_path = dir / "tools.json";
  write_file(config_path, "{}");

  const Args args({"tool", "--config", config_path.string()});
  const auto config = load_tool_config(args.argv());
  REQUIRE(config.has_value());

  CHECK(config->data_root.empty());
  CHECK(config->elevation_step_px == doctest::Approx(4.f));
  CHECK(config->max_step_height == 4u);
  CHECK(config->tile_diamond_w == 128);
  CHECK(config->tile_diamond_h == 64);

  fs::remove_all(dir);
}

TEST_CASE("load_tool_config - reports a missing config file") {
  const Args args({"tool", "--config", "/corundum/definitely/not/here/tools.json"});
  const auto config = load_tool_config(args.argv());

  REQUIRE_FALSE(config.has_value());
  CHECK(config.error().starts_with("Cannot load tool config"));
}

TEST_CASE("load_tool_config - rejects a non-object JSON document") {
  const fs::path dir = make_temp_dir();
  const fs::path config_path = dir / "tools.json";
  write_file(config_path, "[1, 2, 3]");

  const Args args({"tool", "--config", config_path.string()});
  const auto config = load_tool_config(args.argv());

  REQUIRE_FALSE(config.has_value());
  CHECK(config.error() == "Tool config must be a JSON object");

  fs::remove_all(dir);
}

TEST_CASE("load_tool_config - a trailing --config is not read as one") {
  const fs::path dir = make_temp_dir();
  const fs::path config_path = dir / "tools.json";
  write_file(config_path, R"({"tile_diamond_w": 112})");

  const ScopedEnv env("CORUNDUM_TOOLS_CONFIG", config_path.string());
  const Args args({"tool", "--config"});
  // Characterization: recorded before load_tool_config took a span; a trailing flag has no path
  // after it, so the scan skips it and the load falls back to the environment.
  const auto config = load_tool_config(args.argv());

  REQUIRE(config.has_value());
  CHECK_EQ(config->tile_diamond_w, 112);

  fs::remove_all(dir);
}

TEST_CASE("load_tool_config - CORUNDUM_TOOLS_CONFIG is used when --config is absent") {
  const fs::path dir = make_temp_dir();
  const fs::path config_path = dir / "tools.json";
  write_file(config_path, R"({"tile_diamond_w": 32})");

  const ScopedEnv env("CORUNDUM_TOOLS_CONFIG", config_path.string());
  const Args args({"tool"});
  const auto config = load_tool_config(args.argv());

  REQUIRE(config.has_value());
  CHECK(config->tile_diamond_w == 32);

  fs::remove_all(dir);
}
