#pragma once

#include <bitset>
#include <cstdint>
#include <span>
#include <variant>
#include <vector>

#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_rect.h>

#include "src/misc/misc.hpp"

class EditorProgram;
class EditorInstance;
struct SDL_Texture;
struct SDL_Renderer;
struct TTF_Text;

struct EditorUIID {
	static const EditorUIID null;

	std::uintptr_t id;
	std::size_t discrim;

	bool operator==(const EditorUIID &other) const = default;

	bool operator!=(const EditorUIID &other) const = default;
};

inline const EditorUIID EditorUIID::null{0, 0};

#define UNIQUE_EDITOR_UI_ID EditorUIID{std::uintptr_t(__FILE__ "\0editor_ui_id_" STRINGIFY(__COUNTER__)), 0}

struct EditorUIState {
	EditorUIID hovered;
	EditorUIID active;
};

struct EditorUIFilledRect {
	SDL_FRect rect;
	SDL_Color color;
};

struct EditorUIStrokedRect {
	SDL_FRect rect;
	SDL_Color color;
};

struct EditorUITexture {
	SDL_Texture *texture;
	SDL_FRect src_rect;
	SDL_FRect dst_rect;
	SDL_Color tint{255, 255, 255, 255};
};

struct EditorUIText {
	TTF_Text *text;
	SDL_Point pos;
	SDL_Color color;
};

struct EditorUIClipRect {
	SDL_Rect rect;
};

struct EditorUIClearClipRect {};

using EditorUIDrawCommand = std::variant<
	EditorUIFilledRect,
	EditorUIStrokedRect,
	EditorUITexture,
	EditorUIText,
	EditorUIClipRect,
	EditorUIClearClipRect>;

struct EditorUIFrameData {
	double delta_time;
	SDL_MouseButtonFlags held_buttons;
	SDL_MouseButtonFlags pressed_buttons;
	std::bitset<SDL_SCANCODE_COUNT> held_keys;
	std::bitset<SDL_SCANCODE_COUNT> pressed_keys;
	SDL_FPoint mouse_pos;
	SDL_FPoint mouse_motion;
	SDL_FPoint mouse_wheel_motion;
};

class EditorUIContext {
public:
	EditorUIContext(
		EditorUIState *state,
		EditorProgram *prg,
		EditorInstance *inst,
		EditorUIFrameData frame_data
	);

	EditorUIState *state() {
		return _state;
	}

	EditorProgram *prg() const {
		return _prg;
	}

	EditorInstance *inst() const {
		return _inst;
	}

	double delta_time() const {
		return _frame_data.delta_time;
	}

	SDL_FPoint mouse_pos() const {
		return _frame_data.mouse_pos;
	}

	SDL_FPoint mouse_motion() const {
		return _frame_data.mouse_motion;
	}

	SDL_FPoint mouse_wheel_motion() const {
		return _frame_data.mouse_wheel_motion;
	}

	bool button_held(int button) const {
		return (_frame_data.held_buttons & SDL_BUTTON_MASK(button)) != 0;
	}

	bool button_pressed(int button) const {
		return (_frame_data.pressed_buttons & SDL_BUTTON_MASK(button)) != 0;
	}

	bool key_held(SDL_Scancode scancode) const {
		return _frame_data.held_keys[scancode];
	}

	bool key_pressed(SDL_Scancode scancode) const {
		return _frame_data.pressed_keys[scancode];
	}

	void draw(EditorUIDrawCommand cmd) {
		_commands.push_back(cmd);
	}

	void draw_on_top(EditorUIDrawCommand cmd) {
		_commands.insert(_commands.begin(), cmd);
	}

	std::span<const EditorUIDrawCommand> commands() const {
		return _commands;
	}

	void draw_to(SDL_Renderer *renderer);

	void push_clip(SDL_Rect rect);

	void pop_clip();

private:
	EditorUIState *_state;
	EditorProgram *_prg;
	EditorInstance *_inst;
	EditorUIFrameData _frame_data;
	std::vector<EditorUIDrawCommand> _commands;
	std::vector<SDL_Rect> _clips;
};

bool editor_ui_clickable(EditorUIContext *ctx, EditorUIID id, SDL_FRect bounds);

bool editor_ui_button_base(EditorUIContext *ctx, EditorUIID id, SDL_FRect bounds);
