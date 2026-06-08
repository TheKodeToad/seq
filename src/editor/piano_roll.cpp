#include <algorithm>
#include <cmath>

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <fmt/base.h>
#include <fmt/format.h>

#include "editor.hpp"
#include "piano_roll.hpp"
#include "src/core/key.hpp"
#include "src/misc.hpp"
#include "src/sdl_util.hpp"

void PianoRoll::render(EditorProgram &prg, EditorInstance &inst, SDL_FRect bounds) {
	handle_scroll(inst, bounds);

	int hovered_row = this->hovered_row(inst.mouse_pos(), bounds);
	if (
		inst.mouse_button_down(SDL_BUTTON_LEFT)
		&& key_index_valid(hovered_row)
	) {
		replace_preview_key(inst, to_key_index(hovered_row));
	} else {
		clear_preview_key(inst);
	}

	constexpr int keys_width = 40;
	render_keys(
		prg,
		inst,
		SDL_FRect{
			bounds.x,
			bounds.y,
			keys_width,
			bounds.h,
		}
	);
	render_grid(
		prg,
		inst,
		SDL_FRect{
			bounds.x + keys_width,
			bounds.y,
			bounds.w - keys_width,
			bounds.h
		}
	);

	SDL_SetRenderDrawColor(inst.renderer(), 255, 255, 255, 255);
}

void PianoRoll::render_keys(EditorProgram &prg, EditorInstance &inst, SDL_FRect bounds) const {
	for_each_row(bounds, [&](float y, KeyIndex key_idx) {
		const Key &key = key_by_index(key_idx);

		SDL_FRect key_rect{bounds.x, y, bounds.w, float(_y_scale)};
		bool hovered = inst.mouse_pos().y >= key_rect.y && inst.mouse_pos().y < key_rect.y + key_rect.h;

		SDL_Color key_bg_color;
		if (key.is_sharp()) {
			if (hovered) {
				key_bg_color = prg.colors().piano_key_sharp_hover;
			} else {
				key_bg_color = prg.colors().piano_key_sharp;
			}
		} else {
			if (hovered) {
				key_bg_color = prg.colors().piano_key_hover;
			} else {
				key_bg_color = prg.colors().piano_key;
			}
		}
		SDL_SetRenderDrawColor(inst.renderer(), key_bg_color);

		SDL_RenderFillRect(inst.renderer(), &key_rect);

		std::string key_display_name = key.display_name();
		TTF_Text *text = TTF_CreateText(
			inst.text_engine(),
			prg.ui_font(),
			key_display_name.c_str(),
			key_display_name.length()
		);
		if (text == nullptr) {
			// FIXME: is there a better error handling strategy here?
			throw std::runtime_error{fmt::format("TTF_CreateText failed: {}", SDL_GetError())};
		}
		AT_SCOPE_END([&] { TTF_DestroyText(text); });
		int font_height = TTF_GetFontHeight(prg.ui_font());

		SDL_Color key_fg_color;
		if (key.is_sharp()) {
			key_fg_color = prg.colors().piano_key;
		} else {
			key_fg_color = prg.colors().piano_key_sharp;
		}
		TTF_SetTextColor(text, key_fg_color);

		TTF_DrawRendererText(text, key_rect.x + 3, key_rect.y + ((key_rect.h - float(font_height)) / 2));

		return true;
	});
}

void PianoRoll::render_note(EditorInstance &inst, SDL_FRect grid_bounds, int col, int row, int width) const {
	SDL_FRect note_bounds{
		grid_bounds.x + float(col * _x_scale) - float(_x_scroll),
		grid_bounds.y + grid_bounds.h - float(_y_scale) - float(row * _y_scale) + float(_y_scroll),
		float(_x_scale * width),
		float(_y_scale)
	};

	note_bounds.x += 1;
	note_bounds.y += 1;
	note_bounds.w -= 1;
	note_bounds.h -= 1;

	SDL_SetRenderDrawColor(inst.renderer(), 80, 80, 255, 255);
	SDL_RenderFillRect(inst.renderer(), &note_bounds);

	SDL_SetRenderDrawColor(inst.renderer(), 50, 50, 225, 255);
	SDL_RenderRect(inst.renderer(), &note_bounds);

	constexpr float handle_padding = 2;
	constexpr float handle_width = 2;

	SDL_FRect left_handle{
		note_bounds.x + handle_padding,
		note_bounds.y + handle_padding,
		handle_width,
		note_bounds.h - (handle_padding * 2),
	};
	SDL_FRect right_handle = left_handle;
	right_handle.x = note_bounds.x + note_bounds.w - handle_padding - handle_width;

	SDL_RenderFillRect(inst.renderer(), &left_handle);
	SDL_RenderFillRect(inst.renderer(), &right_handle);
}

