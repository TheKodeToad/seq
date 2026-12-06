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
	struct Params {
		int min;
		int max;
		int default_val;
	};

	std::optional<Envelope> show(Context *ctx, SDL_Rect bounds, const Envelope &envelope, const Params &params);

private:
	std::uintptr_t _last_envelope = 0;
	std::vector<int> _temp_values;
	double _animated_scroll_x = 0;
	int _target_scroll_x = 0;
};
} // namespace seq::editor::ui
