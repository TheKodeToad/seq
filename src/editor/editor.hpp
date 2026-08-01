#pragma once

#include <bitset>
#include <cassert>
#include <cstdint>
#include <utility>
#include <vector>

#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_scancode.h>

#include "piano_roll.hpp"
#include "project.hpp"
#include "resources.hpp"
#include "sdl_util.hpp"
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
	Result<Unit, std::string> init();

	int exec(int argc, char **argv);

	Result<Unit, std::string> spawn_instance();

	const ColorScheme &colors() const {
		return _colors;
	}

	TTF_Font *ui_font() const {
		return _ui_font.get();
	}

	TTF_Font *ui_font_l() const {
		return _ui_font.get();
	}

private:
	std::pair<EditorInstance *, bool> find_instance(std::uint64_t id);

	std::vector<std::unique_ptr<EditorInstance>> _instances;
	ColorScheme _colors;
	UniqueSDLPtr<TTF_Font> _ui_font;
	UniqueSDLPtr<TTF_Font> _ui_font_l;
};

// EditorInstance represents an instance of the editor program.
class EditorInstance {
public:
	EditorInstance() = default;

	EditorInstance(const EditorInstance &) = delete;

	EditorInstance(EditorInstance &&) = delete;

	~EditorInstance();

	EditorInstance &operator=(const EditorInstance &);

	EditorInstance &operator=(EditorInstance &&) noexcept;

	Result<Unit, std::string> init();

	// render processes the frame, and returns false if the instance should be closed.
	bool render(EditorProgram *prg);

	void handle_event(EditorProgram *prg, SDL_Event event);

	SDL_Window *window() const {
		return _window.get();
	}

	SDL_Renderer *renderer() const {
		return _renderer.get();
	}

	TTF_TextEngine *text_engine() const {
		return _text_engine.get();
	}

	SDL_Texture *texture(EditorRes res) const;

	int fps() const {
		return _fps;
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

	void handle_save();

	void handle_load(std::filesystem::path path);

	void update_title() const;

	UniqueSDLPtr<SDL_Window> _window;
	UniqueSDLPtr<SDL_Renderer> _renderer;
	UniqueSDLPtr<TTF_TextEngine> _text_engine;
	UniqueSDLPtr<SDL_AudioStream> _audio_stream;

	std::array<UniqueSDLPtr<SDL_Texture>, EditorResData::count> _textures;
	UniqueSDLPtr<SDL_Texture> _invalid_texture;

	std::uint64_t _last_timestamp = 0;
	int _fps = 0;
	int _fps_counter = 0;
	std::uint64_t _last_fps_sample = 0;

	bool _close_requested = false;
	std::bitset<SDL_SCANCODE_COUNT> _held_keys;
	std::bitset<SDL_SCANCODE_COUNT> _last_held_keys;
	SDL_MouseButtonFlags _held_buttons = 0;
	SDL_MouseButtonFlags _last_held_buttons = 0;
	SDL_FPoint _mouse_pos{};
	SDL_FPoint _last_mouse_pos{};
	SDL_FPoint _mouse_wheel_motion{};

	bool _playing = false;
	int _playhead = 0;
	int _playhead_start = 0;
	int _playhead_sub = 0;

	PianoRoll _piano_roll;

	// _project_was_unsaved tracks whether the project had unsaved changes on the last frame in order to keep the title up-to-date.
	bool _project_was_unsaved = false;
	bool *_cancel_open_dialog = nullptr;
	bool *_cancel_save_dialog = nullptr;
};

// EditorFrameContext state and state change for a single frame.
struct EditorFrameContext {
	EditorProgram *prg = nullptr;
	EditorInstance *inst = nullptr;
	double delta_time = 0;
	std::bitset<SDL_SCANCODE_COUNT> held_keys;
	std::bitset<SDL_SCANCODE_COUNT> pressed_keys;
	SDL_MouseButtonFlags held_buttons = 0;
	SDL_MouseButtonFlags pressed_buttons = 0;
	SDL_FPoint mouse_pos{};
	SDL_FPoint mouse_motion{};
	SDL_FPoint mouse_wheel_motion{};

	bool button_held(std::uint32_t button) const {
		return (held_buttons & SDL_BUTTON_MASK(button)) != 0;
	}

	bool button_pressed(std::uint32_t button) const {
		return (pressed_buttons & SDL_BUTTON_MASK(button)) != 0;
	}
};