void PianoRoll::render_grid(EditorProgram &prg, EditorInstance &inst, SDL_FRect bounds) {
	ProjectTrack &track = inst.project.main_track;

	SDL_SetRenderDrawColor(inst.renderer(), prg.colors().piano_roll_bg);
	SDL_RenderFillRect(inst.renderer(), &bounds);

	SDL_SetRenderDrawColor(inst.renderer(), prg.colors().piano_roll_grid);

	for_each_col(bounds, [&](float x, int) {
		if (x < bounds.x) {
			return true;
		}

		SDL_RenderLine(inst.renderer(), x, bounds.y, x, bounds.y + bounds.h);
		return true;
	});

	for_each_row(bounds, [&](float y, KeyIndex) {
		if (y < bounds.y) {
			return true;
		}

		SDL_RenderLine(inst.renderer(), bounds.x, y, bounds.x + bounds.w, y);
		return true;
	});

	int hovered_col = this->hovered_col(inst.mouse_pos(), bounds);
	int hovered_row = this->hovered_row(inst.mouse_pos(), bounds);

	if (inst.mouse_button_pressed(SDL_BUTTON_LEFT)) {
		if (!_has_floating_note && SDL_PointInRectFloat(&inst.mouse_pos(), &bounds)) {
			_has_floating_note = true;
			_floating_note_col = hovered_col;
			// NOTE: floating_note_y will be updated below
			_floating_note_extent = _last_note_extent;
			_floating_note_extent_changed = false;
		}
	} else if (!inst.mouse_button_down(SDL_BUTTON_LEFT) && _has_floating_note) {
		int abs_floating_note_extent = std::abs(_floating_note_extent);
		_last_note_extent = abs_floating_note_extent;
		_has_floating_note = false;

		if (key_index_valid(_floating_note_row)) {
			int note_start_col = _floating_note_col;
			if (_floating_note_extent < 0) {
				note_start_col += _floating_note_extent;
			}

			track.place_note(
				note_start_col,
				ProjectTrack::Note{
					.key = to_key_index(_floating_note_row),
					.duration = std::uint8_t(abs_floating_note_extent + 1),
				}
			);
		}
	}

	if (_has_floating_note) {
		_floating_note_row = hovered_row;
		if (hovered_col != _floating_note_col || _floating_note_extent_changed) {
			_floating_note_extent_changed = true;
			_floating_note_extent = hovered_col - _floating_note_col;
		}

		int note_start_col = _floating_note_col;
		if (_floating_note_extent < 0) {
			note_start_col += _floating_note_extent;
		}

		render_note(inst, bounds, note_start_col, _floating_note_row, std::abs(_floating_note_extent) + 1);
	}

	for_each_col(bounds, [&](float, int col) {
		if (col < 0) {
			return true;
		}

		const ProjectTrack::Column &track_col = track.column(col);
		for (const ProjectTrack::Note &note : track_col) {
			render_note(inst, bounds, col, int(note.key), note.duration);
		}

		return true;
	});
}

void PianoRoll::handle_scroll(EditorInstance &inst, SDL_FRect bounds) {
	if (SDL_PointInRectFloat(&inst.mouse_pos(), &bounds)) {
		if (inst.key_down(SDL_SCANCODE_LCTRL)) {
			_x_scale += int((inst.mouse_wheel().x + inst.mouse_wheel().y) * 5);

			_x_scale = std::max(_x_scale, 2);
		} else {
			auto scroll_x = int(inst.mouse_wheel().x * 50);
			auto scroll_y = int(inst.mouse_wheel().y * -50);

			if (inst.key_down(SDL_SCANCODE_LSHIFT)) {
				_target_x_scroll += scroll_y;
				_target_y_scroll -= scroll_x;
			} else {
				_target_x_scroll += scroll_x;
				_target_y_scroll -= scroll_y;
			}
		}
	}

	_target_x_scroll = std::max(_target_x_scroll, 0);
	_target_y_scroll = std::max(_target_y_scroll, 0);

	auto max_y_scroll = int(float(_y_scale * (int(key_index_max) + 1)) - bounds.h);
	_target_y_scroll = std::min(_target_y_scroll, max_y_scroll);

	_x_scroll += (_target_x_scroll - _x_scroll) / 4;
	_y_scroll += (_target_y_scroll - _y_scroll) / 4;
}

int PianoRoll::hovered_col(SDL_FPoint mouse_pos, SDL_FRect bounds) const {
	return (int(mouse_pos.x - bounds.x) + _x_scroll) / _x_scale;
}

int PianoRoll::hovered_row(SDL_FPoint mouse_pos, SDL_FRect bounds) const {
	return (int((bounds.y + bounds.h - 1) - mouse_pos.y) + _y_scroll) / _y_scale;
}

// for_each_col iterates over all the columns in the passed region applying the X scroll.
// T = (float x, int cell_x) -> bool
template <typename T>
void PianoRoll::for_each_col(SDL_FRect bounds, const T &func) const {
	float start_x = bounds.x - float(_x_scroll % _x_scale);
	int col = _x_scroll / _x_scale;
	for (float x = start_x; x < bounds.x + bounds.w; x += float(_x_scale), ++col) {
		if (!func(x, col)) {
			break;
		}
	}
}

// for_each_row iterates over all the rows in the passed region applying the Y scroll.
// T = (float y, NoteIndex cell_y) -> bool
template <typename T>
void PianoRoll::for_each_row(SDL_FRect bounds, const T &func) const {
	float start_y = bounds.y + bounds.h - float(_y_scale) + float(_y_scroll % _y_scale);
	auto key = KeyIndex(_y_scroll / _y_scale);
	for (float y = start_y; y > bounds.y - float(_y_scale); y -= float(_y_scale), ++key) {
		if (key < KeyIndex(0)) {
			continue;
		}
		if (key > key_index_max) {
			break;
		}

		if (!func(y, key)) {
			break;
		}
	}
}

void PianoRoll::replace_preview_key(EditorInstance &inst, KeyIndex key) {
	if (!_playing_preview_key || key != _preview_key) {
		clear_preview_key(inst);

		inst.main_channel.press_key(key, .1);
		_preview_key = key;
		_playing_preview_key = true;
	}
}

void PianoRoll::clear_preview_key(EditorInstance &inst) {
	if (_playing_preview_key) {
		inst.main_channel.release_key(_preview_key);
		_playing_preview_key = false;
	}
}
