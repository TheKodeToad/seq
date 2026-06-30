#include <math.h>

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

#include "editor.hpp"
#include "piano_roll.hpp"
#include "sdl_util.hpp"
#include "src/core/key.hpp"

PianoRoll piano_roll_init() {
	PianoRoll roll = {0};
	roll.x_scale = 15;
	roll.y_scale = 15;
	roll.y_scroll = roll.y_scale * 12 * 4;
	roll.x_scale_anim = roll.x_scale;
	roll.x_scroll_anim = roll.x_scroll;
	roll.y_scroll_anim = roll.y_scroll;
	roll.target_x_scale = roll.x_scale;
	roll.target_x_scroll = roll.x_scroll;
	roll.target_y_scroll = roll.y_scroll;
	return roll;
}

void piano_roll_deinit(const PianoRoll *roll) {
	for (size_t i = 0; i < COUNT_OF(roll->key_text_cache); ++i) {
		TTF_DestroyText(roll->key_text_cache[i]);
	}
}

static double step_scroll(double current, double target, double delta) {
	// https://stackoverflow.com/a/2666355
	double factor = pow(.75, delta * 60);
	return ((current - target) * factor) + target;
}

static void piano_roll_handle_scroll(PianoRoll *roll, EditorInstance *inst, SDL_FRect bounds) {
	if (hovering_rect(inst->mouse_pos, bounds)) {
		if (inst->keyboard[SDL_SCANCODE_LCTRL]) {
			roll->target_x_scale += (int)((inst->mouse_wheel.x + inst->mouse_wheel.y) * 5);
			if (roll->target_x_scale < 5) {
				roll->target_x_scale = 5;
			}
		} else {
			auto scroll_x = (int)(inst->mouse_wheel.x * 50);
			auto scroll_y = (int)(inst->mouse_wheel.y * -50);

			if (inst->keyboard[SDL_SCANCODE_LSHIFT]) {
				roll->target_x_scroll += scroll_y;
				roll->target_y_scroll -= scroll_x;
			} else {
				roll->target_x_scroll += scroll_x;
				roll->target_y_scroll -= scroll_y;
			}
		}

		if (editor_instance_mouse_button_down(inst, SDL_BUTTON_MIDDLE)) {
			roll->target_x_scroll -= (int)inst->mouse_moved.x;
			roll->target_y_scroll += (int)inst->mouse_moved.y;
		}
	}

	if (roll->target_x_scroll < 0) {
		roll->target_x_scroll = 0;
	}
	if (roll->target_y_scroll < 0) {
		roll->target_y_scroll = 0;
	}

	int max_y_scroll = (int)((float)(roll->y_scale * ((int)KEY_INDEX_MAX + 1)) - bounds.h);
	if (roll->target_y_scroll > max_y_scroll) {
		roll->target_y_scroll = max_y_scroll;
	}

	roll->x_scroll_anim = step_scroll(roll->x_scroll_anim, roll->target_x_scroll, inst->delta_time);
	roll->y_scroll_anim = step_scroll(roll->y_scroll_anim, roll->target_y_scroll, inst->delta_time);
	roll->x_scroll = (int)round(roll->x_scroll_anim);
	roll->y_scroll = (int)round(roll->y_scroll_anim);

	roll->x_scale_anim = step_scroll(roll->x_scale_anim, roll->target_x_scale, inst->delta_time);
	roll->x_scale = (int)round(roll->x_scale_anim);
}

static int piano_roll_hovered_col(const PianoRoll *roll, float mouse_x, SDL_FRect bounds) {
	return (int(mouse_x - bounds.x) + roll->x_scroll) / roll->x_scale;
}

static int piano_roll_hovered_row(const PianoRoll *roll, float mouse_y, SDL_FRect bounds) {
	return (int((bounds.y + bounds.h - 1) - mouse_y) + roll->y_scroll) / roll->y_scale;
}

