#include <algorithm>
#include <cmath>
#include <stdexcept>

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <fmt/format.h>

#include "editor.hpp"
#include "piano_roll.hpp"
#include "sdl_util.hpp"
#include "src/core/key.hpp"
#include "src/misc/misc.hpp"

constexpr int piano_roll_keys_width = 40;
constexpr int piano_roll_header_height = 16;

static SDL_FRect piano_roll_header_bounds(SDL_FRect bounds) {
	return SDL_FRect{
		bounds.x,
		bounds.y,
		bounds.w,
		piano_roll_header_height
	};
}

static SDL_FRect piano_roll_grid_bounds(SDL_FRect bounds) {
	return SDL_FRect{
		bounds.x + piano_roll_keys_width,
		bounds.y + piano_roll_header_height,
		bounds.w - piano_roll_keys_width,
		bounds.h - piano_roll_header_height
	};
}

void PianoRoll::update(const EditorFrameContext &ctx, SDL_FRect bounds) {
	SDL_FRect headerless_bounds{
		bounds.x,
		bounds.y + piano_roll_header_height,
		bounds.w,
		bounds.h - piano_roll_header_height
	};

	update_scroll(ctx, headerless_bounds);
	update_header(ctx, piano_roll_header_bounds(bounds), piano_roll_keys_width);

	update_grid(ctx, piano_roll_grid_bounds(bounds));

	int hovered_row = _floating_note_type == FloatingNoteType::none
		? this->hovered_row(ctx.mouse_pos.y, bounds)
		: _floating_note_row;
	bool should_play_preview = (hovering_rect(ctx.mouse_pos, headerless_bounds) && ctx.button_pressed(SDL_BUTTON_LEFT))
		|| (ctx.button_held(SDL_BUTTON_LEFT) && _playing_preview_key);
	if (should_play_preview && valid_key_index(hovered_row)) {
		replace_preview_key(ctx.inst->project.active_channel().state, KeyIndex(hovered_row));
	} else {
		clear_preview_key(ctx.inst->project.active_channel().state);
	}
}

void PianoRoll::render(const EditorFrameContext &ctx, SDL_FRect bounds) {
	render_header(ctx, piano_roll_header_bounds(bounds), piano_roll_keys_width);

	render_keys(
		ctx,
		SDL_FRect{
			bounds.x,
			bounds.y + piano_roll_header_height,
			piano_roll_keys_width,
			bounds.h - piano_roll_header_height,
		}
	);
	render_grid(ctx, piano_roll_grid_bounds(bounds));

	SDL_SetRenderDrawColor(ctx.inst->renderer(), 255, 255, 255, 255);
}

void PianoRoll::update_header(const EditorFrameContext &ctx, SDL_FRect bounds, float playhead_offset) {
	int hovered_col = this->hovered_col(ctx.mouse_pos.x - playhead_offset, bounds);

	if (!ctx.button_held(SDL_BUTTON_LEFT)) {
		if (_seeking) {
			ctx.inst->seek(hovered_col);
		}
		_seeking = false;
	} else if (ctx.button_pressed(SDL_BUTTON_LEFT)
		   && hovering_rect(ctx.mouse_pos, bounds)) {
		_seeking = true;
	}

	if (_seeking && !ctx.inst->playing()) {
		ctx.inst->seek(hovered_col);
	}
}

