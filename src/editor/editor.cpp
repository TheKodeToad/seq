#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string_view>
#include <utility>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3_image/SDL_image.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <fmt/base.h>
#include <fmt/format.h>

#include "editor.hpp"
#include "export.hpp"
#include "resources.hpp"
#include "src/misc/result.hpp"
#include "src/platform/platform.hpp"
#include "ui/toolbar.hpp"
#include "ui/ui.hpp"

namespace seq::editor {
static void report_internal_error(std::string_view message) {
	std::string formatted_msg = fmt::format("An internal error occured:\n{}", message);
	SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Oh Dear", formatted_msg.c_str(), nullptr);
}

static misc::Result<int, std::string> exec(int argc, char **argv) {
	bool ok = SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO);
	if (!ok) {
		return misc::err(fmt::format("SDL_Init failed: {}", SDL_GetError()));
	}
	misc::ScopeGuard auto_sdl_quit{SDL_Quit};

	ok = TTF_Init();
	if (!ok) {
		return misc::err(fmt::format("TTF_Init failed: {}", SDL_GetError()));
	}
	misc::ScopeGuard auto_ttf_quit{TTF_Quit};

	Program prg;

	auto init_result = prg.init();
	if (!init_result.is_ok()) {
		return misc::err(fmt::format("Program::init failed: {}", init_result.error()));
	}

	return prg.exec(argc, argv);
}

constexpr const char *program_name = "seq";
constexpr const char *program_id = "io.toadlabs.seq";

static int main_impl(int argc, char **argv) {
	SDL_SetAppMetadata(program_name, "N/A", program_id);

#ifndef NDEBUG
	SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
#endif
	SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");

	auto result = exec(argc, argv);
	if (!result.is_ok()) {
		report_internal_error(result.error());
		fmt::println("{}", result.error());
		return EXIT_FAILURE;
	}

	return result.value();
}

misc::Result<misc::Unit, std::string> Program::init() {
	_instances.reserve(128);

	auto config_base = seq::platform::config_base();
	if (!config_base.has_value()) {
		return misc::err(fmt::format("could not find application data folder"));
	}

	std::filesystem::path app_data_dir = config_base.value() / program_name;

	_config_path = app_data_dir / "config.ini";

	auto config = Config::load(_config_path);
	if (!config.is_ok()) {
		return misc::err(fmt::format("failed to load config: {}", config.error()));
	}
	_config = std::move(config.value());

	auto dark_theme = ResData::get(ResID::theme_dark);
	auto dark_theme_result = _theme.parse(dark_theme.content);
	if (!dark_theme_result.is_ok()) {
		return misc::err(fmt::format("failed to load builtin dark theme: {}", dark_theme_result.error()));
	}

	for (int i = 0; i < SDL_SYSTEM_CURSOR_COUNT; ++i) {
		SDL_Cursor *cursor = SDL_CreateSystemCursor(SDL_SystemCursor(i));
		if (cursor == nullptr) {
			return misc::err(fmt::format("failed to load system cursor {}: {}", i, SDL_GetError()));
		}

		_system_cursors[i].reset(cursor);
	}

	auto instance_result = spawn_instance();
	if (!instance_result.is_ok()) {
		return misc::err(fmt::format("failed to spawn initial instance: {}", instance_result.error()));
	}

	return misc::Unit{};
}