static void piano_roll_clear_preview_key(PianoRoll *roll, ChannelState *channel) {
	if (roll->playing_preview_key) {
		channel->key_states[roll->preview_key].volume = 0;
		roll->playing_preview_key = false;
	}
}

static void piano_roll_replace_preview_key(PianoRoll *roll, ChannelState *channel, KeyIndex key) {
	if (!roll->playing_preview_key || key != roll->preview_key) {
		piano_roll_clear_preview_key(roll, channel);

		channel->key_states[key] = KeyState{
			.pressed_at = channel->sample_counter,
			.duration = 0,
			.volume = .1,
		};

		roll->preview_key = key;
		roll->playing_preview_key = true;
	}
}

// piano_roll_for_each_col iterates over all the columns in the passed region applying the X scroll.
// T = (float x, int col)
template <typename T>
static void piano_roll_for_each_col(const PianoRoll *roll, SDL_FRect bounds, const T &func) {
	float start_x = bounds.x - (float)(roll->x_scroll % roll->x_scale);
	int col = roll->x_scroll / roll->x_scale;
	for (float x = start_x; x < bounds.x + bounds.w; x += (float)roll->x_scale, ++col) {
		func(x, col);
	}
}

// piano_roll_for_each_row iterates over all the rows in the passed region applying the Y scroll.
// T = (float y, int row)
template <typename T>
static void piano_roll_for_each_row(const PianoRoll *roll, SDL_FRect bounds, const T &func) {
	float start_y = bounds.y + bounds.h - float(roll->y_scale) + float(roll->y_scroll % roll->y_scale);
	int row = roll->y_scroll / roll->y_scale;
	for (float y = start_y; y > bounds.y - float(roll->y_scale); y -= float(roll->y_scale), ++row) {
		func(y, row);
	}
}

// piano_roll_make_key_text prepares key text for rendering, caching the result (with a lot of notes in view it can become very laggy).
static TTF_Text *piano_roll_make_key_text(PianoRoll *roll, EditorProgram *prg, EditorInstance *inst, KeyIndex idx, const Key *key) {
	TTF_Text **entry = &roll->key_text_cache[idx];

	if (*entry == nullptr) {
		*entry = TTF_CreateText(
			inst->text_engine,
			prg->ui_font,
			key->display_name,
			0
		);

		if (*entry == NULL) {
			fprintf(stderr, "TTF_CreateText failed for make_key_text: %s\n", SDL_GetError());
			abort();
		}
	}

	return *entry;
}

static void piano_roll_render_keys(PianoRoll *roll, EditorProgram *prg, EditorInstance *inst, SDL_FRect bounds) {
	SDL_Rect bounds_rect{
		(int)bounds.x,
		(int)bounds.y,
		(int)bounds.w,
		(int)bounds.h,
	};
	SDL_SetRenderClipRect(inst->renderer, &bounds_rect);

	piano_roll_for_each_row(roll, bounds, [&](float y, int row) {
		if (!VALID_KEY_INDEX(row)) {
			return;
		}

		auto key_idx = KeyIndex(row);
		const Key *key = key_by_index(key_idx);

		SDL_FRect key_rect{bounds.x, y, bounds.w, float(roll->y_scale)};
		bool hovered = inst->mouse_pos.y >= key_rect.y && inst->mouse_pos.y < key_rect.y + key_rect.h;

		SDL_Color key_bg_color;
		if (key->is_sharp) {
			if (hovered) {
				key_bg_color = prg->colors.piano_key_sharp_hover;
			} else {
				key_bg_color = prg->colors.piano_key_sharp;
			}
		} else {
			if (hovered) {
				key_bg_color = prg->colors.piano_key_hover;
			} else {
				key_bg_color = prg->colors.piano_key;
			}
		}
		SDL_SetRenderDrawColor(inst->renderer, key_bg_color);

		SDL_RenderFillRect(inst->renderer, &key_rect);

		TTF_Text *text = piano_roll_make_key_text(roll, prg, inst, key_idx, key);
		int font_height = TTF_GetFontHeight(prg->ui_font);

		SDL_Color key_fg_color;
		if (key->is_sharp) {
			key_fg_color = prg->colors.piano_key;
		} else {
			key_fg_color = prg->colors.piano_key_sharp;
		}
		TTF_SetTextColor(text, key_fg_color);

		TTF_DrawRendererText(
			text,
			round(key_rect.x + 3),
			round(key_rect.y + ((key_rect.h - float(font_height)) / 2))
		);
	});

	SDL_SetRenderClipRect(inst->renderer, NULL);
}