void PianoRoll::update_scroll(const EditorFrameContext &ctx, SDL_FRect bounds) {
	if (hovering_rect(ctx.mouse_pos, bounds)) {
		if (ctx.held_keys[SDL_SCANCODE_LCTRL]) {
			_target_x_scale += int((ctx.mouse_wheel_motion.x + ctx.mouse_wheel_motion.y) * 5);
			_target_x_scale = std::max(_target_x_scale, 5);
		} else {
			auto scroll_x = int(ctx.mouse_wheel_motion.x * 50);
			auto scroll_y = int(ctx.mouse_wheel_motion.y * -50);

			if (ctx.held_keys[SDL_SCANCODE_LSHIFT]) {
				_target_x_scroll += scroll_y;
				_target_y_scroll -= scroll_x;
			} else {
				_target_x_scroll += scroll_x;
				_target_y_scroll -= scroll_y;
			}
		}

		if (ctx.button_held(SDL_BUTTON_MIDDLE)) {
			_target_x_scroll -= int(ctx.mouse_motion.x);
			_target_y_scroll += int(ctx.mouse_motion.y);
		}
	}

	_target_x_scroll = std::max(_target_x_scroll, 0);
	_target_y_scroll = std::max(_target_y_scroll, 0);

	auto max_y_scroll = int(float(_y_scale * (int(key_index_max) + 1)) - bounds.h);
	_target_y_scroll = std::min(_target_y_scroll, max_y_scroll);

	auto step_scroll = [](double current, double target, double delta) {
		// https://stackoverflow.com/a/2666355
		double factor = std::pow(.75, delta * 60);
		return ((current - target) * factor) + target;
	};

	_x_scroll_anim = step_scroll(_x_scroll_anim, _target_x_scroll, ctx.delta_time);
	_y_scroll_anim = step_scroll(_y_scroll_anim, _target_y_scroll, ctx.delta_time);
	_x_scroll = int(std::round(_x_scroll_anim));
	_y_scroll = int(std::round(_y_scroll_anim));

	_x_scale_anim = step_scroll(_x_scale_anim, _target_x_scale, ctx.delta_time);
	_x_scale = int(std::round(_x_scale_anim));
}

constexpr int piano_roll_note_resize_zone = 6;

static SDL_FRect piano_roll_note_resize_zone_left(SDL_FRect note_bounds) {
	return SDL_FRect{
		note_bounds.x,
		note_bounds.y,
		piano_roll_note_resize_zone,
		note_bounds.h
	};
}

static SDL_FRect piano_roll_note_resize_zone_right(SDL_FRect note_bounds) {
	return SDL_FRect{
		note_bounds.x + note_bounds.w - piano_roll_note_resize_zone,
		note_bounds.y,
		piano_roll_note_resize_zone,
		note_bounds.h
	};
}

