#pragma once

#include <bitset>
#include <cstdint>
#include <span>
#include <string_view>
#include <variant>
#include <vector>

#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_rect.h>

struct SDL_Texture;
struct SDL_Renderer;
struct TTF_Font;
struct TTF_Text;
struct TTF_TextEngine;

namespace seq::editor {
class Program;
class Instance;
} // namespace seq::editor

#define UNIQUE_SEQ_EDITOR_UI_ID                seq::editor::ui::ID{std::uintptr_t(__FILE__ "\0editor_ui_id_" UNIQUE_SEQ_EDITOR_UI_ID_STRINGIFY_(__COUNTER__)), 0}
#define UNIQUE_SEQ_EDITOR_UI_ID_STRINGIFY_(x)  UNIQUE_SEQ_EDITOR_UI_ID_STRINGIFY2_(x)
#define UNIQUE_SEQ_EDITOR_UI_ID_STRINGIFY2_(x) #x

namespace seq::editor::ui {
struct ID {
	static const ID null;

	std::uintptr_t id;
	std::size_t discrim;

	bool operator==(const ID &other) const = default;

	bool operator!=(const ID &other) const = default;
};

inline const ID ID::null{0, 0};

struct State {
	ID hovered{};
	ID active{};
};

struct DrawFilledRect {
	SDL_FRect rect;
	SDL_Color color;
};

struct DrawStrokedRect {
	SDL_FRect rect;
	SDL_Color color;
};

struct DrawTexture {
	SDL_Texture *texture;
	SDL_FRect src_rect;
	SDL_FRect dst_rect;
	SDL_Color tint{255, 255, 255, 255};
};

struct DrawTextRaw {
	TTF_Text *text;
	SDL_Point pos;
	SDL_Color color;
};

struct DrawText {
	TTF_TextEngine *engine;
	TTF_Font *font;
	std::string text;
	SDL_Point pos;
	SDL_Color color;
};

struct SetClipRect {
	SDL_Rect rect;
};

struct ClearClipRect {};

using DrawCommand = std::variant<
	DrawFilledRect,
	DrawStrokedRect,
	DrawTexture,
	DrawTextRaw,
	DrawText,
	SetClipRect,
	ClearClipRect>;

struct FrameData {
	double delta_time;
	SDL_MouseButtonFlags held_buttons;
	SDL_MouseButtonFlags pressed_buttons;
	std::bitset<SDL_SCANCODE_COUNT> held_keys;
	std::bitset<SDL_SCANCODE_COUNT> pressed_keys;
	SDL_FPoint mouse_pos;
	SDL_FPoint mouse_motion;
	SDL_FPoint mouse_wheel_motion;
	SDL_FRect screen_bounds;
};

struct Theme {
	SDL_Color bg{}, bg_hover{}, bg_pressed{}, bg_deep{};
	SDL_Color fg{}, fg_faded{};
	SDL_Color danger{}, danger_hover{}, danger_pressed{}, danger_disabled{};
	SDL_Color playhead{};
	SDL_Color piano_key{}, piano_key_hover{};
	SDL_Color piano_key_sharp{}, piano_key_sharp_hover{};
	SDL_Color piano_roll_bg{};
	SDL_Color piano_roll_grid{};
};

constexpr int spacing_base = 4;
constexpr int button_size_normal = 26;

class Context {
public:
	Context(
		State *state,
		Program *prg,
		Instance *inst,
		FrameData frame_data,
		const Theme &theme
	);

	State *state() {
		return _state;
	}

	Program *prg() const {
		return _prg;
	}

	Instance *inst() const {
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

	SDL_FRect screen_bounds() const {
		return _frame_data.screen_bounds;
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

	void block_input();

	const Theme &theme() const {
		return *_theme;
	}

	void draw(DrawCommand cmd) {
		_commands.push_back(cmd);
	}

	void draw_on_top(DrawCommand cmd) {
		_commands.insert(_commands.begin(), cmd);
	}

	std::span<const DrawCommand> commands() const {
		return _commands;
	}

	void draw_to(SDL_Renderer *renderer);

	void push_clip(SDL_Rect rect);

	void pop_clip();

	void set_cursor(SDL_SystemCursor cursor);

	SDL_SystemCursor cursor() const;

private:
	State *_state;
	Program *_prg;
	Instance *_inst;
	FrameData _frame_data;
	const Theme *_theme;
	std::vector<DrawCommand> _commands;
	std::vector<SDL_Rect> _clips;
	SDL_SystemCursor _cursor = SDL_SYSTEM_CURSOR_DEFAULT;
};

bool clickable(Context *ctx, ID id, SDL_FRect bounds);

struct ButtonPalette {
	SDL_Color normal;
	SDL_Color hover;
	SDL_Color pressed;
	SDL_Color disabled;

	static ButtonPalette transparent(const Theme &theme);

	static ButtonPalette danger(const Theme &theme);
};

// button, when no palette is provided, creates a transparent button.
bool button(Context *ctx, ID id, SDL_FRect bounds, bool enabled = true);

// button, when a palette is provided, creates a button with the chosen colours.
bool button(Context *ctx, ID id, SDL_FRect bounds, bool enabled, ButtonPalette palette);

bool text_button(Context *ctx, ID id, SDL_FRect bounds, std::string text, bool enabled, ButtonPalette palette);

int slider(Context *ctx, ID id, SDL_FRect bounds, int current, int min, int max, std::string_view suffix = {});
} // namespace seq::editor::ui
