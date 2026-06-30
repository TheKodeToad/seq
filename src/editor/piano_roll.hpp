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
	int x_scale = 15;
	int y_scale = 15;
	// x_scroll is the horizontal scroll from the left.
	int x_scroll = 0;
	// y_scroll is the vertical scroll from the bottom.
	int y_scroll = y_scale * 12 * 4;
	double x_scale_anim = x_scale;
	double x_scroll_anim = x_scroll;
	double y_scroll_anim = y_scroll;
	int target_x_scale = x_scale;
	int target_x_scroll = x_scroll;
	int target_y_scroll = y_scroll;

	bool playing_preview_key = false;
	KeyIndex preview_key{0};

	bool seeking = false;
		
	int last_note_extent = 0;
	bool has_floating_note = false;
	int floating_note_col = 0;
	int floating_note_row = 0;
	int floating_note_extent = 0;
	bool floating_note_extent_changed = false;

	TTF_Text *key_text_cache[KEY_INDEX_MAX + 1];
};

PianoRoll piano_roll_init();

void piano_roll_deinit(PianoRoll *roll);

void piano_roll_render(PianoRoll *roll, EditorProgram *prg, EditorInstance *inst, SDL_FRect bounds);
