#pragma once

#include <cassert>
#include <cstdint>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_scancode.h>

#include "piano_roll.hpp"
#include "sdl_util.hpp"
#include "project.hpp"
#include "src/misc/result.hpp"

class EditorInstance;
union SDL_Event;
struct SDL_Renderer;
struct TTF_Font;
struct TTF_TextEngine;

struct ColorScheme {
	SDL_Color bg{}, bg_hover{}, fg{}, fg_faded{};
	SDL_Color playhead{};
	SDL_Color piano_key{}, piano_key_hover{};
	SDL_Color piano_key_sharp{}, piano_key_sharp_hover{};
	SDL_Color piano_roll_bg{};
	SDL_Color piano_roll_grid{};
};

class EditorProgram {
public:
	EditorProgram() = default;

	Result<Unit, std::string> init();

	int exec(int argc, const char **argv);

	Result<Unit, std::string> spawn_instance();

	const ColorScheme &colors() const {
		return _colors;
	}

	TTF_Font *ui_font() const {
		return _ui_font.get();
	}

	TTF_Font *clock_font() const {
		return _clock_font.get();
	}

private:
	std::pair<EditorInstance *, bool> find_instance(std::uint64_t id);

	std::vector<EditorInstance> _instances;
	ColorScheme _colors;
	UniqueSDLPtr<TTF_Font> _ui_font;
	UniqueSDLPtr<TTF_Font> _clock_font;
};

// EditorInstance represents an instance of the editor program.
class EditorInstance {
public:
	EditorInstance() = default;

	Result<Unit, std::string> init();

	// render processes the frame, and returns false if the instance should be closed.
	bool render(EditorProgram &prg);

	void handle_event(EditorProgram &prg, SDL_Event event);

	SDL_Window *window() const {
		return _window.get();
	}

	SDL_Renderer *renderer() const {
		return _renderer.get();
	}

	TTF_TextEngine *text_engine() const {
		return _text_engine.get();
	}

	SDL_Texture *texture(std::string_view name) const;

	double delta_time() const {
		return _delta_time;
	}

	int fps() const {
		return _fps;
	}

	bool key_down(SDL_Scancode code) const {
		return _keyboard[code];
	}

	bool key_pressed(SDL_Scancode code) const {
		return _keyboard_pressed[code];
	}

	SDL_MouseButtonFlags mouse_buttons() const {
		return _mouse_buttons;
	}

	bool mouse_button_down(int button) const {
		return (_mouse_buttons & SDL_BUTTON_MASK(button)) != 0;
	}

	SDL_MouseButtonFlags pressed_mouse_buttons() const {
		return _pressed_mouse_buttons;
	}

	bool mouse_button_pressed(int button) const {
		return (pressed_mouse_buttons() & SDL_BUTTON_MASK(button)) != 0;
	}

	const SDL_FPoint &mouse_pos() const {
		return _mouse_pos;
	}

	const SDL_FPoint &mouse_moved() const {
		return _mouse_moved;
	}

	// mouse_wheel returns the mouse wheel motion. The value is reset to 0 after every frame.
	const SDL_FPoint &mouse_wheel() const {
		return _mouse_wheel;
	}

	bool playing() const {
		return _playing;
	}

	void play();

	void pause();

	int playhead() const {
		return _playhead;
	}

	float playhead_fractional() const;

	std::string playhead_time() const;

	void seek(int pos);

	Project project;

	void trigger_open();

	void trigger_save();
	
	void trigger_save_as();

private:
	void update_sound();

	void tick_playhead();

	void release_all();

	static void handle_save_dialog(void *userdata, const char *const *filelist, int filter);

	static void handle_open_dialog(void *userdata, const char *const *filelist, int filter);

	void handle_save();

	void handle_load(std::filesystem::path path);

	void update_title() const;

	UniqueSDLPtr<SDL_Window> _window;
	UniqueSDLPtr<SDL_Renderer> _renderer;
	UniqueSDLPtr<TTF_TextEngine> _text_engine;
	UniqueSDLPtr<SDL_AudioStream> _audio_stream;

	std::unordered_map<std::string_view, UniqueSDLPtr<SDL_Texture>> _textures;
	UniqueSDLPtr<SDL_Texture> _invalid_texture;

	std::uint64_t _last_timestamp = 0;
	double _delta_time = 0;
	int _fps = 0;
	int _fps_counter = 0;
	std::uint64_t _last_fps_sample = 0;

	bool _close_requested = false;
	std::array<bool, SDL_SCANCODE_COUNT> _keyboard{};
	std::array<bool, SDL_SCANCODE_COUNT> _keyboard_pressed{};
	SDL_MouseButtonFlags _mouse_buttons = 0;
	SDL_MouseButtonFlags _pressed_mouse_buttons = 0;
	SDL_FPoint _mouse_pos{0, 0};
	SDL_FPoint _mouse_moved{0, 0};
	SDL_FPoint _mouse_wheel{0, 0};

	bool _playing = false;
	int _playhead = 0;
	int _playhead_start = 0;
	int _playhead_sub = 0;

	PianoRoll _piano_roll;

	// _project_was_unsaved tracks whether the project had unsaved changes on the last frame in order to keep the title up-to-date.
	bool _project_was_unsaved = false;
};
