#pragma once

#include <utility>
#include <variant>

#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_scancode.h>
#include <tl/expected.hpp>

#include "config.hpp"
#include "project.hpp"
#include "ui/piano_roll.hpp"
#include "ui/side_pane.hpp"
#include "ui/tab_strip.hpp"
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

	void pause(bool reset_playhead);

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

	ui::PianoRoll &piano_roll() {
		return _piano_roll;
	}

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

struct ClipboardEmpty {};

struct ClipboardNotes {
	SDL_Rect selection;
	std::vector<ProjectChannel::Column> columns;
};

// Clipboard represents the content of the clipboard.
using Clipboard = std::variant<ClipboardEmpty, ClipboardNotes>;

class Program {
public:
	static constexpr const char *name = "seq";
	static constexpr const char *id = "io.toadlabs.seq";

	struct Impl;

	Program(Impl *impl) : _impl{impl} {}

	~Program() = default;

	Program(const Program &) = delete;

	Program(Program &&) = default;

	Program &operator=(const Program &) = delete;

	Program &operator=(Program &&) = default;

	// config returns an immutable reference of the current configuration.
	const Config &config() const;

	// update_config returns a mutable reference of the current configuration and schedules it to be saved to ensure the changes are persistent.
	Config &update_config();

	SDL_Window *window() const;

	SDL_Renderer *renderer() const;

	TTF_TextEngine *text_engine() const;

	class TextureRef {
	public:
		TextureRef(std::string name) : _name{std::move(name)} {}

		SDL_Texture *get(Program *prg);

	private:
		std::string _name;
		SDL_Texture *_cached = nullptr;
		int _key = 0;
	};

	SDL_Texture *texture(const std::string &name) const;

	int fps() const;

	Tab &active_tab();
	const Tab &active_tab() const;

	std::size_t active_tab_index() const;

	void set_active_tab(std::size_t idx);

	// active_project returns the project of the active tab (shorthand for active_tab().project()).
	Project &active_project();
	const Project &active_project() const;

	// preview_channel returns the channel used for previewing notes.
	// Any playing notes will be played with the voice of the active channel.
	ChannelState &preview_channel();
	const ChannelState &preview_channel() const;

	// new_tab queues a new tab to be opened.
	// The tab won't be added until the next frame.
	void new_tab();

	std::span<Tab> tabs();
	std::span<const Tab> tabs() const;

	void open_project(std::filesystem::path file_path);

	// trigger_open triggers the open action, which shows a file dialog to select a project file to be loaded.
	void trigger_open();

	// trigger_save triggers the save action, which saves the project to its current file - only showing a file dialog if the project is not yet associated with a file (i.e. it is untitled).
	void trigger_save();

	// trigger_save_as works the same as trigger_save, except the file dialog is always shown, and the project's associated file is always updated to whatever file is selected.
	void trigger_save_as();

	// trigger_export triggers the export action, which shows a file dialog to select where to save to
	void trigger_export();

	// clipboard returns the value of the internal clipboard, used for non text selections which are not useful to other applications.
	// This is distinct from the system clipboard.
	const Clipboard &clipboard();

	// copy sets or "copies" a value to the internal clipboard, so that clipboard will return the same value.
	void copy(Clipboard val);

private:
	Impl *_impl;
};
} // namespace seq::editor
