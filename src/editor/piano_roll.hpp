#pragma once

#include "sdl_util.hpp"
#include "src/core/key.hpp"

class ChannelState;
struct EditorProgram;
struct EditorInstance;
struct SDL_Renderer;
struct SDL_FPoint;
struct SDL_FRect;
struct TTF_Text;

struct PianoRoll {
	int x_scale;
	int y_scale;
	// x_scroll is the horizontal scroll from the left.
	int x_scroll;
	// y_scroll is the vertical scroll from the bottom.
	int y_scroll;
	double x_scale_anim;
	double x_scroll_anim;
	double y_scroll_anim;
	int target_x_scale;
	int target_x_scroll;
	int target_y_scroll;

	bool playing_preview_key;
	KeyIndex preview_key;

	bool seeking;
		
	int last_note_extent;
	bool has_floating_note;
	int floating_note_col;
	int floating_note_row;
	int floating_note_extent;
	bool floating_note_extent_changed;

	TTF_Text *key_text_cache[KEY_INDEX_MAX + 1];
};

PianoRoll piano_roll_init();

void piano_roll_deinit(const PianoRoll *roll);

void piano_roll_render(PianoRoll *roll, EditorProgram *prg, EditorInstance *inst, SDL_FRect bounds);
