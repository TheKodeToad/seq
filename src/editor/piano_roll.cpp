#include <cmath>

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <fmt/base.h>
#include <fmt/format.h>

#include "editor.hpp"
#include "piano_roll.hpp"
#include "src/core/key.hpp"
#include "src/scope_guard.hpp"
#include "src/sdl_util.hpp"

void PianoRoll::render(EditorProgram &prg, EditorInstance &inst, SDL_FRect region) {
	handle_scroll(inst, region);

	constexpr int keys_width = 40;
	render_keys(
		prg,
		inst,
		SDL_FRect{
			region.x,
			region.y,
			keys_width,
			region.h,
		}
	);
	render_grid(
		prg,
		inst,
		SDL_FRect{
			region.x + keys_width,
			region.y,
			region.w - keys_width,
			region.h
		}
	);

	SDL_SetRenderDrawColor(inst.renderer(), 255, 255, 255, 255);
}

void PianoRoll::render_keys(EditorProgram &prg, EditorInstance &inst, SDL_FRect region) {
	for_each_row(region, [&](float y, KeyIndex key_idx) {
		const Key &key = key_by_index(key_idx);

		SDL_FRect key_rect{region.x, y, region.w, float(_y_scale)};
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

		TTF_DrawRendererText(text, key_rect.x + 3, int(key_rect.y + (key_rect.h - font_height) / 2));

		return true;
	});
}

void PianoRoll::render_grid(EditorProgram &prg, EditorInstance &inst, SDL_FRect region) {
	ProjectTrack &track = inst.project.main_track;

	SDL_SetRenderDrawColor(inst.renderer(), prg.colors().piano_roll_bg);
	SDL_RenderFillRect(inst.renderer(), &region);

	SDL_SetRenderDrawColor(inst.renderer(), prg.colors().piano_roll_grid);

	for_each_col(region, [&](float x, int) {
		if (x < region.x) {
			return true;
		}

		SDL_RenderLine(inst.renderer(), x, region.y, x, region.y + region.h);
		return true;
	});

	for_each_row(region, [&](float y, int) {
		if (y < region.y) {
			return true;
		}

		SDL_RenderLine(inst.renderer(), region.x, y, region.x + region.w, y);
		return true;
	});

	int hovered_cell_x = (inst.mouse_pos().x - region.x + _x_scroll) / _x_scale;
	int hovered_cell_y = ((region.y + region.h - 1) - inst.mouse_pos().y + _y_scroll) / _y_scale;

	if (inst.mouse_button_pressed(SDL_BUTTON_LEFT)) {
		if (!_has_floating_note && SDL_PointInRectFloat(&inst.mouse_pos(), &region)) {
			_has_floating_note = true;
			_floating_note_x = hovered_cell_x;
			// NOTE: floating_note_y will be updated below
			_floating_note_extent = _last_note_extent;
			_floating_note_extent_changed = false;
		}
	} else if (!inst.mouse_button_down(SDL_BUTTON_LEFT) && _has_floating_note) {
		int abs_floating_note_extent = std::abs(_floating_note_extent);
		_last_note_extent = abs_floating_note_extent;
		_has_floating_note = false;

		if (_floating_note_y >= 0 && _floating_note_y <= key_index_max) {
			int note_start_x = _floating_note_x;
			if (_floating_note_extent < 0) {
				note_start_x += _floating_note_extent;
			}

			track.place_note(note_start_x, _floating_note_y, abs_floating_note_extent + 1);
		}
	}

	if (_has_floating_note) {
		_floating_note_y = hovered_cell_y;
		if (hovered_cell_x != _floating_note_x || _floating_note_extent_changed) {
			_floating_note_extent_changed = true;
			_floating_note_extent = hovered_cell_x - _floating_note_x;
		}

		SDL_FRect note_bounds{
			region.x + float(_floating_note_x * _x_scale - _x_scroll),
			region.y + region.h - _y_scale - float(_floating_note_y * _y_scale - _y_scroll),
			float(_x_scale),
			float(_y_scale)
		};

		if (_floating_note_extent > 0) {
			note_bounds.w += _floating_note_extent * _x_scale;
		} else {
			note_bounds.x += _floating_note_extent * _x_scale;
			note_bounds.w -= _floating_note_extent * _x_scale;
		}

		note_bounds.x += 1;
		note_bounds.w -= 1;
		note_bounds.y += 1;
		note_bounds.h -= 1;

		if (note_bounds.x < region.x) {
			note_bounds.w -= region.x - note_bounds.x;
			note_bounds.x = region.x;
		}

		SDL_SetRenderDrawColor(inst.renderer(), 80, 80, 255, 255);
		SDL_RenderFillRect(inst.renderer(), &note_bounds);
	} else if (
		inst.mouse_button_down(SDL_BUTTON_RIGHT)
		&& hovered_cell_x > 0
		&& hovered_cell_y > 0
		&& hovered_cell_y < key_table_size
		&& track.cell_at(hovered_cell_x, hovered_cell_y) != ProjectTrack::Cell::off
	) {
		track.remove_note_at(hovered_cell_x, hovered_cell_y);
	}

	for_each_col(region, [&](float x, int cell_x) {
		const ProjectTrack::Column &track_col = track.column(cell_x);
		for (int y = 0; y < ProjectTrack::max_column_notes; ++i) {
		}

		for_each_row(region, [&](float y, int cell_y) {
			ProjectTrack::Cell cell = track.cell_at(cell_x, cell_y);

			if (cell == ProjectTrack::Cell::off) {
				return true;
			}

			SDL_FRect note_bounds{x, y, float(_x_scale), float(_y_scale)};
			note_bounds.x += 1;
			note_bounds.y += 1;
			note_bounds.h -= 1;

			SDL_SetRenderDrawColor(inst.renderer(), 80, 80, 255, 255);
			SDL_RenderFillRect(inst.renderer(), &note_bounds);
			return true;
		});

		return true;
	});
}