void PianoRoll::update_grid(const EditorFrameContext &ctx, SDL_FRect bounds) {
	ProjectChannel &channel = ctx.inst->project.active_channel();

	int hovered_col = this->hovered_col(ctx.mouse_pos.x, bounds);
	int hovered_row = this->hovered_row(ctx.mouse_pos.y, bounds);

	bool note_hit = false;

	for_each_note_col(bounds, channel, [&](int col, ProjectChannel::Column notes) {
		for (const SequenceNote &note : notes) {
			if (note.duration == 0) {
				continue;
			}

			SDL_FRect note_bounds = this->note_bounds(bounds, col, int(note.key), int(note.duration));

			if (!hovering_rect(ctx.mouse_pos, bounds) || !hovering_rect(ctx.mouse_pos, note_bounds)) {
				continue;
			}

			note_hit = true;

			if (ctx.button_held(SDL_BUTTON_RIGHT)) {
				channel.delete_note(ctx.inst->project, col, note.key);
				continue;
			}

			if (ctx.button_pressed(SDL_BUTTON_LEFT)) {
				SDL_FRect resize_zone_left = piano_roll_note_resize_zone_left(note_bounds);
				SDL_FRect resize_zone_right = piano_roll_note_resize_zone_right(note_bounds);

				if (hovering_rect(ctx.mouse_pos, resize_zone_left)) {
					_floating_note_type = FloatingNoteType::resize;
					_floating_note_col = col + note.duration - 1;
					_floating_note_row = int(note.key);
				} else if (hovering_rect(ctx.mouse_pos, resize_zone_right)) {
					_floating_note_type = FloatingNoteType::resize;
					_floating_note_col = col;
					_floating_note_row = int(note.key);
				} else {
					_floating_note_type = FloatingNoteType::move;
					_floating_note_col = col;
					_floating_note_row = int(note.key);
					_floating_note_extent = note.duration - 1;
				}

				_floating_note_source_col = col;
				_floating_note_source_key = note.key;
				_floating_note_drag_origin = hovered_col;
			}
		}
	});

	if (ctx.button_pressed(SDL_BUTTON_LEFT)) {
		if (!note_hit && _floating_note_type == FloatingNoteType::none && hovering_rect(ctx.mouse_pos, bounds)) {
			_floating_note_type = FloatingNoteType::create;
			_floating_note_col = hovered_col;
			// NOTE: floating_note_y will be updated below
			_floating_note_extent = _last_note_extent;
			_floating_note_extent_changed = false;
		}
	} else if (!ctx.button_held(SDL_BUTTON_LEFT) && _floating_note_type != FloatingNoteType::none) {
		int abs_floating_note_extent = std::abs(_floating_note_extent);
		_last_note_extent = abs_floating_note_extent;

		if (valid_key_index(_floating_note_row)) {
			int note_start_col = _floating_note_col;
			if (_floating_note_extent < 0) {
				note_start_col += _floating_note_extent;
			}

			SequenceNote note{
				.key = KeyIndex(_floating_note_row),
				.duration = SequenceNote::Duration(abs_floating_note_extent + 1)
			};

			if (_floating_note_type == FloatingNoteType::create) {
				channel.create_note(
					ctx.inst->project,
					note_start_col,
					note
				);
			} else {
				channel.update_note(
					ctx.inst->project,
					_floating_note_source_col,
					_floating_note_source_key,
					note_start_col,
					note
				);
			}
		}

		_floating_note_type = FloatingNoteType::none;
	}

	switch (_floating_note_type) {
	case FloatingNoteType::none:
		break;
	case FloatingNoteType::create:
		_floating_note_row = hovered_row;
		if (hovered_col != _floating_note_col || _floating_note_extent_changed) {
			_floating_note_extent_changed = true;
			_floating_note_extent = hovered_col - _floating_note_col;

			_floating_note_extent = std::clamp(
				_floating_note_extent,
				-int(SequenceNote::max_duration - 1),
				int(SequenceNote::max_duration - 1)
			);

			// prevent clipping off the start
			_floating_note_extent = std::max(_floating_note_extent, -_floating_note_col);
		}
		break;
	case FloatingNoteType::move:
		_floating_note_row = hovered_row;
		_floating_note_col = int(_floating_note_source_col) + (hovered_col - _floating_note_drag_origin);
		_floating_note_col = std::max(_floating_note_col, 0);
		break;
	case FloatingNoteType::resize:
		_floating_note_extent = hovered_col - _floating_note_col;
		break;
	}
}

void PianoRoll::render_keys(const EditorFrameContext &ctx, SDL_FRect bounds) {
	SDL_Rect bounds_rect{
		int(bounds.x),
		int(bounds.y),
		int(bounds.w),
		int(bounds.h),
	};
	SDL_SetRenderClipRect(ctx.inst->renderer(), &bounds_rect);
	AT_SCOPE_END([&] { SDL_SetRenderClipRect(ctx.inst->renderer(), nullptr); });

	for_each_row(bounds, [&](float y, int row) {
		if (!valid_key_index(row)) {
			return;
		}

		auto key_idx = KeyIndex(row);
		const Key &key = key_by_index(key_idx);

		SDL_FRect key_rect{bounds.x, y, bounds.w, float(_y_scale)};
		bool hovered = ctx.mouse_pos.y >= key_rect.y && ctx.mouse_pos.y < key_rect.y + key_rect.h;

		SDL_Color key_bg_color;
		if (key.is_sharp()) {
			if (hovered) {
				key_bg_color = ctx.prg->colors().piano_key_sharp_hover;
			} else {
				key_bg_color = ctx.prg->colors().piano_key_sharp;
			}
		} else {
			if (hovered) {
				key_bg_color = ctx.prg->colors().piano_key_hover;
			} else {
				key_bg_color = ctx.prg->colors().piano_key;
			}
		}
		SDL_SetRenderDrawColor(ctx.inst->renderer(), key_bg_color);

		SDL_RenderFillRect(ctx.inst->renderer(), &key_rect);

		TTF_Text *text = make_key_text(ctx, key_idx, key);
		int font_height = TTF_GetFontHeight(ctx.prg->ui_font());

		SDL_Color key_fg_color;
		if (key.is_sharp()) {
			key_fg_color = ctx.prg->colors().piano_key;
		} else {
			key_fg_color = ctx.prg->colors().piano_key_sharp;
		}
		TTF_SetTextColor(text, key_fg_color);

		TTF_DrawRendererText(
			text,
			std::round(key_rect.x + 3),
			std::round(key_rect.y + ((key_rect.h - float(font_height)) / 2))
		);
	});
}

