#pragma once

struct SDL_FRect;

namespace seq {
class Envelope;
}

namespace seq::editor::ui {
class Context;
struct ID;

class EnvelopeEditor {
public:
	void show(Context *ctx, ID id, SDL_FRect bounds, Envelope *envelope);

private:
};
} // namespace seq::editor::ui
