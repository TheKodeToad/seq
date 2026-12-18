#pragma once

#include <string_view>

namespace seq::editor {
enum class ResID {
	font_ui,
	icon_channel_muted,
	icon_channel_unmuted,
	icon_channel_ghost_notes_off,
	icon_channel_ghost_notes_on,
	icon_clock_digits,
	icon_theme_dark,
	icon_theme_follow_device,
	icon_theme_light,
	icon_dropdown,
	icon_envelope_restart_point,
	icon_file_export,
	icon_file_new,
	icon_file_open,
	icon_file_save,
	icon_file_save_as,
	icon_message_box_error,
	icon_message_box_warning,
	icon_pause,
	icon_play,
	icon_playhead_stem,
	icon_preferences,
	icon_properties,
	icon_redo,
	icon_resize_horizontal,
	icon_rewind,
	icon_selection_clear,
	icon_selection_duration,
	icon_selection_move,
	icon_set_envelope,
	icon_set_envelope_done,
	icon_tab_close,
	icon_tab_close_unsaved,
	icon_tab_left,
	icon_tab_playing,
	icon_tab_right,
	icon_tick,
	icon_undo,
	icon_wave_pulse,
	icon_wave_saw,
	icon_wave_sine,
	icon_wave_tri,
	icon_wave_custom,
	theme_dark,
	theme_light,
	end,
};

struct ResData {
	std::string_view filename;
	std::string_view content;

	static constexpr int count = int(ResID::end);

	// get returns the EditorRes by the specified ID.
	// The ID must be in the range [0, EditorRes::end).
	static ResData get(ResID id);
};
} // namespace seq::editor
