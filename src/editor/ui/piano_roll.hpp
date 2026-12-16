#pragma once

#include <array>
#include <cstdint>

#include "../sdl_util.hpp"
#include "src/core/key.hpp"

struct SDL_Renderer;
struct SDL_Point;
struct SDL_Rect;
struct TTF_Text;

namespace seq {
class ChannelState;
}

namespace seq::editor {
class Project;
class ProjectChannel;
}

namespace seq::editor::ui {
struct Context;

class PianoRoll {
public:
	void show(Context *ctx, SDL_Rect bounds);

	void scroll_to_playhead() {
		_scroll_to_playhead = true;
	}

private:
	void update_header(Context *ctx, SDL_Rect bounds, int playhead_offset);

	void update_scroll(Context *ctx, SDL_Rect bounds, SDL_Rect grid_bounds);

	void update_grid(Context *ctx, SDL_Rect bounds);

	void commit_floating_note(Context *ctx);

	void commit_dragged_selection(Context *ctx);
	
	void commit_paste(Context *ctx, SDL_Point cell);

	void render_keys(Context *ctx, SDL_Rect bounds, SDL_Rect outer_bounds);

	void render_header(Context *ctx, SDL_Rect bounds, int playhead_offset) const;

	void render_grid(Context *ctx, SDL_Rect bounds);

	struct NoteRenderParams {
		int row = 0;
		bool active = false;
		bool left_handle_active = false;
		bool right_handle_active = false;
		float opacity = 1;
	};

	void render_note(Context *ctx, SDL_Rect bounds, NoteRenderParams params);

	SDL_Rect note_bounds(SDL_Rect grid_bounds, int col, int row, int width) const;

	int playhead_x(float playhead) const;

	SDL_Point screen_pos_to_grid_pos(SDL_Point pos, SDL_Rect bounds) const;

	SDL_Point screen_pos_cell(SDL_Point pos, SDL_Rect bounds) const;

	SDL_Point grid_pos_cell(SDL_Point pos) const;

	void clamp_selection(int max_col);

	template <typename T>
	void for_each_col(SDL_Rect bounds, const T &func) const;

	template <typename T>
	void for_each_row(SDL_Rect bounds, const T &func) const;

	template <typename T>
	void for_each_note_col(SDL_Rect bounds, int project_length, const T &func) const;

	void replace_preview_key(ChannelState &channel, KeyIndex key);

	void clear_preview_key(ChannelState &channel);

	TTF_Text *make_key_text(Context *ctx, KeyIndex idx, const Key &key);

	int _x_scale = 20;
	int _y_scale = 20;
	// _x_scroll is the horizontal scroll from the left.
	int _x_scroll = 0;
	// _y_scroll is the vertical scroll from the bottom.
	int _y_scroll = _y_scale * 12 * 4;
	double _x_scroll_anim = _x_scroll;
	double _y_scroll_anim = _y_scroll;
	int _target_x_scroll = _x_scroll;
	int _target_y_scroll = _y_scroll;
	bool _scroll_to_playhead = false;

	bool _should_play_preview_key = false;
	bool _playing_preview_key = false;
	KeyIndex _preview_key{0};

	bool _resizing_grid = false;
	int _grid_width = 0;

	bool _seeking = false;

	bool _stamping_clipboard = false;

	enum class FloatingNoteType {
		none,
		create,
		move,
		resize,
	};
	int _last_note_extent = 0;
	FloatingNoteType _floating_note_type = FloatingNoteType::none;
	int _floating_note_col = 0;
	int _floating_note_row = 0;
	int _floating_note_extent = 0;
	std::size_t _floating_note_source_col = 0;
	KeyIndex _floating_note_source_key = KeyIndex(0);
	int _floating_note_drag_origin = 0;
	bool _floating_note_extent_changed = false;

	enum class SelectionDragMode {
		none,
		move,
		clone,
		resize,
	};

	SDL_Rect _selection{};
	bool _casting_selection = false;
	SDL_Point _cast_selection_origin{};
	SelectionDragMode _selection_drag_mode = SelectionDragMode::none;
	SDL_Point _selection_drag_origin{};
	SDL_Point _selection_drag_offset{};

	std::uintptr_t _key_text_cache_font = 0;
	std::array<UniqueSDLPtr<TTF_Text>, std::size_t(key_index_max) + 1> _key_text_cache{};
};
} // namespace seq::editor::ui