static float piano_roll_playhead_x(const PianoRoll *roll, float playhead) {
	return float(roll->x_scale) * playhead - float(roll->x_scroll);
}

static void piano_roll_render_header(PianoRoll *roll, EditorProgram *prg, EditorInstance *inst, SDL_FRect bounds, float playhead_offset) {
	SDL_SetRenderDrawColor(inst->renderer, prg->colors.piano_roll_grid);
	SDL_RenderFillRect(inst->renderer, &bounds);

	int hovered_col = piano_roll_hovered_col(roll, inst->mouse_pos.x - playhead_offset, bounds);

	if (!editor_instance_mouse_button_down(inst, SDL_BUTTON_LEFT)) {
		if (roll->seeking) {
			editor_instance_seek(inst, hovered_col);
		}
		roll->seeking = false;
	} else if (editor_instance_mouse_button_pressed(inst, SDL_BUTTON_LEFT)
		   && hovering_rect(inst->mouse_pos, bounds)) {
		roll->seeking = true;
	}

	float playhead_pos = roll->seeking
		? float(hovered_col)
		: editor_instance_playhead_fractional(inst);

	float playhead_x = bounds.x + playhead_offset + piano_roll_playhead_x(roll, playhead_pos);

	SDL_Texture *stem = editor_instance_texture(inst, STRING_LITERAL("playhead_stem.png"));
	SDL_FRect stem_src{0, 0, float(stem->w), float(stem->h)};
	SDL_FRect stem_dst{bounds.x + playhead_x - bounds.h / 2, bounds.y, bounds.h, bounds.h};

	SDL_Color playhead_color = prg->colors.playhead;
	SDL_SetTextureColorMod(stem, playhead_color.r, playhead_color.g, playhead_color.b);
	SDL_RenderTexture(inst->renderer, stem, &stem_src, &stem_dst);
	SDL_SetTextureColorMod(stem, 255, 255, 255);
}

static void piano_roll_render_note(PianoRoll *roll, EditorProgram *prg, EditorInstance *inst, SDL_FRect bounds, int row) {
	SDL_SetRenderDrawColor(inst->renderer, 80, 80, 255, 255);
	SDL_RenderFillRect(inst->renderer, &bounds);

	SDL_SetRenderDrawColor(inst->renderer, 50, 50, 225, 255);
	SDL_RenderRect(inst->renderer, &bounds);

	static const int min_width_for_label = 34;
	if (!VALID_KEY_INDEX(row) || bounds.w < min_width_for_label) {
		return;
	}

	auto key_idx = KeyIndex(row);
	const Key *key = key_by_index(key_idx);

	TTF_Text *text = piano_roll_make_key_text(roll, prg, inst, key_idx, key);
	int font_height = TTF_GetFontHeight(prg->ui_font);

	TTF_SetTextColor(text, prg->colors.fg);

	TTF_DrawRendererText(
		text,
		std::round(bounds.x + 3),
		std::round(bounds.y + (bounds.h - float(font_height)) / 2)
	);
}

static SDL_FRect piano_roll_note_bounds(const PianoRoll *roll, SDL_FRect grid_bounds, int col, int row, int width) {
	SDL_FRect result{
		grid_bounds.x + (float)(col * roll->x_scale) - (float)roll->x_scroll,
		grid_bounds.y + grid_bounds.h - (float)roll->y_scale - (float)(row * roll->y_scale) + (float)roll->y_scroll,
		(float)(roll->x_scale * width),
		(float)roll->y_scale
	};

	constexpr int shrink = 1;
	result.x += shrink;
	result.y += shrink;
	result.w -= shrink;
	result.h -= shrink;

	return result;
}

