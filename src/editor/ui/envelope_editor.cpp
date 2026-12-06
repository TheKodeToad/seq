#include <algorithm>

#include <SDL3/SDL.h>

#include "../editor.hpp"
#include "envelope_editor.hpp"
#include "src/core/sound.hpp"
#include "src/misc/misc.hpp"
#include "theme.hpp"
#include "ui.hpp"

namespace seq::editor::ui {
#define UNIQUE_ID UNIQUE_SEQ_EDITOR_UI_ID

std::optional<Envelope> EnvelopeEditor::show(Context *ctx, SDL_Rect bounds, const Envelope &envelope, const Params &params) {
	std::optional<Envelope> result;
	constexpr int scale = 12;
	constexpr int grip_size = button_size_small;
	constexpr int markers_height = button_size_small;

	ctx->push_clip(bounds);
	misc::ScopeGuard pop_clip{[&] { ctx->pop_clip(); }};

	_animated_scroll_x = step_anim(_animated_scroll_x, _target_scroll_x, ctx->delta_time);

	int scroll_x = int(_animated_scroll_x);
	int graph_x = bounds.x + spacing_small - scroll_x;

	ID grip_id = UNIQUE_ID;
	bool grip_was_active = ctx->state->active == grip_id;
	std::size_t column_count = grip_was_active
		? std::size_t(std::max(0, (ctx->mouse_pos.x - graph_x) / scale))
		: envelope.values.size();

	SDL_Rect graph_bounds{
		graph_x,
		bounds.y + spacing_small,
		int(column_count * scale),
		bounds.h - spacing_small * 2 - markers_height,
	};

	if (SDL_PointInRect(&ctx->mouse_pos, &bounds)) {
		_target_scroll_x -= ctx->mouse_wheel_motion.y * 24;
	}
	_target_scroll_x = std::max(_target_scroll_x, 0);
	if (ctx->state->active != grip_id) {
		int max_scroll = std::max(graph_bounds.w + spacing_small, 0);
		_target_scroll_x = std::min(_target_scroll_x, max_scroll);
	}

	ID graph_id = UNIQUE_ID;
	if (ctx->state->active == graph_id && ctx->key_pressed(SDL_SCANCODE_ESCAPE)) {
		ctx->state->active = ID::null;
	}
	SDL_Rect visible_graph_bounds;
	SDL_GetRectIntersection(&graph_bounds, &bounds, &visible_graph_bounds);
	bool was_graph_active = ctx->state->active == graph_id;
	clickable(ctx, graph_id, visible_graph_bounds);

	const auto *values = &envelope.values;

	if (ctx->state->active == graph_id) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_NS_RESIZE);
		if (_last_envelope != std::uintptr_t(&envelope)) {
			_last_envelope = std::uintptr_t(&envelope);
			_temp_values = envelope.values;
		}
		values = &_temp_values;
	} else {
		_last_envelope = 0;
		if (was_graph_active) {
			assert(!result.has_value());
			Envelope modified = envelope;
			modified.values = std::move(_temp_values);
			result = std::move(modified);
			values = &result->values;
		}

		if (ctx->state->active == ID::null && ctx->state->hovered == graph_id) {
			ctx->set_cursor(SDL_SYSTEM_CURSOR_POINTER);
		}
	}

	int values_filler = values->empty() ? params.default_val : values->back();

	for (std::size_t i = 0; i < column_count; ++i) {
		const int &value = i < values->size() ? (*values)[i] : values_filler;

		SDL_Rect column_bounds{
			graph_bounds.x + int(i) * scale,
			graph_bounds.y,
			scale,
			graph_bounds.h,
		};

		bool hovered = (ctx->state->hovered == graph_id || ctx->state->active == graph_id)
			&& ctx->mouse_pos.x >= column_bounds.x
			&& ctx->mouse_pos.x < column_bounds.x + column_bounds.w;

		if (ctx->state->active == graph_id && hovered) {
			auto new_value = ((column_bounds.y + column_bounds.h - ctx->mouse_pos.y) * (params.max - params.min)) / column_bounds.h + params.min;
			new_value = std::clamp(new_value, params.min, params.max);
			_temp_values[i] = new_value;
		}

		int filled_height = graph_bounds.h * (value - params.min) / (params.max - params.min);
		SDL_Rect filled_bounds{
			column_bounds.x,
			column_bounds.y + column_bounds.h,
			column_bounds.w - 1,
			-filled_height,
		};

		if (hovered) {
			ui::tooltip(ctx, column_bounds.x + column_bounds.w / 2, column_bounds.y + column_bounds.h + spacing_small, std::to_string(value));
		}

		ctx->draw(DrawFilledRect{
			.rect = filled_bounds,
			.color = hovered ? ctx->theme->button_pressed : ctx->theme->button_hover,
		});
	}

	SDL_Rect grip_bounds{
		graph_bounds.x + scale * int(column_count),
		graph_bounds.y,
		grip_size,
		graph_bounds.h,
	};

	ctx->draw(DrawTexture{
		.texture = ctx->prg->texture(ResID::icon_resize_horizontal),
		.src_rect = {},
		.dst_rect = {
			grip_bounds.x,
			grip_bounds.y + (grip_bounds.h - grip_bounds.w) / 2,
			grip_bounds.w,
			grip_bounds.w,
		},
	});

	SDL_Rect visible_grip_bounds;
	SDL_GetRectIntersection(&grip_bounds, &bounds, &visible_grip_bounds);
	clickable(ctx, grip_id, visible_grip_bounds);
	if (
		ctx->state->active == grip_id
		|| (ctx->state->active == ID::null && ctx->state->hovered == grip_id)
	) {
		ctx->set_cursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
	}
	if (grip_was_active && ctx->state->active != grip_id) {
		assert(!result.has_value());

		Envelope modified = envelope;
		modified.values.resize(column_count, values_filler);
		if (modified.values.empty()) {
			modified.loop_point = 0;
		} else if (
			envelope.loop_point >= modified.values.size()
			|| envelope.values.empty()
			|| envelope.loop_point == envelope.values.size() - 1
		) {
			modified.loop_point = modified.values.size() - 1;
		}
		result = modified;
	}

	SDL_Rect markers_bounds{
		graph_bounds.x,
		bounds.y + bounds.h - markers_height,
		scale * int(column_count),
		markers_height,
	};

	if (!envelope.values.empty()) {
		ID markers_id = UNIQUE_ID;
		bool markers_was_active = ctx->state->active == markers_id;
		SDL_Rect visible_markers_bounds;
		SDL_GetRectIntersection(&markers_bounds, &bounds, &visible_markers_bounds);
		clickable(ctx, markers_id, visible_markers_bounds);

		std::size_t loop_point = envelope.loop_point;
		if (ctx->state->active == markers_id || markers_was_active) {
			auto new_loop_point = (ctx->mouse_pos.x - markers_bounds.x) / scale;
			new_loop_point = std::clamp(new_loop_point, 0, int(column_count - 1));

			loop_point = std::size_t(new_loop_point);
		}

		ctx->draw(DrawTexture{
			.texture = ctx->prg->texture(ResID::icon_envelope_restart_point),
			.src_rect = {},
			.dst_rect = SDL_Rect{
				markers_bounds.x + int(loop_point) * scale + (scale - markers_height) / 2,
				markers_bounds.y,
				markers_height,
				markers_height,
			},
			.tint = ctx->theme->fg,
		});

		if (ctx->state->active == markers_id) {
			ctx->set_cursor(SDL_SYSTEM_CURSOR_MOVE);
		} else {
			if (markers_was_active) {
				assert(!result.has_value());
				Envelope modified = envelope;
				modified.loop_point = loop_point;
				result = std::move(modified);
			}
			if (ctx->state->active == ID::null && ctx->state->hovered == markers_id) {
				ctx->set_cursor(SDL_SYSTEM_CURSOR_POINTER);
			}
		}
	}

	ctx->draw(DrawFilledRect{
		.rect = bounds,
		.color = ctx->theme->button_disabled,
	});

	return result;
}
}; // namespace seq::editor::ui
