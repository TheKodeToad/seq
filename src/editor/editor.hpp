#pragma once

#include <atomic>
#include <bitset>
#include <cassert>
#include <cstdint>
#include <mutex>
#include <utility>
#include <vector>

#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_scancode.h>

#include "config.hpp"
#include "project.hpp"
#include "resources.hpp"
#include "sdl_util.hpp"
#include "src/misc/result.hpp"
#include "ui/piano_roll.hpp"
#include "ui/side_pane.hpp"
#include "ui/theme.hpp"
#include "ui/ui.hpp"

union SDL_Event;
struct SDL_Renderer;
struct TTF_Font;
struct TTF_TextEngine;

namespace seq::editor {
class Instance;

class Program {
public:
	misc::Result<misc::Unit, std::string> init();

	int exec(int argc, char **argv);

	misc::Result<Instance *, std::string> spawn_instance();

	// try_spawn_instance attemps to spawn an instance of the program, and returns it if successful.
	// Otherwise, nullptr is returned and a message box is shown.
	Instance *try_spawn_instance();

	const ui::Theme &theme() const {
		return _theme;
	}

	const Config &config() const {
		return _config;
	}

	Config &update_config();

	TTF_Font *ui_font() const {
		return _ui_font.get();
	}

	TTF_Font *ui_font_l() const {
		return _ui_font_l.get();
	}

	SDL_Cursor *system_cursor(SDL_SystemCursor cursor) {
		return _system_cursors[cursor].get();
	}

private:
	std::pair<Instance *, bool> find_instance(std::uint64_t id);

	std::vector<std::unique_ptr<Instance>> _instances;
	ui::Theme _theme;
	Config _config;
	std::filesystem::path _config_path;
	bool _config_dirty = false;
	std::uint64_t _last_config_change = 0;
	std::array<UniqueSDLPtr<SDL_Cursor>, SDL_SYSTEM_CURSOR_COUNT> _system_cursors;
	UniqueSDLPtr<TTF_Font> _ui_font;
	UniqueSDLPtr<TTF_Font> _ui_font_l;
};

// Instance represents an instance (i.e. window) of the editor program.
class Instance {
public:
	Instance() = default;

	Instance(const Instance &) = delete;

	Instance(Instance &&) = delete;

	~Instance();

	Instance &operator=(const Instance &);

	Instance &operator=(Instance &&) noexcept;

	misc::Result<misc::Unit, std::string> init(const Program &prg);

	void save_state(Program *prg) const;

	// render processes the frame, and returns false if the instance should be closed.
	bool render(Program *prg);

	void handle_event(Program *prg, SDL_Event event);

	SDL_Window *window() const {
		return _window.get();
	}

	SDL_Renderer *renderer() const {
		return _renderer.get();
	}

	TTF_TextEngine *text_engine() const {
		return _text_engine.get();
	}

	SDL_Texture *texture(ResID res) const;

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

	std::span<const SampleInt> waveform() const {
		return _waveform;
	}

	Project &project() {
		return _project;
	}

	const Project &project() const {
		return _project;
	}

	void replace_project(Project project);

	void open_project(Program *prg, std::filesystem::path file_path);

	ChannelState preview_channel;

	void request_close();

	void trigger_open();

	void trigger_save();

	void trigger_save_as();

	void trigger_export();

private:
	void show_ui(ui::Context *ctx);

	void handle_shortcuts(ui::Context *ctx);

	void update_sound();

	void tick_playhead();

	void release_all();

	void handle_save();

	void handle_load(Program *prg, std::filesystem::path path);

	enum class FilePickerAction {
		open_project,
		save_project,
		export_project,
	};

	void show_file_picker(FilePickerAction action, std::span<const SDL_DialogFileFilter> filters, bool save);

	void handle_file_picker(Program *prg);

	void update_title() const;

	UniqueSDLPtr<SDL_Window> _window;
	UniqueSDLPtr<SDL_Renderer> _renderer;
	UniqueSDLPtr<TTF_TextEngine> _text_engine;
	UniqueSDLPtr<SDL_AudioStream> _audio_stream;

	std::array<UniqueSDLPtr<SDL_Texture>, ResData::count> _textures;

	std::uint64_t _last_timestamp = 0;
	int _fps = 0;
	int _fps_counter = 0;
	std::uint64_t _last_fps_sample = 0;

	bool _close_requested = false;
	std::bitset<SDL_SCANCODE_COUNT> _held_keys;
	std::bitset<SDL_SCANCODE_COUNT> _last_held_keys;
	SDL_MouseButtonFlags _held_buttons = 0;
	SDL_MouseButtonFlags _last_held_buttons = 0;
	SDL_FPoint _mouse_pos{-1, -1};
	bool _mouse_left = false;
	SDL_FPoint _last_mouse_pos{};
	SDL_FPoint _mouse_wheel_motion{};

	bool _playing = false;
	int _playhead = 0;
	int _playhead_start = 0;
	int _playhead_sub = 0;
	std::array<SampleInt, 150> _waveform{};

	Project _project;

	ui::State _ui_state;
	ui::DrawCommandBuffer _ui_draw_buf;
	ui::PianoRoll _piano_roll;
	ui::SidePane _side_pane;

	// _project_was_unsaved tracks whether the project had unsaved changes on the last frame in order to keep the title up-to-date.
	bool _project_was_unsaved = false;

	struct FilePickerResult {
		FilePickerAction action;
		std::mutex mutex;
		bool cancelled = false;
		std::optional<std::filesystem::path> path;
	};
	std::shared_ptr<FilePickerResult> _file_picker_result;
};
} // namespace seq::editor
