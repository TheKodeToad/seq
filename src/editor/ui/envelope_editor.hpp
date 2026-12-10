#pragma once

#include <cstdint>
#include <optional>
#include <vector>

struct SDL_Rect;

namespace seq {
struct Envelope;
}

namespace seq::editor::ui {
struct Context;
struct ID;

class EnvelopeEditor {
public:
	struct ValueParams {
		int min;
		int max;
		int default_val;
	};

	std::optional<std::vector<int>> show(Context *ctx, SDL_Rect bounds, const std::vector<int> &values, const ValueParams &val_params);

	std::optional<Envelope> show(Context *ctx, SDL_Rect bounds, const Envelope &envelope, const ValueParams &val_params);

private:
	void update_scroll(Context *ctx, SDL_Rect bounds);

	std::optional<std::vector<int>> show_values(Context *ctx, SDL_Rect bounds, const std::vector<int> &values, const ValueParams &params);

	std::vector<int> _temp_values;
	double _animated_scroll_x = 0;
	int _target_scroll_x = 0;
};
} // namespace seq::editor::ui