void PianoRoll::render_header(const EditorFrameContext &ctx, SDL_FRect bounds, float playhead_offset) const {
	int hovered_col = this->hovered_col(ctx.mouse_pos.x - playhead_offset, bounds);

	SDL_SetRenderDrawColor(ctx.inst->renderer(), ctx.prg->colors().piano_roll_grid);
	SDL_RenderFillRect(ctx.inst->renderer(), &bounds);

	float playhead_pos = _seeking
		? float(std::max(hovered_col, 0))
		: ctx.inst->playhead_fractional();

	float playhead_x = bounds.x + playhead_offset + this->playhead_x(playhead_pos);

	SDL_Texture *stem = ctx.inst->texture(EditorRes::icon_playhead_stem);
	SDL_FRect stem_src{0, 0, float(stem->w), float(stem->h)};
	SDL_FRect stem_dst{bounds.x + playhead_x - bounds.h / 2, bounds.y, bounds.h, bounds.h};

	SDL_Color playhead_color = ctx.prg->colors().playhead;
	SDL_SetTextureColorMod(stem, playhead_color.r, playhead_color.g, playhead_color.b);
	SDL_RenderTexture(ctx.inst->renderer(), stem, &stem_src, &stem_dst);
	SDL_SetTextureColorMod(stem, 255, 255, 255);
}

void PianoRoll::render_grid(const EditorFrameContext &ctx, SDL_FRect bounds) {
	SDL_Rect bounds_rect{
		int(bounds.x),
		int(bounds.y),
		int(bounds.w),
		int(bounds.h),
	};
	SDL_SetRenderClipRect(ctx.inst->renderer(), &bounds_rect);
	AT_SCOPE_END([&] { SDL_SetRenderClipRect(ctx.inst->renderer(), nullptr); });

	ProjectChannel &channel = ctx.inst->project.active_channel();

	// grid lines

	SDL_SetRenderDrawColor(ctx.inst->renderer(), ctx.prg->colors().piano_roll_bg);
	SDL_RenderFillRect(ctx.inst->renderer(), &bounds);

	SDL_SetRenderDrawColor(ctx.inst->renderer(), ctx.prg->colors().piano_roll_grid);

	for_each_col(bounds, [&](float x, int) {
		if (x >= bounds.x) {
			SDL_RenderLine(ctx.inst->renderer(), x, bounds.y, x, bounds.y + bounds.h);
		}
	});

	for_each_row(bounds, [&](float y, int row) {
		if (!valid_key_index(row)) {
			return;
		}

		if (y >= bounds.y) {
			SDL_RenderLine(ctx.inst->renderer(), bounds.x, y, bounds.x + bounds.w, y);
		}
	});

	for_each_note_col(bounds, channel, [&](int col, ProjectChannel::Column notes) {
		for (const SequenceNote &note : notes) {
			if (note.duration == 0) {
				continue;
			}

			SDL_FRect note_bounds = this->note_bounds(bounds, col, int(note.key), note.duration);

			if (note_bounds.x + note_bounds.w < 0) {
				continue;
			}

			if (note_bounds.y + note_bounds.h < bounds.y) {
				continue;
			}

			if (note_bounds.y > bounds.y + bounds.h) {
				continue;
			}

			if (_floating_note_type != FloatingNoteType::none && _floating_note_type != FloatingNoteType::create) {
				if (_floating_note_source_col == std::size_t(col) && _floating_note_source_key == note.key) {
					continue;
				}
			}

			bool active = hovering_rect(ctx.mouse_pos, bounds) && hovering_rect(ctx.mouse_pos, note_bounds);

			SDL_FRect resize_zone_left = piano_roll_note_resize_zone_left(note_bounds);
			SDL_FRect resize_zone_right = piano_roll_note_resize_zone_right(note_bounds);

			bool left_handle_active = hovering_rect(ctx.mouse_pos, bounds) && hovering_rect(ctx.mouse_pos, resize_zone_left);
			bool right_handle_active = hovering_rect(ctx.mouse_pos, bounds) && hovering_rect(ctx.mouse_pos, resize_zone_right);

			render_note(ctx, note_bounds, int(note.key), active, left_handle_active, right_handle_active);
		}
	});

	// floating note

	if (_floating_note_type != FloatingNoteType::none) {
		int note_start_col = _floating_note_col;
		if (_floating_note_extent < 0) {
			note_start_col += _floating_note_extent;
		}

		SDL_FRect note_bounds = this->note_bounds(bounds, note_start_col, _floating_note_row, std::abs(_floating_note_extent) + 1);

		bool left_handle_active = false;
		bool right_handle_active = false;

		if (_floating_note_type == FloatingNoteType::resize) {
			left_handle_active = _floating_note_extent < 0;
			right_handle_active = _floating_note_extent > 0;
		}

		render_note(ctx, note_bounds, _floating_note_row, true, left_handle_active, right_handle_active);
	}

	// playhead line

	constexpr int playhead_thickness = 1;
	float playhead_x = this->playhead_x(ctx.inst->playhead_fractional());

	if (playhead_x + playhead_thickness >= 0) {
		SDL_FRect playhead_bounds{
			bounds.x + float(playhead_x - playhead_thickness),
			bounds.y,
			playhead_thickness * 2,
			bounds.h,
		};
		SDL_SetRenderDrawColor(ctx.inst->renderer(), ctx.prg->colors().playhead);
		SDL_RenderFillRect(ctx.inst->renderer(), &playhead_bounds);
	}
}

