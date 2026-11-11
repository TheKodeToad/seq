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
	std::optional<Envelope> show(Context *ctx, SDL_Rect bounds, const Envelope &envelope);

private:
	std::uintptr_t _last_envelope = 0;
	std::vector<std::uint8_t> _temp_values;
	double _animated_scroll_x = 0;
	int _target_scroll_x = 0;
};
} // namespace seq::editor::ui
