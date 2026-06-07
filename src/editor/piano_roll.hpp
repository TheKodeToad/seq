#pragma once

class EditorProgram;
class EditorInstance;
struct SDL_Renderer;
struct SDL_FRect;

class PianoRoll {
public:
	void render(EditorProgram &prg, EditorInstance &inst, SDL_FRect region);

private:
	void render_grid(EditorProgram &prg, EditorInstance &inst, SDL_FRect region);
	void render_keys(EditorProgram &prg, EditorInstance &inst, SDL_FRect region);
	void handle_scroll(EditorInstance &inst, SDL_FRect region);

	int _x_scale = 25;
	int _y_scale = 15;
	// _x_scroll is the horizontal scroll from the left.
	int _x_scroll = 0;
	// _y_scroll is the vertical scroll from the bottom.
	int _y_scroll = _y_scale * 12 * 4;

	template <typename T>
	void for_each_col(SDL_FRect region, const T &func /* (float x, int cell_x) -> bool */);

	template <typename T>
	void for_each_row(SDL_FRect region, const T &func /* (float y, int cell_y) -> bool */);

	void replace_preview_key(EditorInstance &inst, int key);
	void clear_preview_key(EditorInstance &inst);

	bool _playing_preview_key = false;
	int _preview_key;

	int _last_note_extent = 0;
	bool _has_floating_note = false;
	int _floating_note_x;
	int _floating_note_y;
	int _floating_note_extent;
	bool _floating_note_extent_changed;
};
