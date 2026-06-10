#pragma once

#include "src/core/key.hpp"

class EditorProgram;
class EditorInstance;
struct SDL_Renderer;
struct SDL_FPoint;
struct SDL_FRect;

class PianoRoll {
public:
	void render(EditorProgram &prg, EditorInstance &inst, SDL_FRect bounds);

private:
	void render_keys(EditorProgram &prg, EditorInstance &inst, SDL_FRect bounds) const;
	void render_grid(EditorProgram &prg, EditorInstance &inst, SDL_FRect bounds);
	void handle_scroll(EditorInstance &inst, SDL_FRect bounds);

	int _x_scale = 35;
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

	SDL_FRect note_bounds(SDL_FRect grid_bounds, int col, int row, int width) const;

	int hovered_col(SDL_FPoint mouse_pos, SDL_FRect bounds) const;

	int hovered_row(SDL_FPoint mouse_pos, SDL_FRect bounds) const;

	template <typename T>
	void for_each_col(SDL_FRect bounds, const T &func) const;

	template <typename T>
	void for_each_row(SDL_FRect bounds, const T &func) const;

	bool _playing_preview_key = false;
	KeyIndex _preview_key{0};

	void replace_preview_key(EditorInstance &inst, KeyIndex key);
	void clear_preview_key(EditorInstance &inst);

	int _last_note_extent = 0;
	bool _has_floating_note = false;
	int _floating_note_col = 0;
	int _floating_note_row = 0;
	int _floating_note_extent = 0;
	bool _floating_note_extent_changed = false;
};
