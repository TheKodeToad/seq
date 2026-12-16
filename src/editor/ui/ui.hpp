#pragma once

#include <bitset>
#include <cstdint>
#include <functional>
#include <optional>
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
	bool tooltip_shown{};
	double tooltip_duration{};
	std::function<void(Context *)> modal_dialog;
	std::function<void(Context *)> modal_overlay;
};

struct DrawFilledRect {
	SDL_Rect rect;
	SDL_Color color;
};

struct DrawStrokedRect {
	SDL_Rect rect;
	SDL_Color color;
};

struct DrawTexture {
	SDL_Texture *texture;
	SDL_Rect src_rect{};
	SDL_Rect dst_rect;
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
	// draw appends a draw command. Commands are run in reverse order meaning that the first drawn elements are shown on top.
	void draw(DrawCommand cmd) {
		_commands.emplace_back(std::move(cmd));
	}

	// draw_on_top prepends a draw command. This shows on top due to commands being run in reverse order, as mentioned in draw.
	void draw_on_top(DrawCommand cmd) {
		_commands.emplace(_commands.begin(), std::move(cmd));
	}

	void push_clip(SDL_Rect rect);

	void pop_clip();

	void present(SDL_Renderer *renderer, float scale);

private:
	std::vector<DrawCommand> _commands;
	std::vector<SDL_Rect> _clips;
};

constexpr int spacing_small = 4;
constexpr int spacing_medium = 8;
constexpr int spacing_large = 12;

constexpr int button_size_small = 16;
constexpr int button_size_medium = 24;
constexpr int button_size_large = 32;

// KeyCombo represents a basic keyboard shortcut with modifiers are a key.
// All modifiers must be matched, though SDL_KMOD_CTRL, SDL_KMOD_ALT etc. allows for matching either the left or right key.
struct KeyCombo {
	SDL_Keymod modifiers;
	SDL_Scancode key;
};

// Some generic keyboard shortcuts for use with Context::key_combo_pressed follow.
// These are useful for convenience and to avoid duplication.
// If a shortcut ought to have multiple key combinations bound, it can easily be updated here.

constexpr KeyCombo shortcut_save{SDL_KMOD_CTRL, SDL_SCANCODE_S};

constexpr KeyCombo shortcut_save_as{SDL_KMOD_CTRL | SDL_KMOD_SHIFT, SDL_SCANCODE_S};

constexpr KeyCombo shortcut_open{SDL_KMOD_CTRL, SDL_SCANCODE_O};

constexpr KeyCombo shortcut_undo{SDL_KMOD_CTRL, SDL_SCANCODE_Z};

constexpr KeyCombo shortcut_select_all{SDL_KMOD_CTRL, SDL_SCANCODE_A};

constexpr std::array shortcut_redo{
	KeyCombo{SDL_KMOD_CTRL | SDL_KMOD_SHIFT, SDL_SCANCODE_Z},
	KeyCombo{SDL_KMOD_CTRL, SDL_SCANCODE_Y},
};

constexpr KeyCombo shortcut_copy{SDL_KMOD_CTRL, SDL_SCANCODE_C};

constexpr KeyCombo shortcut_cut{SDL_KMOD_CTRL, SDL_SCANCODE_X};

constexpr KeyCombo shortcut_paste{SDL_KMOD_CTRL, SDL_SCANCODE_V};

// Context provides a context for displaying UI elements.
struct Context {
	State *state = nullptr;
	Program *prg = nullptr;
	DrawCommandBuffer *draw_buf = nullptr;

	double delta_time = 0;
	SDL_MouseButtonFlags held_buttons = 0;
	SDL_MouseButtonFlags pressed_buttons = 0;
	// held_keys represents the set of keys which are currently held (but not necessarily pressed on the current frame).
	std::bitset<SDL_SCANCODE_COUNT> held_keys;
	// pressed_keys represents the set of keys which were pressed on the current frame.
	std::bitset<SDL_SCANCODE_COUNT> pressed_keys;
	SDL_Keymod modifier_keys = 0;
	SDL_Point mouse_pos{};
	SDL_Point mouse_motion{};
	SDL_Point mouse_wheel_motion{};
	float scale = 1;
	SDL_Rect screen_bounds{};

	const Theme *theme = nullptr;
	TTF_Font *ui_font_normal = nullptr;
	TTF_Font *ui_font_large = nullptr;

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

	// key_pressed returns true if the supplied key was pressed on the current frame.
	bool key_pressed(SDL_Scancode scancode) const {
		return pressed_keys[scancode];
	}

	// key_combo_pressed, given a single value, returns true if the supplied key combination was pressed on the current frame.
	bool key_combo_pressed(KeyCombo combo) const;

	// key_combo_pressed, given an array, returns true if any of the supplied key combinations were pressed on the current frame.
	template <std::size_t N>
	bool key_combo_pressed(std::array<KeyCombo, N> combos) const {
		for (const auto &combo : combos) {
			if (key_combo_pressed(combo)) {
				return true;
			}
		}
		return false;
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

	int text_width(TTF_Font *font, std::string_view text) const;

	int font_height(TTF_Font *font) const;
};

void show_modals(Context *ctx);

// clickable updates a clickable element.
// If the mouse is pressed while it is hovered, it will become the active element.
// If the mouse is released while it is hovered and active, true will be returned to indicate a click.
// It only handles the click logic, rendering and setting the cursor has to be done separately.
// See also: button.
bool clickable(Context *ctx, ID id, SDL_Rect bounds);

struct ButtonPalette {
	SDL_Color normal;
	SDL_Color hover;
	SDL_Color pressed;
	SDL_Color disabled;

	static ButtonPalette transparent(const Theme &theme);

	static ButtonPalette danger(const Theme &theme);
};

// button draws the background of a button and returns true if it is clicked.
// It also implements the logic for changing the cursor.
bool button(Context *ctx, ID id, SDL_Rect bounds, bool enabled = true);
bool button(Context *ctx, ID id, SDL_Rect bounds, bool enabled, ButtonPalette palette);

// text_button shows a button with text and returns true if it is clicked.
// The width should be determined with text_button_width and the height using a button_size_... constant.
bool text_button(Context *ctx, ID id, SDL_Rect bounds, std::string_view text, bool enabled, ButtonPalette palette);

int text_button_width(Context *ctx, std::string_view text);

// slider shows a slider using the provided parameters, and returns the new value when it has been changed by the user.
int slider(Context *ctx, ID id, SDL_Rect bounds, int current, int min, int max, int step, std::string_view suffix = {});

bool checkbox(Context *ctx, ID id, int x, int y, bool value, std::string_view text);

bool should_show_tooltip(const State &state, ID id);

void tooltip(Context *ctx, int center_x, int y, std::string_view text);

std::size_t message_box(
	Context *ctx,
	ID id,
	SDL_Rect bounds,
	std::string_view title,
	std::string_view description,
	std::vector<std::string_view> buttons,
	SDL_Texture *icon
);

// step_anim updates an animation based on the current and target value. delta should be passed from Context::delta_time.
// The result should be converted to an integer using std::round, since the lack of precision can cause the animation to get stuck.
double step_anim(double current, double target, double delta);
} // namespace seq::editor::ui