int Program::exec(int, char **) {
	auto auto_config_save = [this] {
		_config_dirty = false;
		if (!_config.save(_config_path)) {
			report_internal_error("Automatic config save failed");
		}
	};

	while (!_instances.empty()) {
		if (_config_dirty && SDL_GetTicks() >= _last_config_change + 1000) {
			fmt::println("Automatically saving config from timer");
			auto_config_save();
		}

		SDL_Event event;
		while (SDL_PollEvent(&event)) {
			switch (event.type) {
			// global
			case SDL_EVENT_QUIT:
				for (auto &inst : _instances) {
					inst->handle_event(this, event);
				}
				break;
			// per-window
			case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
			case SDL_EVENT_WINDOW_MOUSE_LEAVE:
			case SDL_EVENT_MOUSE_MOTION:
			case SDL_EVENT_MOUSE_WHEEL:
			case SDL_EVENT_MOUSE_BUTTON_UP:
			case SDL_EVENT_MOUSE_BUTTON_DOWN:
			case SDL_EVENT_KEY_DOWN:
			case SDL_EVENT_KEY_UP:
			case SDL_EVENT_DROP_FILE: {
				auto [inst, found_inst] = find_instance(event.window.windowID);
				if (found_inst) {
					inst->handle_event(this, event);
				}
				break;
			}
			default:
				break;
			}
		}

		for (std::size_t i = _instances.size(); i-- > 0;) {
			auto &inst = _instances[i];
			bool keep = inst->render(this);
			if (!keep) {
				// swap and pop removal
				if (_instances.size() == 1) {
					inst->save_state(this);
				}
				inst = std::move(_instances.back());
				_instances.pop_back();
			}
		}
	}

	if (_config_dirty) {
		fmt::println("Automatically saving config from quit");
		auto_config_save();
	}

	return EXIT_SUCCESS;
}

misc::Result<Instance *, std::string> Program::spawn_instance() {
	auto inst = std::make_unique<Instance>();

	auto init_result = inst->init(*this);
	if (!init_result.is_ok()) {
		return misc::err(init_result.error());
	}

	return _instances.emplace_back(std::move(inst)).get();
}

Instance *Program::try_spawn_instance() {
	auto result = spawn_instance();
	if (!result.is_ok()) {
		auto message = fmt::format("An internal error occured whilst creating a new window: {}", result.error());
		report_internal_error(message);
		return nullptr;
	}

	return result.value();
}

std::pair<Instance *, bool> Program::find_instance(std::uint64_t id) {
	for (auto &inst : _instances) {
		if (SDL_GetWindowID(inst->window()) == id) {
			return {inst.get(), true};
		}
	}

	return {nullptr, false};
}

Config &Program::update_config() {
	_config_dirty = true;
	_last_config_change = SDL_GetTicks();
	return _config;
}

misc::Result<TTF_Font *, std::string> Program::ui_font(int size) {
	if (size == 0) {
		return misc::err(std::string{"invalid size: 0"});
	}

	if (_ui_font_by_size.size() < std::size_t(size)) {
		_ui_font_by_size.resize(size);
	}

	auto &entry = _ui_font_by_size[std::size_t(size) - 1];
	if (entry != nullptr) {
		return entry;
	}

	auto font_content = ResData::get(ResID::font_ui).content;
	TTF_Font *font = TTF_OpenFontIO(SDL_IOFromConstMem(font_content), true, float(size));
	if (font == nullptr) {
		return misc::err(std::string{SDL_GetError()});
	}

	entry = font;
	return font;
}

constexpr int samples_per_second = 44'100;
constexpr int buffer_size = samples_per_second / 10;

misc::Result<misc::Unit, std::string> Instance::init(const Program &prg) {
	SDL_Window *window = nullptr;
	SDL_Renderer *renderer = nullptr;

	SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
	if (prg.config().window_maximized) {
		flags |= SDL_WINDOW_MAXIMIZED;
	}

	bool ok = SDL_CreateWindowAndRenderer(
		"seq",
		prg.config().window_width,
		prg.config().window_height,
		flags,
		&window,
		&renderer
	);
	if (!ok) {
		return misc::err(fmt::format("failed to create window: {}", SDL_GetError()));
	}

	_window.reset(window);
	_renderer.reset(renderer);

	SDL_SetRenderVSync(renderer, 1);

	TTF_TextEngine *text_engine = TTF_CreateRendererTextEngine(renderer);
	if (text_engine == nullptr) {
		return misc::err(fmt::format("failed to create text engine: {}", SDL_GetError()));
	}
	_text_engine.reset(text_engine);

	SDL_AudioSpec spec{
		.format = SDL_AUDIO_S16,
		.channels = 1,
		.freq = samples_per_second,
	};
	SDL_AudioDeviceID audio_device_id = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
	if (audio_device_id == 0) {
		return misc::err(fmt::format("failed to create audio device: {}", SDL_GetError()));
	}

	SDL_AudioStream *audio_stream = SDL_OpenAudioDeviceStream(audio_device_id, &spec, nullptr, nullptr);
	if (audio_stream == nullptr) {
		return misc::err(fmt::format("failed to create audio stream: {}", SDL_GetError()));
	}
	_audio_stream.reset(audio_stream);

	SDL_ResumeAudioStreamDevice(audio_stream);

	for (int i = 0; i < int(ResID::end); ++i) {
		auto res = ResData::get(ResID(i));
		if (!res.filename.ends_with(".png")) {
			continue;
		}

		SDL_Texture *texture = IMG_LoadTexture_IO(renderer, SDL_IOFromConstMem(res.content), true);
		if (texture == nullptr) {
			return misc::err(fmt::format("failed to load texture from resource {}: {}", res.filename, SDL_GetError()));
		}

		SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);

		_textures[i].reset(texture);
	}

	update_title();

	return misc::Unit{};
}

