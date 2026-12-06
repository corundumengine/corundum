// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#include <corundum/toolkit/widgets/list.hpp>
#include <corundum/toolkit/widgets/scoped.hpp>
#include <cstddef>
#include <imgui.h>
#include <string>
#include <string_view>

namespace corundum::toolkit::widgets::detail {

bool selectable_row(std::size_t row, std::string_view label, bool is_highlighted) {
  const ScopedId row_id{index_from_row(row)};

  // Selectable takes a NUL-terminated label, which a string_view doesn't promise.
  const std::string label_text{label};
  return ImGui::Selectable(label_text.c_str(), is_highlighted);
}

} // namespace corundum::toolkit::widgets::detail
