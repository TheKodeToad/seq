#pragma once

#include "envelope_editor.hpp"

struct SDL_Rect;

namespace seq::editor::ui {
struct Context;

class SidePane {
public:
	void show(Context *ctx, SDL_Rect bounds);

private:
	enum class ActiveEditor {
		none,
		volume_envelope,
		duty_cycle_envelope,
		pitch_envelope,
	};

	void toggle_active_editor(ActiveEditor editor);

	EnvelopeEditor _waveform;

	ActiveEditor _active_editor = ActiveEditor::none;
	EnvelopeEditor _envelope_editor;
};
} // namespace seq::editor::ui
