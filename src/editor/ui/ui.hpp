#pragma once

#include <bitset>
#include <cstdint>
#include <functional>
#include <string_view>
#include <variant>
#include <vector>

#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_rect.h>

#include "../sdl_util.hpp"

struct SDL_Texture;
struct SDL_Renderer;
struct TTF_Font;
struct TTF_Text;
struct TTF_TextEngine;

namespace seq::editor {
class Program;
class Instance;
} // namespace seq::editor

#define UNIQUE_SEQ_EDITOR_UI_ID                seq::editor::ui::ID{std::uintptr_t(__FILE__ "\0editor_ui_id_" UNIQUE_SEQ_EDITOR_UI_ID_STRINGIFY_(__LINE__)), 0}
#define UNIQUE_SEQ_EDITOR_UI_ID_STRINGIFY_(x)  UNIQUE_SEQ_EDITOR_UI_ID_STRINGIFY2_(x)
#define UNIQUE_SEQ_EDITOR_UI_ID_STRINGIFY2_(x) #x

namespace seq::editor::ui {
struct Context;
struct Theme;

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
	std::function<void(Context *)> modal_dialog;
	std::function<void(Context *)> modal_overlay;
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
	SDL_FRect src_rect{};
	SDL_FRect dst_rect;
	SDL_Color tint{255, 255, 255, 255};
};

struct DrawText {
	TTF_Text *text;
	SDL_Point pos;
	SDL_Color color;
};

struct DrawTempText {
	UniqueSDLPtr<TTF_Text> text;
	SDL_Point pos;
};

struct SetClipRect {
	SDL_Rect rect;
};

struct ClearClipRect {};

using DrawCommand = std::variant<
	DrawFilledRect,
	DrawStrokedRect,
	DrawTexture,
	DrawText,
	DrawTempText,
	SetClipRect,
	ClearClipRect>;

class DrawCommandBuffer {
public:
	void draw(DrawCommand cmd) {
		_commands.emplace_back(std::move(cmd));
	}

	void draw_on_top(DrawCommand cmd) {
		_commands.emplace(_commands.begin(), std::move(cmd));
	}

	void push_clip(SDL_Rect rect);

	void pop_clip();

	void present(SDL_Renderer *renderer);

private:
	std::vector<DrawCommand> _commands;
	std::vector<SDL_Rect> _clips;
};

constexpr int spacing_base = 4;
constexpr int button_size_normal = 26;

// Context provides a context for displaying UI elements.
struct Context {
	State *state = nullptr;
	Program *prg = nullptr;
	Instance *inst = nullptr;
	DrawCommandBuffer *draw_buf = nullptr;

	const Theme *theme = nullptr;
	double delta_time = 0;
	SDL_MouseButtonFlags held_buttons = 0;
	SDL_MouseButtonFlags pressed_buttons = 0;
	std::bitset<SDL_SCANCODE_COUNT> held_keys;
	std::bitset<SDL_SCANCODE_COUNT> pressed_keys;
	SDL_FPoint mouse_pos{};
	SDL_FPoint mouse_motion{};
	SDL_FPoint mouse_wheel_motion{};
	SDL_FRect screen_bounds{};

	SDL_SystemCursor *cursor_out = nullptr;

	bool button_held(int button) const {
		return (held_buttons & SDL_BUTTON_MASK(button)) != 0;
	}

	bool button_pressed(int button) const {
		return (pressed_buttons & SDL_BUTTON_MASK(button)) != 0;
	}

	bool key_held(SDL_Scancode scancode) const {
		return held_keys[scancode];
	}

	bool key_pressed(SDL_Scancode scancode) const {
		return pressed_keys[scancode];
	}

	void draw(DrawCommand cmd) const {
		draw_buf->draw(std::move(cmd));
	}

	void draw_on_top(DrawCommand cmd) const {
		draw_buf->draw_on_top(std::move(cmd));
	}

	void push_clip(SDL_Rect rect) const {
		draw_buf->push_clip(rect);
	}

	void pop_clip() const {
		draw_buf->pop_clip();
	}

	void set_cursor(SDL_SystemCursor cursor) const {
		if (*cursor_out == SDL_SYSTEM_CURSOR_DEFAULT) {
			*cursor_out = cursor;
		}
	}

	void block_input();

	DrawTempText make_text(TTF_Font *font, std::string_view text, SDL_Point pos, SDL_Color color) const;
};

void show_modals(Context *ctx);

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

bool text_button(Context *ctx, ID id, SDL_FRect bounds, std::string_view text, bool enabled, ButtonPalette palette);

int slider(Context *ctx, ID id, SDL_FRect bounds, int current, int min, int max, int step, std::string_view suffix = {});

bool should_show_tooltip(const State &state, ID id);

void tooltip(Context *ctx, float center_x, float y, std::string_view text);

std::size_t message_box(Context *ctx, ID id, SDL_FRect bounds, std::string_view title, std::string_view description, std::vector<std::string_view> buttons, SDL_Texture *icon);
} // namespace seq::editor::ui