void PianoRoll::handle_scroll(EditorInstance &inst, SDL_FRect region) {
	if (SDL_PointInRectFloat(&inst.mouse_pos(), &region)) {
		if (inst.key_down(SDL_SCANCODE_LCTRL)) {
			_x_scale += (inst.mouse_wheel().x + inst.mouse_wheel().y) * 5;

			if (_x_scale < 2) {
				_x_scale = 2;
			}
		} else {
			int scroll_x = inst.mouse_wheel().x * 25;
			int scroll_y = inst.mouse_wheel().y * -25;

			if (inst.key_down(SDL_SCANCODE_LSHIFT)) {
				_x_scroll += scroll_y;
				_y_scroll -= scroll_x;
			} else {
				_x_scroll += scroll_x;
				_y_scroll -= scroll_y;
			}
		}
	}

	if (_x_scroll < 0) {
		_x_scroll = 0;
	}

	if (_y_scroll < 0) {
		_y_scroll = 0;
	}

	int max_y_scroll = _y_scale * (key_index_max + 1) - region.h;
	if (_y_scroll > max_y_scroll) {
		_y_scroll = max_y_scroll;
	}
}

template <typename T>
void PianoRoll::for_each_col(SDL_FRect region, const T &func) {
	float start_x = region.x - (_x_scroll % _x_scale);
	int cell_x = _x_scroll / _x_scale;
	for (float x = start_x; x < region.x + region.w; x += _x_scale, ++cell_x) {
		if (!func(x, cell_x)) {
			break;
		}
	}
}

template <typename T>
void PianoRoll::for_each_row(SDL_FRect region, const T &func) {
	float start_y = region.y + region.h - _y_scale + (_y_scroll % _y_scale);
	int cell_y = _y_scroll / _y_scale;
	for (float y = start_y; y > region.y - _y_scale; y -= _y_scale, ++cell_y) {
		if (cell_y < 0) {
			continue;
		}
		if (cell_y > key_index_max) {
			break;
		}

		if (!func(y, cell_y)) {
			break;
		}
	}
}

void PianoRoll::replace_preview_key(EditorInstance &inst, int key) {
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
