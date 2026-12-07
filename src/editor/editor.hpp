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
#include <tl/expected.hpp>

#include "config.hpp"
#include "project.hpp"
#include "resources.hpp"
#include "sdl_util.hpp"
#include "ui/piano_roll.hpp"
#include "ui/side_pane.hpp"
#include "ui/tab_strip.hpp"
#include "ui/theme.hpp"
#include "ui/toolbar.hpp"
#include "ui/ui.hpp"

union SDL_Event;
struct SDL_Renderer;
struct TTF_Font;
struct TTF_TextEngine;

namespace seq::editor {
class Instance;

class Tab {
public:
	bool playing() const {
		return _playing;
	}

	void play();

	void pause();

	int playhead() const {
		return _playhead;
	}

	void tick_playhead();

	float playhead_fractional() const;

	std::string playhead_time() const;

	void seek(int pos);

	Project &project() {
		return _project;
	}

	const Project &project() const {
		return _project;
	}

	void show_ui(ui::Context *ctx, SDL_Rect bounds);

	void request_close() {
		_close_requested = true;
	}

	void cancel_close() {
		_close_requested = false;
	}

	bool close_requested() const {
		return _close_requested;
	}

	void fill_sample_buffer(std::span<SampleInt> samples);

private:
	bool _playing = false;
	int _playhead = 0;
	int _playhead_start = 0;
	int _playhead_sub = 0;

	Project _project;

	ui::Toolbar _toolbar;
	ui::PianoRoll _piano_roll;
	ui::SidePane _side_pane;

	bool _close_requested = false;
};

class Program {
public:
	static tl::expected<Program, std::string> init();

	int exec(int argc, char **argv);

	const ui::Theme &theme() const {
		return _theme;
	}

	const Config &config() const {
		return _config;
	}

	Config &update_config();

	tl::expected<TTF_Font *, std::string> ui_font(int size);

	SDL_Cursor *system_cursor(SDL_SystemCursor cursor) {
		return _system_cursors[cursor].get();
	}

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

	Tab &active_tab() {
		return _tabs[_active_tab];
	}

	std::size_t active_tab_index() const {
		return _active_tab;
	}

	const Tab &active_tab() const {
		return _tabs[_active_tab];
	}

	void set_active_tab(std::size_t idx) {
		assert(idx < _tabs.size());
		_active_tab = idx;
	}

	void new_tab() {
		++_queued_new_tabs;
	}

	std::span<Tab> tabs() {
		return _tabs;
	}

	std::span<const Tab> tabs() const {
		return _tabs;
	}

	Project &active_project() {
		return active_tab().project();
	}

	const Project &active_project() const {
		return active_tab().project();
	}

	void open_project(std::filesystem::path file_path);

	ChannelState preview_channel;

	void trigger_open();

	void trigger_save();

	void trigger_save_as();

	void trigger_export();

private:
	Program() = default;

	enum class FilePickerAction {
		open_project,
		save_project,
		export_project,
	};

	void render();

	void handle_event(SDL_Event event);

	void show_ui(ui::Context *ctx);

	void handle_shortcuts(ui::Context *ctx);

	void update_sound();

	void release_all();

	void handle_save();

	void handle_load(std::filesystem::path path);

	void show_file_picker(FilePickerAction action, std::span<const SDL_DialogFileFilter> filters, bool save);

	void handle_file_picker();

	void save_state();

	void update_title() const;

	std::vector<Tab> _tabs;
	int _queued_new_tabs = 0;
	std::size_t _active_tab = 0;

	Config _config;
	std::filesystem::path _config_path;
	bool _config_dirty = false;
	std::uint64_t _last_config_change = 0;

	ui::Theme _theme;
	std::array<UniqueSDLPtr<SDL_Cursor>, SDL_SYSTEM_CURSOR_COUNT> _system_cursors;
	std::vector<TTF_Font *> _ui_font_by_size;
	std::array<UniqueSDLPtr<SDL_Texture>, ResData::count> _textures;

	UniqueSDLPtr<SDL_Window> _window;
	UniqueSDLPtr<SDL_Renderer> _renderer;
	UniqueSDLPtr<TTF_TextEngine> _text_engine;
	UniqueSDLPtr<SDL_AudioStream> _audio_stream;

	std::uint64_t _last_timestamp = 0;
	int _fps = 0;
	int _fps_counter = 0;
	std::uint64_t _last_fps_sample = 0;

	std::bitset<SDL_SCANCODE_COUNT> _held_keys;
	std::bitset<SDL_SCANCODE_COUNT> _last_held_keys;
	SDL_MouseButtonFlags _held_buttons = 0;
	SDL_MouseButtonFlags _last_held_buttons = 0;
	SDL_Point _mouse_pos{-1, -1};
	bool _mouse_left = false;
	SDL_Point _last_mouse_pos{};
	SDL_Point _mouse_wheel_motion{};

	ui::State _ui_state;
	ui::DrawCommandBuffer _ui_draw_buf;
	ui::TabStrip _tab_strip;
	double _ui_tab_offset = 0;

	struct TitleMemo {
		bool was_unsaved = false;
		std::size_t active_tab = 0;

		bool operator==(const TitleMemo &other) const = default;
	} _title_memo;

	struct FilePickerResult {
		FilePickerAction action;
		std::mutex mutex;
		bool cancelled = false;
		std::optional<std::filesystem::path> path;
	};
	std::shared_ptr<FilePickerResult> _file_picker_result;
};
} // namespace seq::editor
