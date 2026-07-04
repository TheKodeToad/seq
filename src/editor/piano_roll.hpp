#pragma once

#include <array>

#include "sdl_util.hpp"
#include "src/core/key.hpp"

class ChannelState;
class EditorProgram;
class EditorInstance;
class ProjectChannel;
struct SDL_Renderer;
struct SDL_FPoint;
struct SDL_FRect;
struct TTF_Text;

class PianoRoll {
public:
	void update(EditorProgram &prg, EditorInstance &inst, SDL_FRect bounds);

	void render(EditorProgram &prg, EditorInstance &inst, SDL_FRect bounds);

private:
	void update_header(EditorInstance &inst, SDL_FRect bounds, float playhead_offset);

	void update_scroll(EditorInstance &inst, SDL_FRect bounds);

	void update_grid(EditorInstance &inst, SDL_FRect bounds);

	void render_keys(EditorProgram &prg, EditorInstance &inst, SDL_FRect bounds);

	void render_header(EditorProgram &prg, EditorInstance &inst, SDL_FRect bounds, float playhead_offset) const;

	void render_grid(EditorProgram &prg, EditorInstance &inst, SDL_FRect bounds);

	void render_note(EditorProgram &prg, EditorInstance &inst, SDL_FRect bounds, int row, bool active, bool left_handle_active = false, bool right_handle_active = false);

	SDL_FRect note_bounds(SDL_FRect grid_bounds, int col, int row, int width) const;

	float playhead_x(float playhead) const;

	int hovered_col(float mouse_x, SDL_FRect bounds) const;

	int hovered_row(float mouse_y, SDL_FRect bounds) const;

	template <typename T>
	void for_each_col(SDL_FRect bounds, const T &func) const;

	template <typename T>
	void for_each_row(SDL_FRect bounds, const T &func) const;

	template <typename T>
	void for_each_note_col(SDL_FRect bounds, const ProjectChannel &channel, const T &func) const;

	void replace_preview_key(ChannelState &channel, KeyIndex key);

	void clear_preview_key(ChannelState &channel);

	TTF_Text *make_key_text(EditorProgram &prg, EditorInstance &inst, KeyIndex idx, const Key &key);

	int _x_scale = 15;
	int _y_scale = 15;
	// _x_scroll is the horizontal scroll from the left.
	int _x_scroll = 0;
	// _y_scroll is the vertical scroll from the bottom.
	int _y_scroll = _y_scale * 12 * 4;
	double _x_scale_anim = _x_scale;
	double _x_scroll_anim = _x_scroll;
	double _y_scroll_anim = _y_scroll;
	int _target_x_scale = _x_scale;
	int _target_x_scroll = _x_scroll;
	int _target_y_scroll = _y_scroll;

	bool _playing_preview_key = false;
	KeyIndex _preview_key{0};

	bool _seeking = false;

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

	std::array<UniqueSDLPtr<TTF_Text>, std::size_t(key_index_max) + 1> _key_text_cache{};
};