static void piano_roll_render_grid(PianoRoll *roll, EditorProgram *prg, EditorInstance *inst, SDL_FRect bounds) {
	SDL_Rect bounds_rect{
		(int)bounds.x,
		(int)bounds.y,
		(int)bounds.w,
		(int)bounds.h,
	};
	SDL_SetRenderClipRect(inst->renderer, &bounds_rect);

	ProjectChannel &channel = inst->project.channels.items[inst->project.active_channel_idx];

	// draw grid lines

	SDL_SetRenderDrawColor(inst->renderer, prg->colors.piano_roll_bg);
	SDL_RenderFillRect(inst->renderer, &bounds);

	SDL_SetRenderDrawColor(inst->renderer, prg->colors.piano_roll_grid);

	piano_roll_for_each_col(roll, bounds, [&](float x, int) {
		if (x >= bounds.x) {
			SDL_RenderLine(inst->renderer, x, bounds.y, x, bounds.y + bounds.h);
		}
	});

	piano_roll_for_each_row(roll, bounds, [&](float y, int row) {
		if (!VALID_KEY_INDEX(row)) {
			return;
		}

		if (y >= bounds.y) {
			SDL_RenderLine(inst->renderer, bounds.x, y, bounds.x + bounds.w, y);
		}
	});

	piano_roll_for_each_col(roll, bounds, [&](float, int col) {
		if (col < 0) {
			return true;
		}

		if ((size_t)col >= channel.grid.count) {
			return true;
		}

		ProjectChannelColumn *col_notes = &channel.grid.items[col];
		for (size_t i = 0; i < COUNT_OF(*col_notes); ++i) {
			SequenceNote *note = &(*col_notes)[i];

			if (note->duration <= 0) {
				continue;
			}

			SDL_FRect note_bounds = piano_roll_note_bounds(roll, bounds, col, note->key, note->duration);

			if (note_bounds.y + note_bounds.h < bounds.y) {
				continue;
			}

			if (note_bounds.y > bounds.y + bounds.h) {
				continue;
			}

			if (
				editor_instance_mouse_button_down(inst, SDL_BUTTON_RIGHT)
				&& hovering_rect(inst->mouse_pos, note_bounds)
			) {
				project_channel_delete_note(&channel, &inst->project, col, note->key, NULL);
				continue;
			}

			piano_roll_render_note(roll, prg, inst, note_bounds, note->key);
		}

		return true;
	});

	// update/render floating note

	int hovered_col = piano_roll_hovered_col(roll, inst->mouse_pos.x, bounds);
	int hovered_row = piano_roll_hovered_row(roll, inst->mouse_pos.y, bounds);

	if (editor_instance_mouse_button_pressed(inst, SDL_BUTTON_LEFT)) {
		if (!roll->has_floating_note && hovering_rect(inst->mouse_pos, bounds)) {
			roll->has_floating_note = true;
			roll->floating_note_col = hovered_col;
			// NOTE: floating_note_y will be updated below
			roll->floating_note_extent = roll->last_note_extent;
			roll->floating_note_extent_changed = false;
		}
	} else if (!editor_instance_mouse_button_down(inst, SDL_BUTTON_LEFT) && roll->has_floating_note) {
		int abs_floating_note_extent = abs(roll->floating_note_extent);
		roll->last_note_extent = abs_floating_note_extent;
		roll->has_floating_note = false;

		if (VALID_KEY_INDEX(roll->floating_note_row)) {
			int note_start_col = roll->floating_note_col;
			if (roll->floating_note_extent < 0) {
				note_start_col += roll->floating_note_extent;
			}

			project_channel_create_note(
				&channel,
				&inst->project,
				note_start_col,
				SequenceNote{
					.key = KeyIndex(roll->floating_note_row),
					.duration = SequenceNoteDuration(abs_floating_note_extent + 1),
				}
			);
		}
	}

	if (roll->has_floating_note) {
		roll->floating_note_row = hovered_row;
		if (hovered_col != roll->floating_note_col || roll->floating_note_extent_changed) {
			roll->floating_note_extent_changed = true;
			roll->floating_note_extent = hovered_col - roll->floating_note_col;

			if (roll->floating_note_extent < -(SEQUENCE_NOTE_MAX_DURATION - 1)) {
				roll->floating_note_extent = -(SEQUENCE_NOTE_MAX_DURATION - 1);
			}
			if (roll->floating_note_extent > SEQUENCE_NOTE_MAX_DURATION - 1) {
				roll->floating_note_extent = SEQUENCE_NOTE_MAX_DURATION - 1;
			}

			// prevent clipping off the start
			if (roll->floating_note_extent < -roll->floating_note_col) {
				roll->floating_note_extent = -roll->floating_note_col;
			}
		}

		int note_start_col = roll->floating_note_col;
		if (roll->floating_note_extent < 0) {
			note_start_col += roll->floating_note_extent;
		}

		SDL_FRect note_bounds = piano_roll_note_bounds(roll, bounds, note_start_col, roll->floating_note_row, std::abs(roll->floating_note_extent) + 1);
		piano_roll_render_note(roll, prg, inst, note_bounds, roll->floating_note_row);
	}

	// render playhead

	constexpr int playhead_thickness = 1;
	float playhead_x = piano_roll_playhead_x(roll, editor_instance_playhead_fractional(inst));

	if (playhead_x + playhead_thickness >= 0) {
		SDL_FRect playhead_bounds{
			bounds.x + float(playhead_x - playhead_thickness),
			bounds.y,
			playhead_thickness * 2,
			bounds.h,
		};
		SDL_SetRenderDrawColor(inst->renderer, prg->colors.playhead);
		SDL_RenderFillRect(inst->renderer, &playhead_bounds);
	}

	SDL_SetRenderClipRect(inst->renderer, NULL);
}

