// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "editor_state.hpp"
#include <corundum/toolkit/widgets/ui_theme.hpp>

namespace tools::loom {

void render_inspector(EditorState &state, const corundum::toolkit::widgets::ThemeColors &theme, float width,
                      float height = -1.f);

} // namespace tools::loom