void Instance::save_state(Program *prg) const {
	bool maximized = (SDL_GetWindowFlags(window()) & SDL_WINDOW_MAXIMIZED) != 0;
	if (maximized) {
		if (!prg->config().window_maximized) {
			prg->update_config().window_maximized = true;
		}
	} else {
		int w{}, h{};
		SDL_GetWindowSize(window(), &w, &h);

		if (
			prg->config().window_maximized
			|| prg->config().window_width != w
			|| prg->config().window_height != h
		) {
			auto &conf = prg->update_config();
			conf.window_maximized = false;
			conf.window_width = w;
			conf.window_height = h;
		}
	}
}

static void unsaved_modal(ui::Context *ctx) {
	if (!ctx->inst->project().has_unsaved_changes()) {
		ctx->inst->request_close();
		return;
	}

	SDL_Rect outer_bounds = ctx->screen_bounds;
	constexpr int message_width = 400;
	constexpr int message_height = 100;
	SDL_Rect bounds = {(outer_bounds.w - message_width) / 2, (outer_bounds.h - message_height) / 2, message_width, message_height};

	std::size_t selected = ui::message_box(
		ctx,
		UNIQUE_SEQ_EDITOR_UI_ID,
		bounds,
		"Unsaved Changes",
		"The current sequence has unsaved changes.\nWould you like to save them before closing?",
		{"Cancel", "Don't Save", "Save"},
		ctx->inst->texture(ResID::icon_message_box_warning)
	);
	switch (selected) {
	default:
		assert(selected == 0);
		break;
	case 1:
		ctx->state->modal_dialog = nullptr;
		break;
	case 2:
		ctx->inst->replace_project(Project{});
		ctx->inst->request_close();
		break;
	case 3:
		ctx->inst->trigger_save();
		break;
	}
}