void piano_roll_render(PianoRoll *roll, EditorProgram *prg, EditorInstance *inst, SDL_FRect bounds) {
	static const int header_height = 16;
	static const int keys_width = 40;

	SDL_FRect headerless_bounds{
		bounds.x,
		bounds.y + header_height,
		bounds.w,
		bounds.h - header_height
	};
	piano_roll_handle_scroll(roll, inst, headerless_bounds);

	ProjectChannel *active_channel = &inst->project.channels.items[inst->project.active_channel_idx];

	int hovered_row = piano_roll_hovered_row(roll, inst->mouse_pos.y, bounds);
	bool should_play_preview = (hovering_rect(inst->mouse_pos, headerless_bounds) && editor_instance_mouse_button_pressed(inst, SDL_BUTTON_LEFT))
		|| (editor_instance_mouse_button_down(inst, SDL_BUTTON_LEFT) && roll->playing_preview_key);
	if (should_play_preview && VALID_KEY_INDEX(hovered_row)) {
		piano_roll_replace_preview_key(roll, &active_channel->state, hovered_row);
	} else {
		piano_roll_clear_preview_key(roll, &active_channel->state);
	}

	piano_roll_render_header(
		roll,
		prg,
		inst,
		SDL_FRect{
			bounds.x,
			bounds.y,
			bounds.w,
			header_height
		},
		keys_width
	);

	piano_roll_render_keys(
		roll,
		prg,
		inst,
		SDL_FRect{
			bounds.x,
			bounds.y + header_height,
			keys_width,
			bounds.h - header_height,
		}
	);
	piano_roll_render_grid(
		roll,
		prg,
		inst,
		SDL_FRect{
			bounds.x + keys_width,
			bounds.y + header_height,
			bounds.w - keys_width,
			bounds.h - header_height
		}
	);

	SDL_SetRenderDrawColor(inst->renderer, 255, 255, 255, 255);
}
