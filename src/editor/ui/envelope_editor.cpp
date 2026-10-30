#include <algorithm>

#include <SDL3/SDL.h>

#include "../editor.hpp"
#include "envelope_editor.hpp"
#include "src/core/sound.hpp"
#include "theme.hpp"
#include "ui.hpp"

namespace seq::editor::ui {
#define UNIQUE_ID UNIQUE_SEQ_EDITOR_UI_ID

std::optional<Envelope> EnvelopeEditor::show(Context *ctx, SDL_FRect bounds, const Envelope &envelope) {
	std::optional<Envelope> result;
	constexpr int scale = 15;
	constexpr int markers_height = 16;

	float graph_x = bounds.x + spacing_base;

	ID grip_id = UNIQUE_ID;
	bool grip_was_active = ctx->state->active == grip_id;
	std::size_t column_count = grip_was_active
		? std::size_t((ctx->mouse_pos.x - graph_x) / scale)
		: envelope.values.size();

	SDL_FRect graph_bounds{
		bounds.x + spacing_base,
		bounds.y + spacing_base,
		float(column_count * scale),
		bounds.h - spacing_base * 2 - markers_height
	};

	ID graph_id = UNIQUE_ID;
	if (ctx->state->active == graph_id && ctx->key_pressed(SDL_SCANCODE_ESCAPE)) {
		ctx->state->active = ID::null;
	}
	bool was_graph_active = ctx->state->active == graph_id;
	clickable(ctx, graph_id, graph_bounds);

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

	std::size_t values_filler = values->empty() ? 100 : values->back();

	for (std::size_t i = 0; i < column_count; ++i) {
		const std::uint8_t &value = i < values->size() ? (*values)[i] : values_filler;

		SDL_FRect column_bounds{
			graph_bounds.x + float(i * scale),
			graph_bounds.y,
			scale,
			graph_bounds.h
		};

		bool hovered = (ctx->state->hovered == graph_id || ctx->state->active == graph_id)
			&& ctx->mouse_pos.x >= column_bounds.x
			&& ctx->mouse_pos.x < column_bounds.x + column_bounds.w;

		if (ctx->state->active == graph_id && hovered) {
			auto new_value = int((column_bounds.y + column_bounds.h - ctx->mouse_pos.y) * 100 / column_bounds.h);
			new_value = std::clamp(new_value, 0, 100);
			_temp_values[i] = std::uint8_t(new_value);
		}

		float filled_height = graph_bounds.h * (float(value) / 100.0F);
		SDL_FRect filled_bounds{
			column_bounds.x,
			column_bounds.y + column_bounds.h - filled_height,
			column_bounds.w - 1,
			filled_height,
		};

		ctx->draw(DrawFilledRect{
			.rect = filled_bounds,
			.color = hovered ? ctx->theme->button_pressed : ctx->theme->button_hover,
		});
	}

	SDL_FRect grip_bounds{
		graph_bounds.x + float(scale * column_count),
		graph_bounds.y,
		16,
		graph_bounds.h
	};

	ctx->draw(DrawTexture{
		.texture = ctx->inst->texture(ResID::icon_resize_horizontal),
		.src_rect = {},
		.dst_rect = {
			grip_bounds.x,
			grip_bounds.y + (grip_bounds.h - grip_bounds.w) / 2,
			grip_bounds.w,
			grip_bounds.w,
		},
	});

	clickable(ctx, grip_id, grip_bounds);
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
		if (modified.loop_point >= modified.values.size()) {
			modified.loop_point = modified.values.size() - 1;
		}
		result = modified;
	}

	SDL_FRect markers_bounds{
		graph_bounds.x,
		bounds.y + bounds.h - markers_height,
		float(scale * column_count),
		markers_height,
	};

	ID markers_id = UNIQUE_ID;
	bool markers_was_active = ctx->state->active == markers_id;
	clickable(ctx, markers_id, markers_bounds);

	std::uint8_t loop_point = envelope.loop_point;
	if (ctx->state->active == markers_id || markers_was_active) {
		auto new_loop_point = int((ctx->mouse_pos.x - markers_bounds.x) / scale);
		new_loop_point = std::clamp(new_loop_point, 0, int(column_count - 1));

		loop_point = std::uint8_t(new_loop_point);
	}

	ctx->draw(DrawTexture{
		.texture = ctx->inst->texture(ResID::icon_envelope_restart_point),
		.src_rect = {},
		.dst_rect = SDL_FRect{
			markers_bounds.x + float(loop_point * scale) + float(scale - markers_height) / 2,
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

	ctx->draw(DrawFilledRect{
		.rect = bounds,
		.color = ctx->theme->button_disabled,
	});

	return result;
}
}; // namespace seq::editor::ui