bool Instance::render(Program *prg) {
	if (_close_requested) {
		if (_project.has_unsaved_changes()) {
			_close_requested = false;
			SDL_RaiseWindow(window());
			_ui_state.modal_dialog = unsaved_modal;
		} else {
			return false;
		}
	}

	std::uint64_t pre_frame_ns = SDL_GetTicksNS();
	double delta_time = 0;
	if (_last_timestamp != 0) {
		delta_time = double(pre_frame_ns - _last_timestamp) / 1'000'000'000.0;
	}
	_last_timestamp = pre_frame_ns;

	update_sound();
	handle_file_picker(prg);

	SDL_Point mouse_pos = _mouse_pos;
	if (_mouse_left) {
		// HACK: keep previous position for a frame to avoid weird behaviour if the mouse leave event happens at the time as mouse release
		mouse_pos = _last_mouse_pos;
		_mouse_left = false;
	}

	float scale = SDL_GetWindowDisplayScale(window());

	auto ui_font_normal = prg->ui_font(int(11 * scale));
	if (!ui_font_normal.is_ok()) {
		throw std::runtime_error(fmt::format("failed to load UI font at normal size: {}", ui_font_normal.error()));
	}

	auto ui_font_large = prg->ui_font(int(14 * scale));
	if (!ui_font_normal.is_ok()) {
		throw std::runtime_error(fmt::format("failed to load UI font at normal size: {}", ui_font_normal.error()));
	}

	int screen_w = 0, screen_h = 0;
	SDL_GetCurrentRenderOutputSize(renderer(), &screen_w, &screen_h);
	SDL_SystemCursor chosen_cursor = SDL_SYSTEM_CURSOR_DEFAULT;

	ui::Context ctx{
		.state = &_ui_state,
		.prg = prg,
		.inst = this,
		.draw_buf = &_ui_draw_buf,
		.delta_time = delta_time,
		.held_buttons = _held_buttons,
		.pressed_buttons = _held_buttons & ~_last_held_buttons,
		.held_keys = _held_keys,
		.pressed_keys = _held_keys & ~_last_held_keys,
		.mouse_pos = mouse_pos,
		.mouse_motion = SDL_Point{mouse_pos.x - _last_mouse_pos.x, mouse_pos.y - _last_mouse_pos.y},
		.mouse_wheel_motion = _mouse_wheel_motion,
		.scale = scale,
		.screen_bounds = SDL_Rect{0, 0, int(float(screen_w) / scale), int(float(screen_h) / scale)},
		.theme = &prg->theme(),
		.ui_font_normal = ui_font_normal.value(),
		.ui_font_large = ui_font_large.value(),
		.cursor_out = &chosen_cursor,
	};

	if (_file_picker_result != nullptr) {
		ctx.block_input();
	}

	handle_shortcuts(&ctx);

	show_ui(&ctx);

	_ui_draw_buf.present(renderer(), scale);

	if ((SDL_GetWindowFlags(window()) & SDL_WINDOW_MOUSE_FOCUS) != 0) {
		SDL_SetCursor(prg->system_cursor(chosen_cursor));
	}

	SDL_SetRenderDrawColor(renderer(), 255, 255, 255, 255);
	SDL_RenderPresent(renderer());

	if (_project_was_unsaved != _project.has_unsaved_changes()) {
		_project_was_unsaved = _project.has_unsaved_changes();
		update_title();
	}

	for (std::size_t i = 0; i < 9; ++i) {
		auto key = SDL_Scancode(SDL_SCANCODE_1 + i);
		if (ctx.key_pressed(key) && i < _project.channels().size()) {
			_project.set_active_channel(i);
		}
	}

	_last_held_keys = _held_keys;
	_last_held_buttons = _held_buttons;
	_last_mouse_pos = _mouse_pos;
	if (_mouse_left) {
		_mouse_left = false;
		_mouse_pos = {-1, -1};
	}
	_mouse_wheel_motion = {0, 0};

	std::uint64_t post_frame_ms = SDL_GetTicks();

	if (_last_fps_sample == 0) {
		_last_fps_sample = post_frame_ms;
	}

	++_fps_counter;
	if (SDL_GetTicks() - _last_fps_sample >= 1000) {
		_last_fps_sample = post_frame_ms;
		_fps = _fps_counter;
		_fps_counter = 0;
	}
	return true;
}

void Instance::handle_event(Program *prg, SDL_Event event) {
	switch (event.type) {
	case SDL_EVENT_QUIT:
	case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
		_close_requested = true;
		break;
	case SDL_EVENT_WINDOW_MOUSE_LEAVE:
		_mouse_pos = SDL_Point{-1, -1};
		_mouse_left = true;
		break;
	case SDL_EVENT_KEY_DOWN:
		_held_keys[event.key.scancode] = true;
		break;
	case SDL_EVENT_KEY_UP:
		_held_keys[event.key.scancode] = false;
		break;
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
		_held_buttons |= SDL_BUTTON_MASK(event.button.button);
		break;
	case SDL_EVENT_MOUSE_BUTTON_UP:
		_held_buttons &= ~SDL_BUTTON_MASK(event.button.button);
		break;
	case SDL_EVENT_MOUSE_MOTION: {
		float divisor = SDL_GetWindowDisplayScale(window()) / SDL_GetWindowPixelDensity(window());
		float x = event.motion.x / divisor;
		float y = event.motion.y / divisor;
		_mouse_pos = SDL_Point{int(x), int(y)};
		break;
	}
	case SDL_EVENT_MOUSE_WHEEL:
		_mouse_wheel_motion.x += int(event.wheel.x);
		_mouse_wheel_motion.y += int(event.wheel.y);
		break;
	case SDL_EVENT_DROP_FILE: {
		// FIXME: we load all files even though only the last will have any effect
		std::string_view data_view = event.drop.data;
		std::filesystem::path path{misc::char_to_u8_string_view(data_view)};

		if (!project().pristine()) {
			Instance *new_instance = prg->try_spawn_instance();
			if (new_instance == nullptr) {
				// NOTE: we've already shown an error, there's nothing good we can do
				return;
			}

			new_instance->handle_load(prg, std::move(path));
		} else {
			handle_load(prg, std::move(path));
		}
		break;
	}
	default:
		break;
	}
}

