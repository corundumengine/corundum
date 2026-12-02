// SPDX-FileCopyrightText: 2026 Gentle Lion Studios, Inc.
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include "editor_state.hpp"

namespace tools::spritesmith {

/** Number of frame columns in the current grid.
 *
 *  Sprite sheets use the authored state.columns; character sheets derive the
 *  column count from the image footprint, offsets, and spacing.
 *
 *  @param state Editor state to query.
 *  @return Column count, or 0 when no grid fits.
 */
[[nodiscard]] inline int sheet_cols(const EditorState &state) {
  if (state.mode == SheetMode::SpriteSheet)
    return state.columns;
  const int step = state.frame_width + state.spacing_x;
  if (step <= 0 || state.image_pixel_w <= state.offset_x)
    return 0;
  return (state.image_pixel_w - state.offset_x + state.spacing_x) / step;
}

/** Number of frame rows in the current grid.
 *
 *  Sprite sheets use the authored state.rows; character sheets derive the row
 *  count from the image footprint, offsets, and spacing.
 *
 *  @param state Editor state to query.
 *  @return Row count, or 0 when no grid fits.
 */
[[nodiscard]] inline int sheet_rows(const EditorState &state) {
  if (state.mode == SheetMode::SpriteSheet)
    return state.rows;
  const int step = state.frame_height + state.spacing_y;
  if (step <= 0 || state.image_pixel_h <= state.offset_y)
    return 0;
  return (state.image_pixel_h - state.offset_y + state.spacing_y) / step;
}

/** True when the user is actively recording frames in the current mode.
 *
 *  @param state Editor state to query.
 *  @return Recording flag for the active sheet mode.
 */
[[nodiscard]] inline bool is_recording(const EditorState &state) {
  return (state.mode == SheetMode::Character && state.anim_recording) ||
         (state.mode == SheetMode::SpriteSheet && state.clip_recording) ||
         (state.mode == SheetMode::Atlas && state.atlas_clip_recording);
}

/** The atlas clips and the clip selection, as one undo entry. */
[[nodiscard]] inline AtlasClipDoc make_atlas_undo_doc(const EditorState &state) {
  return {.clips = state.atlas_clips, .selected_clip = state.selected_atlas_clip};
}

/** Marks the atlas document changed and records it as an undo checkpoint. Call after an edit, never before. */
inline void record_atlas_edit(EditorState &state) {
  state.dirty = true;
  state.atlas_undo.push(make_atlas_undo_doc(state));
}

/** Starts a new atlas undo history at the document as it is now. Call after loading an atlas. */
inline void reset_atlas_undo(EditorState &state) {
  state.atlas_undo.reset(make_atlas_undo_doc(state));
}

} // namespace tools::spritesmith
