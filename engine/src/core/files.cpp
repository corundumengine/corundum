// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <cctype>
#include <corundum/core/files.hpp>
#include <expected>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace corundum::core {

namespace {

/** Why `dir` can't be listed: it is missing, unreadable or not a directory. */
std::expected<void, std::string> check_listable(const std::filesystem::path &dir) {
  std::error_code ec;
  const std::filesystem::file_status dir_status = std::filesystem::status(dir, ec);
  if (ec)
    return std::unexpected(std::format("Error accessing {}: {}", dir.string(), ec.message()));
  if (dir_status.type() == std::filesystem::file_type::not_found)
    return std::unexpected(std::format("Directory does not exist: {}", dir.string()));
  if (!std::filesystem::is_directory(dir_status))
    return std::unexpected(std::format("Path is not a directory: {}", dir.string()));
  return {};
}

/** The listing row for `entry`, or nullopt when its type can't be read or the extension filter
 *  drops it. Directories always pass the filter.
 */
std::optional<DirEntry> make_entry(const std::filesystem::directory_entry &entry, const ListOptions &options) {
  const std::filesystem::path &path = entry.path();
  std::error_code ec;
  const bool is_dir = entry.is_directory(ec);
  if (ec)
    return std::nullopt;
  const bool filter_applies = !is_dir && !options.extensions.empty();
  const auto matches = [&path](std::string_view ext) { return has_extension(path, ext); };
  if (filter_applies && std::ranges::none_of(options.extensions, matches))
    return std::nullopt;
  return DirEntry{.is_dir = is_dir, .name = path.filename().string(), .path = path};
}

/** The rows `make_entry` keeps from walking `dir` with `Iterator`, in walk order, or the error
 *  that stopped the walk.
 */
template <typename Iterator>
std::expected<std::vector<DirEntry>, std::error_code> walk_with(const std::filesystem::path &dir,
                                                                const ListOptions &options) {
  std::vector<DirEntry> entries;
  std::error_code ec;
  for (Iterator it(dir, ec), end; it != end && !ec; it.increment(ec)) {
    if (std::optional<DirEntry> entry = make_entry(*it, options))
      entries.push_back(std::move(*entry));
  }
  if (ec)
    return std::unexpected(ec);
  return entries;
}

/** Walk `dir`'s children, or its whole subtree when `options.recursive` is set. */
std::expected<std::vector<DirEntry>, std::error_code> walk(const std::filesystem::path &dir,
                                                           const ListOptions &options) {
  if (options.recursive)
    return walk_with<std::filesystem::recursive_directory_iterator>(dir, options);
  return walk_with<std::filesystem::directory_iterator>(dir, options);
}

/** `extension` without its leading dot, if it has one. */
std::string_view strip_leading_dot(std::string_view extension) noexcept {
  std::string_view stripped{extension};
  if (stripped.starts_with('.'))
    stripped.remove_prefix(1);
  return stripped;
}

} // namespace

std::expected<std::vector<DirEntry>, std::string> list_dir_entries(const std::filesystem::path &dir,
                                                                   const ListOptions &options) {
  if (std::expected<void, std::string> listable = check_listable(dir); !listable)
    return std::unexpected(std::move(listable).error());

  std::expected<std::vector<DirEntry>, std::error_code> walked = walk(dir, options);
  if (!walked)
    return std::unexpected(std::format("Error walking {}: {}", dir.string(), walked.error().message()));

  std::vector<DirEntry> entries = std::move(*walked);
  std::ranges::sort(entries, [](const DirEntry &a, const DirEntry &b) {
    if (a.is_dir != b.is_dir)
      return a.is_dir;
    return a.name < b.name;
  });
  return entries;
}

bool has_extension(const std::filesystem::path &path, std::string_view ext) noexcept {
  const std::string actual = path.extension().string();
  const std::string_view actual_ext = strip_leading_dot(actual);
  const std::string_view expected_ext = strip_leading_dot(ext);
  if (actual_ext.size() != expected_ext.size())
    return false;
  return std::ranges::equal(actual_ext, expected_ext,
                            [](unsigned char a, unsigned char b) { return std::tolower(a) == std::tolower(b); });
}

} // namespace corundum::core