SDL_Texture *Instance::texture(ResID res) const {
	SDL_Texture *result = _textures[std::size_t(res)].get();
	assert(result != nullptr);
	return result;
}

static void play_notes_at_playhead(Instance &inst) {
	if (std::size_t(inst.playhead()) >= inst.project().length()) {
		return;
	}

	int beat_rate = inst.project().samples_per_beat(samples_per_second);

	for (ProjectChannel &channel : inst.project().channels()) {
		for (auto note : channel.notes_starting_at(inst.playhead())) {
			if (note.duration == 0) {
				continue;
			}

			channel.state.press_key(note.key, beat_rate * note.duration);
		}
	}
}

void Instance::play() {
	_playing = true;
	play_notes_at_playhead(*this);
}

void Instance::pause() {
	_playing = false;
	_playhead = _playhead_start;
	_playhead_sub = 0;

	for (ProjectChannel &channel : _project.channels()) {
		channel.state.release_all();
	}
}

float Instance::playhead_fractional() const {
	float sub = float(_playhead_sub) / float(_project.samples_per_beat(samples_per_second));
	return float(_playhead) + sub;
}

std::string Instance::playhead_time() const {
	int time_millis = _playhead * _project.millis_per_beat();
	time_millis += _playhead_sub * 1000 / samples_per_second;

	int millis = time_millis % 1000;
	time_millis /= 1000;
	int secs = time_millis % 60;
	time_millis /= 60;
	int mins = time_millis;

	return fmt::format("{:02}:{:02}:{:03}", mins, secs, millis);
}

void Instance::seek(int pos) {
	_playhead = pos;
	_playhead = std::max(_playhead, 0);
	_playhead_start = _playhead;
	_playhead_sub = 0;

	if (_playing) {
		for (ProjectChannel &channel : _project.channels()) {
			channel.state.release_all();
		}
		play_notes_at_playhead(*this);
	}
}

void Instance::replace_project(Project project) {
	_project = std::move(project);
	_project_was_unsaved = false;
	update_title();

	_playing = false;
	_playhead = 0;
	_playhead_start = 0;
	_playhead_sub = 0;
}

void Instance::open_project(Program *prg, std::filesystem::path file_path) {
	if (!_project.pristine()) {
		Instance *new_instance = prg->try_spawn_instance();
		if (new_instance == nullptr) {
			// NOTE: we've already shown an error, there's nothing good we can do
			return;
		}

		new_instance->handle_load(prg, std::move(file_path));
	} else {
		handle_load(prg, std::move(file_path));
	}
}

void Instance::request_close() {
	_close_requested = true;
}

void Instance::trigger_open() {
	static const auto filters = std::to_array<SDL_DialogFileFilter>({
		{"seq Sequence File", "seq"},
		{"All Files", "*"},
	});
	show_file_picker(FilePickerAction::open_project, filters, false);
}

void Instance::trigger_save() {
	if (_project.path().empty()) {
		trigger_save_as();
	} else {
		handle_save();
	}
}

void Instance::trigger_save_as() {
	static const auto filters = std::to_array<SDL_DialogFileFilter>({{"seq Sequence File", "seq"}});
	show_file_picker(FilePickerAction::save_project, filters, true);
}

void Instance::trigger_export() {
	static const auto filters = std::to_array<SDL_DialogFileFilter>({
		{"WAV Audio", "wav"},
		{"All Files", "*"},
	});
	show_file_picker(FilePickerAction::export_project, filters, true);
}