void PianoRoll::render_note(const EditorFrameContext &ctx, SDL_FRect bounds, int row, bool active, bool left_handle_active, bool right_handle_active) {
	bounds.x += 1;
	bounds.y += 1;
	bounds.w -= 1;
	bounds.h -= 1;

	constexpr SDL_Color note_color{80, 80, 255, 255};
	constexpr SDL_Color handle_color{50, 50, 255, 255};
	constexpr SDL_Color active_color{255, 255, 255, 255};

	SDL_SetRenderDrawColor(ctx.inst->renderer(), note_color);
	SDL_RenderFillRect(ctx.inst->renderer(), &bounds);

	if (active) {
		SDL_SetRenderDrawColor(ctx.inst->renderer(), active_color);
		SDL_RenderRect(ctx.inst->renderer(), &bounds);
	}

	constexpr float handle_padding = 2;
	constexpr float handle_width = 2;

	SDL_FRect left_handle{
		bounds.x + handle_padding,
		bounds.y + handle_padding,
		handle_width,
		bounds.h - (handle_padding * 2),
	};
	SDL_FRect right_handle = left_handle;
	right_handle.x = bounds.x + bounds.w - handle_padding - handle_width;

	if (left_handle_active) {
		SDL_SetRenderDrawColor(ctx.inst->renderer(), active_color);
	} else {
		SDL_SetRenderDrawColor(ctx.inst->renderer(), handle_color);
	}
	SDL_RenderFillRect(ctx.inst->renderer(), &left_handle);

	if (right_handle_active) {
		SDL_SetRenderDrawColor(ctx.inst->renderer(), active_color);
	} else {
		SDL_SetRenderDrawColor(ctx.inst->renderer(), handle_color);
	}
	SDL_RenderFillRect(ctx.inst->renderer(), &right_handle);

	constexpr int min_width_for_label = 34;
	if (!valid_key_index(row) || bounds.w < min_width_for_label) {
		return;
	}

	auto key_idx = KeyIndex(row);
	const Key &key = key_by_index(key_idx);

	TTF_Text *text = make_key_text(ctx, key_idx, key);
	int font_height = TTF_GetFontHeight(ctx.prg->ui_font());

	TTF_SetTextColor(text, ctx.prg->colors().fg);

	TTF_DrawRendererText(
		text,
		std::round(bounds.x + handle_width + handle_padding * 2),
		std::round(bounds.y + (bounds.h - float(font_height)) / 2)
	);
}

