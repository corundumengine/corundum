// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <expected>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace corundum::core {

/** One directory entry as returned by list_dir_entries(). */
struct DirEntry {
  /** True if this entry is a directory. */
  bool is_dir;

  /** Filename component only. */
  std::string name;

  /** Full path of the entry. */
  std::filesystem::path path;
};

/** Options controlling how list_dir_entries() walks a directory. */
struct ListOptions {
  /** Extensions to include; empty matches all. Compared case-insensitively, leading dot optional. */
  std::vector<std::string_view> extensions = {};

  /** If true, walk subdirectories recursively. Subdirectories themselves are always reported;
   *  the `extensions` filter applies only to non-directory entries.
   */
  bool recursive = false;
};

/** Return the immediate children (or recursive subtree) of `dir` as DirEntry.
 *
 *  Returned entries are sorted directories-first, then alphabetically by `name`. On a missing
 *  directory, a path that exists but isn't a directory, or an iteration error, the returned
 *  expected holds an error string, never an empty list.
 *
 *  @param dir Directory to list.
 *  @param options Listing options (recursive walk, extension filter).
 *  @return Sorted directory entries, or an error message.
 */
[[nodiscard]] std::expected<std::vector<DirEntry>, std::string> list_dir_entries(const std::filesystem::path &dir,
                                                                                 const ListOptions &options = {});

/** Check whether `path`'s extension matches `ext`.
 *
 *  Comparison is case-insensitive and ignores a leading dot on either side, so both "json" and
 *  ".json" match "foo.JSON".
 *
 *  @param path Path to test.
 *  @param ext Expected extension (leading dot optional).
 *  @return True if the path's extension matches.
 */
[[nodiscard]] bool has_extension(const std::filesystem::path &path, std::string_view ext) noexcept;

} // namespace corundum::core
