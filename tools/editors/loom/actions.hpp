// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include "editor_state.hpp"
#include <corundum/toolkit/host/tool_host.hpp>

namespace tools::loom {

void action_open(EditorState &state);
void action_save_as(EditorState &state);
void action_save(EditorState &state, corundum::toolkit::host::ToolHost &host);

/** Replaces the open document with an empty, untitled one of `kind`, with no unsaved changes and a fresh undo
 *  history. Prompts nothing and leaves the window title alone; `start_untitled_document` sets the title.
 */
void start_new_document(EditorState &state, DocumentKind kind);

/** Starts an empty, untitled document of `kind`, as `start_new_document` does, and names it in the window title. */
void start_untitled_document(EditorState &state, corundum::toolkit::host::ToolHost &host, DocumentKind kind);

/** Starts an untitled document of `kind` at once when the open one has no unsaved changes; otherwise asks first,
 *  through the Unsaved Changes##new dialog the root window draws.
 */
void request_new_document(EditorState &state, corundum::toolkit::host::ToolHost &host, DocumentKind kind);

/** Quits at once when the document has no unsaved changes; otherwise asks first, through the Unsaved Changes dialog
 *  the root window draws. Used by File > Quit, Ctrl+Q and the window's close request.
 */
void request_quit(EditorState &state, bool &running);

} // namespace tools::loom