SDL_FRect PianoRoll::note_bounds(SDL_FRect grid_bounds, int col, int row, int width) const {
	SDL_FRect result{
		grid_bounds.x + float(col * _x_scale) - float(_x_scroll),
		grid_bounds.y + grid_bounds.h - float(_y_scale) - float(row * _y_scale) + float(_y_scroll),
		float(_x_scale * width),
		float(_y_scale)
	};

	return result;
}

float PianoRoll::playhead_x(float playhead) const {
	return float(_x_scale) * playhead - float(_x_scroll);
}

int PianoRoll::hovered_col(float mouse_x, SDL_FRect bounds) const {
	return (int(mouse_x - bounds.x) + _x_scroll) / _x_scale;
}

int PianoRoll::hovered_row(float mouse_y, SDL_FRect bounds) const {
	return (int((bounds.y + bounds.h - 1) - mouse_y) + _y_scroll) / _y_scale;
}

// for_each_col iterates over all the columns in the passed region applying the X scroll.
// T = (float x, int col)
template <typename T>
void PianoRoll::for_each_col(SDL_FRect bounds, const T &func) const {
	float start_x = bounds.x - float(_x_scroll % _x_scale);
	int col = _x_scroll / _x_scale;
	for (float x = start_x; x < bounds.x + bounds.w; x += float(_x_scale), ++col) {
		func(x, col);
	}
}

// for_each_row iterates over all the rows in the passed region applying the Y scroll.
// T = (float y, int row)
template <typename T>
void PianoRoll::for_each_row(SDL_FRect bounds, const T &func) const {
	float start_y = bounds.y + bounds.h - float(_y_scale) + float(_y_scroll % _y_scale);
	int row = _y_scroll / _y_scale;
	for (float y = start_y; y > bounds.y - float(_y_scale); y -= float(_y_scale), ++row) {
		func(y, row);
	}
}

template <typename T>
void PianoRoll::for_each_note_col(SDL_FRect bounds, const ProjectChannel &channel, const T &func) const {
	int start_col = 0;
	int scroll_col = _x_scroll / _x_scale;
	if (scroll_col > SequenceNote::max_duration) {
		start_col = scroll_col - SequenceNote::max_duration;
	}
	int end_col = (_x_scroll + int(bounds.w)) / _x_scale + 1;

	for (int col = start_col; col < end_col; ++col) {
		func(col, channel.notes_starting_at(col));
	}
}

void PianoRoll::replace_preview_key(ChannelState &channel, KeyIndex key) {
	if (!_playing_preview_key || key != _preview_key) {
		clear_preview_key(channel);

		channel.press_key(key, .1, 0);
		_preview_key = key;
		_playing_preview_key = true;
	}
}

void PianoRoll::clear_preview_key(ChannelState &channel) {
	if (_playing_preview_key) {
		channel.release_key(_preview_key);
		_playing_preview_key = false;
	}
}

// make_key_text prepares key text for rendering, caching the result (with a lot of notes in view it can become very laggy).
TTF_Text *PianoRoll::make_key_text(const EditorFrameContext &ctx, KeyIndex idx, const Key &key) {
	auto &entry = _key_text_cache[std::size_t(idx)];

	if (entry == nullptr) {
		std::string display_name = key.display_name();
		TTF_Text *result = TTF_CreateText(
			ctx.inst->text_engine(),
			ctx.prg->ui_font(),
			display_name.data(),
			display_name.size()
		);

		if (result == nullptr) {
			throw std::runtime_error{fmt::format("TTF_CreateText failed for make_key_text: {}", SDL_GetError())};
		}

		entry.reset(result);
		return result;
	}

	return entry.get();
}
