#pragma once

#include <string_view>

namespace seq::editor {
enum class EditorRes {
	font_ui,
	icon_message_box_warning,
	icon_message_box_error,
	icon_file_new,
	icon_file_open,
	icon_file_save,
	icon_file_save_as,
	icon_file_export,
	icon_undo,
	icon_redo,
	icon_pause,
	icon_play,
	icon_clock_digits,
	icon_rewind,
	icon_channel_muted,
	icon_channel_unmuted,
	icon_playhead_stem,
	icon_selection_clear,
	icon_selection_duration,
	icon_selection_move,
	icon_wave_pulse,
	icon_wave_saw,
	icon_wave_sine,
	icon_wave_tri,
	theme_dark,
	end,
};

struct EditorResData {
	std::string_view filename;
	std::string_view content;

	static constexpr int count = int(EditorRes::end);

	// get returns the EditorRes by the specified ID.
	// The ID must be in the range [0, EditorRes::end).
	static EditorResData get(EditorRes id);
};
} // namespace seq::editor