void Instance::show_ui(ui::Context *ctx) {
	SDL_Rect bounds = ctx->screen_bounds;
	_ui_state.hovered = ui::ID::null;

	ui::show_modals(ctx);

	constexpr int toolbar_height = 32;
	SDL_Rect toolbar_bounds{0, 0, bounds.w, toolbar_height};

	constexpr int side_pane_width = 200;
	SDL_Rect content_bounds{0, toolbar_height, bounds.w, bounds.h - toolbar_height};
	SDL_Rect side_pane_bounds{
		content_bounds.x,
		content_bounds.y,
		side_pane_width,
		content_bounds.h
	};
	SDL_Rect piano_roll_bounds{
		content_bounds.x + side_pane_width,
		content_bounds.y,
		content_bounds.w - side_pane_width,
		content_bounds.h
	};

	ui::toolbar(ctx, toolbar_bounds);
	_side_pane.show(ctx, side_pane_bounds);
	_piano_roll.show(ctx, piano_roll_bounds);

	SDL_SetRenderDrawColor(renderer(), 0, 0, 0, 255);
	SDL_RenderClear(renderer());

	if ((_held_buttons & SDL_BUTTON_LEFT) == 0) {
		_ui_state.active = ui::ID::null;
	}
}

void Instance::handle_shortcuts(ui::Context *ctx) {
	if (ctx->key_pressed(SDL_SCANCODE_SPACE)) {
		if (playing()) {
			pause();
		} else {
			play();
		}
	}

	if (ctx->key_held(SDL_SCANCODE_LCTRL)) {
		if (ctx->key_pressed(SDL_SCANCODE_Z)) {
			if (ctx->key_held(SDL_SCANCODE_LSHIFT)) {
				if (_project.can_redo()) {
					_project.redo();
				}
			} else {
				if (_project.can_undo()) {
					_project.undo();
				}
			}
		} else if (ctx->key_pressed(SDL_SCANCODE_S)) {
			if (ctx->key_held(SDL_SCANCODE_LSHIFT)) {
				trigger_save_as();
			} else {
				trigger_save();
			}
		} else if (ctx->key_pressed(SDL_SCANCODE_O)) {
			trigger_open();
		}
	}
}

void Instance::update_sound() {
	int queued = SDL_GetAudioStreamQueued(_audio_stream.get());
	if (queued < 0) {
		// FIXME: don't just ignore it you berk
		return;
	}
	if (queued < buffer_size) {
		int sample_count = buffer_size - queued;
		static std::array<SampleInt, buffer_size> samples;
		samples.fill(0);

		for (int i = 0; i < sample_count; ++i) {
			for (ProjectChannel &channel : _project.channels()) {
				SampleInt next = channel.state.next_sample(samples_per_second, channel.voice);
				if (channel.muted) {
					continue;
				}

				samples[i] = misc::add_saturating(samples[i], next);
			}
			const ProjectChannel &active_channel = _project.active_channel();
			samples[i] = misc::add_saturating(samples[i], preview_channel.next_sample(samples_per_second, active_channel.voice));

			tick_playhead();
		}

		if (std::size_t(sample_count) < _waveform.size()) {
			std::shift_left(
				_waveform.begin(),
				_waveform.end(),
				sample_count
			);
			std::copy(
				samples.begin(),
				samples.begin() + sample_count,
				_waveform.begin() + _waveform.size() - sample_count
			);
		} else {
			std::copy(
				samples.begin() + sample_count - _waveform.size(),
				samples.begin() + sample_count,
				_waveform.begin()
			);
		}

		SDL_PutAudioStreamData(_audio_stream.get(), samples.data(), int(sample_count * sizeof(std::int16_t)));
	}
}

void Instance::tick_playhead() {
	if (!playing()) {
		return;
	}
	if (_playhead >= int(project().length())) {
		_playhead = 0;
		_playhead_sub = 0;
		for (ProjectChannel &channel : _project.channels()) {
			channel.state.release_all();
		}
		play_notes_at_playhead(*this);
		return;
	}

	++_playhead_sub;

	int beat_rate = _project.samples_per_beat(samples_per_second);
	if (_playhead_sub > beat_rate) {
		++_playhead;
		_playhead_sub = 0;

		play_notes_at_playhead(*this);
	}
}

