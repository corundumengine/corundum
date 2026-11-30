// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <expected>
#include <filesystem>
#include <span>
#include <string>

namespace corundum::toolkit::host {

/** Editor tool configuration, loaded by `load_tool_config()`; tools read this, not `GameConfig`.
 *
 *  All relative paths are resolved against the config file's parent directory, so tools can find
 *  data regardless of CWD.
 */
struct ToolConfig {
  std::filesystem::path data_root;
  std::filesystem::path font_path;
  std::filesystem::path icons_font_path;
  std::filesystem::path theme_path;
  std::filesystem::path dialogue_dir;
  std::filesystem::path quests_dir;
  float elevation_step_px = 4.f;
  unsigned int max_step_height = 4;

  /** Tile diamond size in pixels, for tools that draw ground geometry at true scale — the
   *  footprint a character sheet declares, for instance. Set from tools.json; keep it in
   *  step with the project's tilemap diamonds.
   */
  int tile_diamond_w = 128;
  int tile_diamond_h = 64;
};

/** Load ToolConfig from a JSON file.
 *
 *  Resolution chain:
 *    1. --config <path> from command line
 *    2. CORUNDUM_TOOLS_CONFIG environment variable
 *    3. tools/tools.json (CWD-relative)
 *
 *  All relative paths in the JSON are resolved against the config file's parent
 *  directory. If font_path, icons_font_path or theme_path point to a non-existent
 *  file, the helper falls back to tools/toolkit/assets/{default} relative to the CWD.
 *
 *  @param args `main`'s arguments, passed as `{argv, argc}`.
 *  @pre `args` is empty or starts with the program name, which the `--config` scan skips.
 *  @return ToolConfig on success, or an error message string on failure.
 */
[[nodiscard]] std::expected<ToolConfig, std::string> load_tool_config(std::span<const char *const> args);

} // namespace corundum::toolkit::host
