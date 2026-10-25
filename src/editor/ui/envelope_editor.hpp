#pragma once

#include <cstdint>
#include <optional>
#include <vector>

struct SDL_FRect;

namespace seq {
class Envelope;
}

namespace seq::editor::ui {
class Context;
struct ID;

class EnvelopeEditor {
public:
	std::optional<Envelope> show(Context *ctx, SDL_FRect bounds, const Envelope &envelope);

private:
	std::vector<std::uint8_t> _temp_values;
};
} // namespace seq::editor::ui