void Instance::handle_save() {
	auto result = _project.save();
	_project_was_unsaved = false;
	update_title();

	if (!result.is_ok()) {
		// FIXME: this should be a dialog box instead of just printing to the console
		fmt::println(stderr, "failed to save - err code: {}", int(result.error()));
		return;
	}
}

void Instance::handle_load(Program *prg, std::filesystem::path path) {
	auto result = Project::load(std::move(path));
	if (!result.is_ok()) {
		_ui_state.modal_dialog = [error = result.error()](ui::Context *ctx) {
			SDL_Rect outer_bounds = ctx->screen_bounds;
			constexpr int message_width = 400;
			constexpr int message_height = 100;
			SDL_Rect bounds = {(outer_bounds.w - message_width) / 2, (outer_bounds.h - message_height) / 2, message_width, message_height};

			std::size_t button = ui::message_box(
				ctx,
				UNIQUE_SEQ_EDITOR_UI_ID,
				bounds,
				"Loading Failed",
				fmt::format("The selected file could not be loaded properly.\nReason: {}.", sequence_read_error_string(error)),
				{"OK"},
				ctx->inst->texture(ResID::icon_message_box_error)
			);
			if (button != 0) {
				ctx->state->modal_dialog = nullptr;
			}
		};
		return;
	}

	prg->update_config().add_recent_file(std::string{misc::u8_to_char_string_view(result.value().path().u8string())});
	replace_project(std::move(result.value()));
}

void Instance::show_file_picker(FilePickerAction action, std::span<const SDL_DialogFileFilter> filters, bool save) {
	if (_file_picker_result != nullptr) {
		return;
	}

	_file_picker_result = std::make_shared<FilePickerResult>(action);

	auto callback = [result = _file_picker_result](std::string_view file_path_str) {
		std::lock_guard result_lock{result->mutex};

		auto file_path_u8 = misc::char_to_u8_string_view(file_path_str);
		std::filesystem::path file_path{file_path_u8};
		if (file_path.empty()) {
			result->cancelled = true;
			return;
		}

		result->path = file_path;
	};

	if (save) {
		SDL_ShowSaveFileDialog(
			[next = std::move(callback)](const char *file, int) {
				if (file == nullptr) {
					next(std::string_view{});
				} else {
					next(file);
				}
			},
			window(),
			filters
		);
	} else {
		SDL_ShowOpenFileDialog(
			[next = std::move(callback)](auto files, int) {
				assert(files.empty() || files.size() == 1);
				std::string_view path;
				if (!files.empty()) {
					path = files[0];
				}

				next(path);
			},
			window(),
			filters
		);
	}
}

void Instance::handle_file_picker(Program *prg) {
	if (_file_picker_result == nullptr) {
		return;
	}

	if (_file_picker_result->cancelled) {
		_file_picker_result.reset();
		return;
	}

	if (!_file_picker_result->path.has_value()) {
		return;
	}

	auto result = std::move(_file_picker_result);
	switch (result->action) {
	case FilePickerAction::open_project:
		open_project(prg, std::move(result->path.value()));
		break;
	case FilePickerAction::save_project: {
		std::filesystem::path path = std::move(result->path.value());
		if (path.extension() != u8".seq") {
			path += u8".seq";
		}

		project().set_path(std::move(path));
		handle_save();
		break;
	}
	case FilePickerAction::export_project:
		std::ofstream out{std::move(result->path.value()), std::ios::binary};

		if (!export_wav(out, project(), samples_per_second)) {
			fmt::println("failed to export wav file");
			return;
		}

		out.close();
		if (out.fail()) {
			fmt::println("failed to close exported wav file");
		}
		break;
	}
}

void Instance::update_title() const {
	fmt::memory_buffer title;
	if (_project.has_unsaved_changes()) {
		fmt::format_to(std::back_inserter(title), "{} * - seq", _project.display_filename());
	} else {
		fmt::format_to(std::back_inserter(title), "{} - seq", _project.display_filename());
	}
	title.push_back('\0');

	SDL_SetWindowTitle(window(), title.data());
}
} // namespace seq::editor

int main(int argc, char **argv) {
	return seq::editor::main_impl(argc, argv);
}
