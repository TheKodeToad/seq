#pragma once

#include "envelope_editor.hpp"

struct SDL_FRect;

namespace seq::editor::ui {
struct Context;

class SidePane {
public:
	void show(Context *ctx, SDL_FRect bounds);

private:
	enum class ActiveEditor {
		none,
		volume_envelope,
	};

	void toggle_active_editor(ActiveEditor editor);

	ActiveEditor _active_editor = ActiveEditor::none;

	EnvelopeEditor _envelope;
};
} // namespace seq::editor::ui
