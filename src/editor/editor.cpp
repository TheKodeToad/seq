#include <algorithm>
#include <bitset>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <mutex>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3_image/SDL_image.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <fmt/base.h>
#include <fmt/format.h>

#include "editor.hpp"
#include "export.hpp"
#include "sdl_util.hpp"
#include "src/core/resources.hpp"
#include "src/misc/misc.hpp"
#include "src/platform/platform.hpp"
#include "ui/theme.hpp"
#include "ui/toolbar.hpp"
#include "ui/ui.hpp"

namespace seq::editor {
constexpr int samples_per_second = 44'100;

static void play_notes_at_playhead(Tab *tab) {
	if (std::size_t(tab->playhead()) >= tab->project().length()) {
		return;
	}

	int beat_rate = tab->project().samples_per_beat(samples_per_second);

	for (ProjectChannel &channel : tab->project().channels()) {
		for (auto note : channel.notes_starting_at(tab->playhead())) {
			if (note.duration == 0) {
				continue;
			}

			channel.state.press_key(note.key, beat_rate * note.duration);
		}
	}
}

void Tab::play() {
	_playing = true;
	play_notes_at_playhead(this);
}

void Tab::pause(bool reset_playhead) {
	_playing = false;
	if (reset_playhead) {
		_playhead = _playhead_start;
		_playhead_sub = 0;
	}

	for (ProjectChannel &channel : _project.channels()) {
		channel.state.release_all();
	}
}

float Tab::playhead_fractional() const {
	float sub = float(_playhead_sub) / float(_project.samples_per_beat(samples_per_second));
	return float(_playhead) + sub;
}

std::string Tab::playhead_time() const {
	int time_millis = _playhead * _project.millis_per_beat();
	time_millis += _playhead_sub * 1000 / samples_per_second;

	int millis = time_millis % 1000;
	time_millis /= 1000;
	int secs = time_millis % 60;
	time_millis /= 60;
	int mins = time_millis;

	return fmt::format("{:02}:{:02}:{:03}", mins, secs, millis);
}

void Tab::seek(int pos) {
	_playhead = pos;
	_playhead = std::max(_playhead, 0);
	_playhead_start = _playhead;
	_playhead_sub = 0;

	if (_playing) {
		for (ProjectChannel &channel : _project.channels()) {
			channel.state.release_all();
		}
		play_notes_at_playhead(this);
	}
}

void Tab::show_ui(ui::Context *ctx, SDL_Rect bounds) {
	SDL_Rect toolbar_bounds{
		bounds.x,
		bounds.y,
		bounds.w,
		ui::button_size_large,
	};

	constexpr int side_pane_width = 236;
	SDL_Rect content_bounds{
		bounds.x,
		bounds.y + toolbar_bounds.h,
		bounds.w,
		bounds.h - toolbar_bounds.h,
	};
	SDL_Rect side_pane_bounds{
		content_bounds.x,
		content_bounds.y,
		side_pane_width,
		content_bounds.h,
	};
	SDL_Rect piano_roll_bounds{
		content_bounds.x + side_pane_width,
		content_bounds.y,
		content_bounds.w - side_pane_width,
		content_bounds.h,
	};

	_toolbar.show(ctx, toolbar_bounds);
	_side_pane.show(ctx, side_pane_bounds);
	_piano_roll.show(ctx, piano_roll_bounds);
}

void Tab::fill_sample_buffer(std::span<SampleInt> samples) {
	for (SampleInt &sample : samples) {
		for (ProjectChannel &channel : _project.channels()) {
			SampleInt next = channel.state.next_sample(samples_per_second, _project.props().tuning, channel.voice());
			if (channel.muted) {
				continue;
			}

			sample = misc::add_saturating(sample, next);
		}

		tick_playhead();
	}

	_toolbar.consume_samples(samples);
}

struct Program::Impl {
	// public interface

	Config &update_config() {
		config_dirty = true;
		last_config_change = SDL_GetTicks();
		return config;
	}

	SDL_Texture *get_invalid_texture() {
		if (invalid_texture != nullptr) {
			return invalid_texture.get();
		}

		invalid_texture.reset(SDL_CreateTexture(renderer.get(), SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STATIC, 1, 1));

		SDL_Rect rect{0, 0, 1, 1};
		std::uint32_t color = 0xFF00FFFF;

		SDL_UpdateTexture(invalid_texture.get(), &rect, &color, sizeof color);
		return invalid_texture.get();
	}

	SDL_Texture *texture(const std::string &name) {
		auto existing = textures.find(name);
		if (existing != textures.end()) {
			auto *ptr = (*existing).second.get();
			if (ptr == nullptr) {
				return get_invalid_texture();
			}
			return ptr;
		}

		auto &entry = textures[name];

		auto content = get_resource(name);
		if (content == std::nullopt) {
			fmt::println("error loading texture from resource '{}': resource not available\n", name);
			return get_invalid_texture();
		}

		SDL_Texture *texture = IMG_LoadTexture_IO(renderer.get(), SDL_IOFromConstMem(content.value()), true);
		if (texture == nullptr) {
			fmt::println("error loading texture from resource '{}': {}", name, SDL_GetError());
			return get_invalid_texture();
		}
		entry.reset(texture);

		SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);

		return texture;
	}

	Tab &active_tab() {
		return tabs[active_tab_index];
	}

	void set_active_tab(std::size_t idx) {
		assert(idx < tabs.size());
		active_tab_index = idx;
	}

	Project &active_project() {
		return active_tab().project();
	}

	void open_project(std::filesystem::path file_path) {
		for (size_t i = 0; i < tabs.size(); ++i) {
			if (tabs[i].project().path() == file_path) {
				active_tab_index = i;
				return;
			}
		}

		auto result = Project::load(std::move(file_path));
		if (!result.has_value()) {
			ui_state.modal_dialog = [error = result.error()](ui::Context *ctx) {
				SDL_Rect outer_bounds = ctx->screen_bounds;
				constexpr int message_width = 400;
				constexpr int message_height = 100;
				SDL_Rect bounds = {(outer_bounds.w - message_width) / 2, (outer_bounds.h - message_height) / 2, message_width, message_height};

				static TextureRef icon_message_box_error{"editor/icon_message_box_error.png"};
				std::size_t button = ui::message_box(
					ctx,
					UNIQUE_SEQ_EDITOR_UI_ID,
					bounds,
					"Loading Failed",
					fmt::format("The selected file could not be loaded properly.\nReason: {}.", sequence_read_error_string(error)),
					{"OK"},
					icon_message_box_error.get(ctx->prg)
				);
				if (button != 0) {
					ctx->state->modal_dialog = nullptr;
				}
			};
			return;
		}

		for (ProjectChannel &channel : result->channels()) {
			channel.ghost_notes = config.channel_ghost_notes_default;
		}

		update_config().add_recent_file(std::string{misc::u8_to_char_string_view(result.value().path().u8string())});

		if (active_tab().project().pristine()) {
			active_tab().project() = std::move(result.value());
		} else {
			active_tab_index = tabs.size();
			tabs.emplace_back().project() = std::move(result.value());
		}
	}

	void trigger_open() {
		static const auto filters = std::to_array<SDL_DialogFileFilter>({
			{"seq Sequence File", "seq"},
			{"All Files", "*"},
		});
		show_file_picker(FilePickerAction::open_project, filters, false, config.last_project_dir);
	}

	void trigger_save() {
		if (active_project().path().empty()) {
			trigger_save_as();
		} else {
			handle_save();
		}
	}

	void trigger_save_as() {
		static const auto filters = std::to_array<SDL_DialogFileFilter>({{"seq Sequence File", "seq"}});
		show_file_picker(FilePickerAction::save_project, filters, true, config.last_project_dir);
	}

	void trigger_export() {
		static const auto filters = std::to_array<SDL_DialogFileFilter>({
			{"WAV Audio", "wav"},
			{"All Files", "*"},
		});
		show_file_picker(FilePickerAction::export_project, filters, true, config.last_export_dir);
	}

	static void report_internal_error(std::string_view message) {
		std::string formatted_msg = fmt::format("An internal error occured:\n{}", message);
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Oh Dear", formatted_msg.c_str(), nullptr);
	}

	static tl::expected<int, std::string> init_exec(int argc, char **argv) {
		bool ok = SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO);
		if (!ok) {
			return tl::unexpected(fmt::format("SDL_Init failed: {}", SDL_GetError()));
		}
		misc::ScopeGuard auto_sdl_quit{SDL_Quit};

		ok = TTF_Init();
		if (!ok) {
			return tl::unexpected(fmt::format("TTF_Init failed: {}", SDL_GetError()));
		}
		misc::ScopeGuard auto_ttf_quit{TTF_Quit};

		Impl program;
		auto init_result = program.init();
		if (!init_result.has_value()) {
			return tl::unexpected(fmt::format("Program::init failed: {}", init_result.error()));
		}

		return program.exec(argc, argv);
	}

	// internals

	static int main(int argc, char **argv) {
		SDL_SetAppMetadata(Program::name, "N/A", Program::id);

#ifndef NDEBUG
		SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
#endif
		SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");

		auto result = init_exec(argc, argv);
		if (!result.has_value()) {
			report_internal_error(result.error());
			fmt::println("{}", result.error());
			return EXIT_FAILURE;
		}

		return result.value();
	}

	tl::expected<void, std::string> init() {
		auto config_base = seq::platform::config_base();
		if (!config_base.has_value()) {
			return tl::unexpected(fmt::format("could not find application data folder"));
		}

		std::filesystem::path app_data_dir = config_base.value() / Program::name;

		config_path = app_data_dir / "config.ini";

		auto config_result = Config::load(config_path);
		if (!config_result.has_value()) {
			return tl::unexpected(fmt::format("failed to load config: {}", config_result.error()));
		}
		config = std::move(config_result.value());

		auto dark_theme_ini = get_resource("editor/theme_dark.ini");
		if (!dark_theme_ini.has_value()) {
			return tl::unexpected(fmt::format("missing dark theme resource"));
		}
		auto dark_theme_result = theme_dark.parse(dark_theme_ini.value());
		if (!dark_theme_result.has_value()) {
			return tl::unexpected(fmt::format("failed to load builtin dark theme: {}", dark_theme_result.error()));
		}

		auto light_theme_ini = get_resource("editor/theme_light.ini");
		if (!light_theme_ini.has_value()) {
			return tl::unexpected(fmt::format("missing light theme resource"));
		}
		theme_light = theme_dark;
		auto light_theme_result = theme_light.parse(light_theme_ini.value());
		if (!light_theme_result.has_value()) {
			return tl::unexpected(fmt::format("failed to load builtin light theme: {}", light_theme_result.error()));
		}

		for (int i = 0; i < SDL_SYSTEM_CURSOR_COUNT; ++i) {
			SDL_Cursor *cursor = SDL_CreateSystemCursor(SDL_SystemCursor(i));
			if (cursor == nullptr) {
				return tl::unexpected(fmt::format("failed to load system cursor {}: {}", i, SDL_GetError()));
			}

			system_cursors[i].reset(cursor);
		}

		SDL_Window *window = nullptr;
		SDL_Renderer *renderer = nullptr;

		SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
		if (config.window_maximized) {
			flags |= SDL_WINDOW_MAXIMIZED;
		}

		bool ok = SDL_CreateWindowAndRenderer(
			"seq",
			config.window_width,
			config.window_height,
			flags,
			&window,
			&renderer
		);
		if (!ok) {
			return tl::unexpected(fmt::format("failed to create window: {}", SDL_GetError()));
		}

		this->window.reset(window);
		this->renderer.reset(renderer);

		SDL_SetRenderVSync(renderer, 1);

		TTF_TextEngine *text_engine = TTF_CreateRendererTextEngine(renderer);
		if (text_engine == nullptr) {
			return tl::unexpected(fmt::format("failed to create text engine: {}", SDL_GetError()));
		}
		this->text_engine.reset(text_engine);

		SDL_AudioSpec spec{
			.format = SDL_AUDIO_S16,
			.channels = 1,
			.freq = samples_per_second,
		};
		SDL_AudioDeviceID audio_device_id = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
		if (audio_device_id == 0) {
			return tl::unexpected(fmt::format("failed to create audio device: {}", SDL_GetError()));
		}

		SDL_AudioStream *audio_stream = SDL_OpenAudioDeviceStream(
			audio_device_id,
			&spec,
			[](void *userdata, SDL_AudioStream * /*stream*/, int additional_amount, int /*total_amount*/) {
				auto *self = static_cast<Impl *>(userdata);
				std::scoped_lock frame_lock{self->frame_mutex};
				self->render_audio(additional_amount / int(sizeof(SampleInt)));
			},
			this
		);
		if (audio_stream == nullptr) {
			return tl::unexpected(fmt::format("failed to create audio stream: {}", SDL_GetError()));
		}
		this->audio_stream.reset(audio_stream);

		SDL_ResumeAudioStreamDevice(audio_stream);

		Tab &initial_tab = tabs.emplace_back();
		for (ProjectChannel &channel : initial_tab.project().channels()) {
			channel.ghost_notes = config.channel_ghost_notes_default;
		}

		update_title();
		return {};
	}

	int exec(int, char **) {
		auto auto_config_save = [this] {
			config_dirty = false;
			if (!config.save(config_path)) {
				report_internal_error("Automatic config save failed");
			}
		};

		while (!tabs.empty()) {
			{
				std::scoped_lock frame_lock{frame_mutex};
				if (config_dirty && SDL_GetTicks() >= last_config_change + 1000) {
					fmt::println("Automatically saving config from timer");
					auto_config_save();
				}

				SDL_Event event;
				while (SDL_PollEvent(&event)) {
					handle_event(event);
				}

				render();
			}

			SDL_RenderPresent(renderer.get());
		}

		if (config_dirty) {
			fmt::println("Automatically saving config from quit");
			auto_config_save();
		}

		return EXIT_SUCCESS;
	}

	void handle_event(SDL_Event event) {
		switch (event.type) {
		case SDL_EVENT_QUIT:
		case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
			for (Tab &tab : tabs) {
				tab.request_close();
			}
			break;
		case SDL_EVENT_WINDOW_MOUSE_LEAVE:
			mouse_pos = SDL_Point{-1, -1};
			mouse_left = true;
			break;
		case SDL_EVENT_KEY_DOWN:
			held_keys[event.key.scancode] = true;
			break;
		case SDL_EVENT_KEY_UP:
			held_keys[event.key.scancode] = false;
			break;
		case SDL_EVENT_MOUSE_BUTTON_DOWN:
			held_buttons |= SDL_BUTTON_MASK(event.button.button);
			break;
		case SDL_EVENT_MOUSE_BUTTON_UP:
			held_buttons &= ~SDL_BUTTON_MASK(event.button.button);
			break;
		case SDL_EVENT_MOUSE_MOTION: {
			float divisor = SDL_GetWindowDisplayScale(window.get()) / SDL_GetWindowPixelDensity(window.get());
			float x = event.motion.x / divisor;
			float y = event.motion.y / divisor;
			mouse_pos = SDL_Point{int(x), int(y)};
			break;
		}
		case SDL_EVENT_MOUSE_WHEEL:
			mouse_wheel_motion.x += int(event.wheel.x);
			mouse_wheel_motion.y += int(event.wheel.y);
			break;
		case SDL_EVENT_DROP_FILE: {
			std::string_view data_view = event.drop.data;
			std::filesystem::path path{misc::char_to_u8_string_view(data_view)};

			open_project(std::move(path));
			break;
		}
		default:
			break;
		}
	}

	static void unsaved_modal(ui::Context *ctx) {
		if (!ctx->prg->active_project().has_unsaved_changes()) {
			ctx->prg->active_tab().request_close();
			return;
		}

		SDL_Rect outer_bounds = ctx->screen_bounds;
		constexpr int message_width = 400;
		constexpr int message_height = 100;
		SDL_Rect bounds = {(outer_bounds.w - message_width) / 2, (outer_bounds.h - message_height) / 2, message_width, message_height};

		static TextureRef icon_message_box_error{"editor/icon_message_box_warning.png"};
		std::size_t selected = ui::message_box(
			ctx,
			UNIQUE_SEQ_EDITOR_UI_ID,
			bounds,
			"Unsaved Changes",
			"You are closing a tab with unsaved changes.\nWould you like to save them before closing?",
			{"Cancel", "Don't Save", "Save"},
			icon_message_box_error.get(ctx->prg)
		);
		switch (selected) {
		default:
			assert(selected == 0);
			break;
		case 1:
			for (Tab &tab : ctx->prg->tabs()) {
				tab.cancel_close();
			}
			ctx->state->modal_dialog = nullptr;
			break;
		case 2:
			ctx->prg->active_tab().project() = Project{};
			ctx->state->modal_dialog = nullptr;
			break;
		case 3:
			ctx->prg->trigger_save();
			ctx->state->modal_dialog = nullptr;
			break;
		}
	}

	const ui::Theme &current_theme() const {
		switch (config.theme_type) {
		case Config::ThemeType::dark:
			return theme_dark;
		case Config::ThemeType::light:
			return theme_light;
		case Config::ThemeType::device:
			if (SDL_GetSystemTheme() == SDL_SYSTEM_THEME_LIGHT) {
				return theme_light;
			} else {
				return theme_dark;
			}
		}

		assert(false && "config.theme_type is not valid");
	}

	void render() {
		for (auto tab = tabs.begin(); tab != tabs.end();) {
			if (!tab->close_requested()) {
				++tab;
				continue;
			}

			std::size_t tab_idx = std::distance(tabs.begin(), tab);

			if (tab->project().has_unsaved_changes()) {
				if (ui_state.modal_dialog == nullptr) {
					active_tab_index = tab_idx;
					ui_state.modal_dialog = unsaved_modal;
				}
				++tab;
				continue;
			}

			if (active_tab_index >= tab_idx) {
				if (active_tab_index > 0) {
					--active_tab_index;
				} else {
					// HACK: force title update
					title_memo.active_tab = std::numeric_limits<std::size_t>::max();
				}
			}
			tab = tabs.erase(tab);
		}

		if (queued_new_tabs > 0) {
			while (queued_new_tabs > 0) {
				Tab &tab = tabs.emplace_back();
				for (ProjectChannel &channel : tab.project().channels()) {
					channel.ghost_notes = config.channel_ghost_notes_default;
				}
				--queued_new_tabs;
			}
			active_tab_index = tabs.size() - 1;
		}

		if (tabs.empty()) {
			return;
		}

		std::uint64_t pre_frame_ns = SDL_GetTicksNS();
		double delta_time = 0;
		if (last_timestamp != 0) {
			delta_time = double(pre_frame_ns - last_timestamp) / 1'000'000'000.0;
		}
		last_timestamp = pre_frame_ns;

		handle_file_picker();

		SDL_Point mouse_pos = this->mouse_pos;
		if (mouse_left) {
			// HACK: keep previous position for a frame to avoid weird behaviour if the mouse leave event happens at the time as mouse release
			mouse_pos = last_mouse_pos;
			mouse_left = false;
		}

		float scale = SDL_GetWindowDisplayScale(window.get());

		auto ui_font_normal = ui_font(int(11 * scale));
		if (!ui_font_normal.has_value()) {
			throw std::runtime_error(fmt::format("failed to load UI font at normal size: {}", ui_font_normal.error()));
		}

		auto ui_font_large = ui_font(int(14 * scale));
		if (!ui_font_normal.has_value()) {
			throw std::runtime_error(fmt::format("failed to load UI font at normal size: {}", ui_font_normal.error()));
		}

		int screen_w = 0, screen_h = 0;
		SDL_GetCurrentRenderOutputSize(renderer.get(), &screen_w, &screen_h);
		SDL_SystemCursor chosen_cursor = SDL_SYSTEM_CURSOR_DEFAULT;

		Program prg{this};
		ui::Context ctx{
			.state = &ui_state,
			.prg = &prg,
			.draw_buf = &ui_draw_buf,
			.delta_time = delta_time,
			.held_buttons = held_buttons,
			.pressed_buttons = held_buttons & ~last_held_buttons,
			.held_keys = held_keys,
			.pressed_keys = held_keys & ~last_held_keys,
			.modifier_keys = SDL_GetModState(),
			.mouse_pos = mouse_pos,
			.mouse_motion = SDL_Point{mouse_pos.x - last_mouse_pos.x, mouse_pos.y - last_mouse_pos.y},
			.mouse_wheel_motion = mouse_wheel_motion,
			.scale = scale,
			.screen_bounds = SDL_Rect{0, 0, int(float(screen_w) / scale), int(float(screen_h) / scale)},
			.theme = &current_theme(),
			.ui_font_normal = ui_font_normal.value(),
			.ui_font_large = ui_font_large.value(),
			.cursor_out = &chosen_cursor,
		};

		if (file_picker_result != nullptr) {
			ctx.block_input();
		}

		handle_shortcuts(&ctx);

		show_ui(&ctx);

		SDL_SetRenderDrawColor(renderer.get(), 0, 0, 0, 255);
		SDL_RenderClear(renderer.get());
		ui_draw_buf.present(renderer.get(), scale);

		if ((SDL_GetWindowFlags(window.get()) & SDL_WINDOW_MOUSE_FOCUS) != 0) {
			SDL_SetCursor(system_cursors[chosen_cursor].get());
		}

		SDL_SetRenderDrawColor(renderer.get(), 255, 255, 255, 255);

		TitleMemo title_memo{
			.was_unsaved = active_project().has_unsaved_changes(),
			.active_tab = active_tab_index,
		};
		if (this->title_memo != title_memo) {
			this->title_memo = title_memo;
			update_title();
		}

		for (std::size_t i = 0; i < 9; ++i) {
			auto key = SDL_Scancode(SDL_SCANCODE_1 + i);
			if (ctx.key_pressed(key) && i < active_project().channels().size()) {
				active_project().set_active_channel(i);
			}
		}

		last_held_keys = held_keys;
		last_held_buttons = held_buttons;
		last_mouse_pos = mouse_pos;
		if (mouse_left) {
			mouse_left = false;
			mouse_pos = {-1, -1};
		}
		mouse_wheel_motion = {0, 0};

		std::uint64_t post_frame_ms = SDL_GetTicks();

		if (last_fps_sample == 0) {
			last_fps_sample = post_frame_ms;
		}

		++fps_counter;
		if (SDL_GetTicks() - last_fps_sample >= 1000) {
			last_fps_sample = post_frame_ms;
			fps = fps_counter;
			fps_counter = 0;
		}
	}

	void render_audio(int count) {
		static std::uint64_t last_sample = 0;
		last_sample = SDL_GetTicks();

		static constexpr int buffer_size = 8192;
		int remaining = count;
		while (remaining > 0) {
			int sample_count = std::min(remaining, buffer_size);
			std::array<SampleInt, buffer_size> samples{};

			for (Tab &tab : tabs) {
				std::array<SampleInt, buffer_size> tab_samples{};
				tab.fill_sample_buffer({tab_samples.begin(), std::size_t(sample_count)});

				for (int i = 0; i < sample_count; ++i) {
					samples[i] = misc::add_saturating(samples[i], tab_samples[i]);
				}
			}

			for (int i = 0; i < sample_count; ++i) {
				SampleInt preview_next = preview_channel.next_sample(samples_per_second, active_project().props().tuning, active_project().active_channel().voice());
				samples[i] = misc::add_saturating(samples[i], preview_next);
			}

			SDL_PutAudioStreamData(audio_stream.get(), samples.data(), int(sample_count * sizeof(SampleInt)));

			remaining -= sample_count;
		}
	}

	void update_title() {
		fmt::memory_buffer title;
		if (active_project().has_unsaved_changes()) {
			fmt::format_to(std::back_inserter(title), "{} * - seq", active_project().display_filename());
		} else {
			fmt::format_to(std::back_inserter(title), "{} - seq", active_project().display_filename());
		}
		title.push_back('\0');

		SDL_SetWindowTitle(window.get(), title.data());
	}

	void save_state() {
		bool maximized = (SDL_GetWindowFlags(window.get()) & SDL_WINDOW_MAXIMIZED) != 0;
		if (maximized) {
			if (!config.window_maximized) {
				config.window_maximized = true;
			}
		} else {
			int w{}, h{};
			SDL_GetWindowSize(window.get(), &w, &h);

			if (
				config.window_maximized
				|| config.window_width != w
				|| config.window_height != h
			) {
				auto &conf = update_config();
				conf.window_maximized = false;
				conf.window_width = w;
				conf.window_height = h;
			}
		}
	}

	tl::expected<TTF_Font *, std::string> ui_font(int size) {
		if (size == 0) {
			return tl::unexpected(std::string{"invalid size: 0"});
		}

		if (ui_font_by_size.size() < std::size_t(size)) {
			ui_font_by_size.resize(size);
		}

		auto &entry = ui_font_by_size[std::size_t(size) - 1];
		if (entry != nullptr) {
			return entry;
		}

		auto font_content = get_resource("editor/font_ui.ttf");
		if (!font_content.has_value()) {
			return tl::unexpected(fmt::format("cannot find ui font resource"));
		}

		TTF_Font *font = TTF_OpenFontIO(SDL_IOFromConstMem(font_content.value()), true, float(size));
		if (font == nullptr) {
			return tl::unexpected(std::string{SDL_GetError()});
		}

		entry = font;
		return font;
	}

	void show_ui(ui::Context *ctx) {
		ui_state.tooltip_shown = false;
		ui_state.hovered = ui::ID::null;

		ui::show_modals(ctx);

		bool show_tab_strip = tabs.size() >= 2;
		int target_tab_offset = show_tab_strip ? ui::button_size_large : 0;
		ui_tab_offset = ui::step_anim(ui_tab_offset, target_tab_offset, ctx->delta_time);

		if (int(ui_tab_offset) > 0) {
			SDL_Rect tab_strip_bounds{
				0,
				-ui::button_size_large + int(std::round(ui_tab_offset)),
				ctx->screen_bounds.w,
				ui::button_size_large,
			};
			tab_strip.show(ctx, tab_strip_bounds);
		}

		SDL_Rect tab_bounds{
			0,
			int(std::round(ui_tab_offset)),
			ctx->screen_bounds.w,
			ctx->screen_bounds.h - int(std::round(ui_tab_offset)),
		};
		active_tab().show_ui(ctx, tab_bounds);

		if ((held_buttons & SDL_BUTTON_LEFT) == 0) {
			ui_state.active = ui::ID::null;
		}

		// FIXME: should probably be handled by UI abstraction
		if (!ui_state.tooltip_shown) {
			ui_state.tooltip_duration = 0;
		}
	}

	void handle_shortcuts(ui::Context *ctx) {
		if (ctx->key_pressed(SDL_SCANCODE_SPACE)) {
			if (active_tab().playing()) {
				active_tab().pause(config.reset_playhead_on_pause);
			} else {
				active_tab().play();
			}
		}

		if (ctx->modifier_keys != 0) {
			if (ctx->key_combo_pressed(ui::shortcut_undo)) {
				if (active_project().can_undo()) {
					active_project().undo();
				}
			} else if (ctx->key_combo_pressed(ui::shortcut_redo)) {
				if (active_project().can_redo()) {
					active_project().redo();
				}
			} else if (ctx->key_combo_pressed(ui::shortcut_save)) {
				trigger_save();
			} else if (ctx->key_combo_pressed(ui::shortcut_save_as)) {
				trigger_save_as();
			} else if (ctx->key_combo_pressed(ui::shortcut_open)) {
				trigger_open();
			}
		}
	}

	void handle_save() {
		auto result = active_project().save();
		update_title();

		if (!result.has_value()) {
			// FIXME: this should be a dialog box instead of just printing to the console
			fmt::println(stderr, "failed to save - err code: {}", int(result.error()));
			return;
		}
	}

	enum class FilePickerAction {
		open_project,
		save_project,
		export_project,
	};

	void show_file_picker(FilePickerAction action, std::span<const SDL_DialogFileFilter> filters, bool save, std::string initial_path) {
		if (file_picker_result != nullptr) {
			return;
		}

		file_picker_result = std::make_shared<FilePickerResult>(action);

		auto callback = [result = file_picker_result](std::string_view file_path_str) {
			std::scoped_lock result_lock{result->mutex};

			auto file_path_u8 = misc::char_to_u8_string_view(file_path_str);
			std::filesystem::path file_path{file_path_u8};
			if (file_path.empty()) {
				result->cancelled = true;
				return;
			}

			result->path = file_path;
		};

		if (
			!initial_path.empty()
			&& !initial_path.ends_with(seq::platform::path_separator)
			&& !initial_path.ends_with('/')
		) {
			// NOTE: just to ensure no weird behaviour (sometimes without the slash the parent directory is selected)
			initial_path += seq::platform::path_separator;
		}

		if (save) {
			SDL_ShowSaveFileDialog(
				[next = std::move(callback)](const char *file, int) {
					if (file == nullptr) {
						next(std::string_view{});
					} else {
						next(file);
					}
				},
				window.get(),
				filters,
				!initial_path.empty() ? initial_path.c_str() : nullptr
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
				window.get(),
				filters,
				!initial_path.empty() ? initial_path.c_str() : nullptr
			);
		}
	}

	void handle_file_picker() {
		if (file_picker_result == nullptr) {
			return;
		}

		if (file_picker_result->cancelled) {
			file_picker_result.reset();
			return;
		}

		if (!file_picker_result->path.has_value()) {
			return;
		}

		auto result = std::move(file_picker_result);
		auto &path = result->path.value();

		std::string dir{misc::u8_to_char_string_view(path.parent_path().u8string())};
		dir += seq::platform::path_separator;

		switch (result->action) {
		case FilePickerAction::open_project:
			if (config.last_project_dir != dir) {
				update_config().last_project_dir = dir;
			}

			open_project(std::move(path));
			break;
		case FilePickerAction::save_project: {
			if (path.extension() != u8".seq") {
				path += u8".seq";
			}

			auto &conf = update_config();
			conf.add_recent_file(std::string{misc::u8_to_char_string_view(path.u8string())});
			conf.last_project_dir = dir;

			active_project().set_path(std::move(path));
			handle_save();
			break;
		}
		case FilePickerAction::export_project:
			if (config.last_export_dir != dir) {
				update_config().last_export_dir = dir;
			}

			std::ofstream out{std::move(path), std::ios::binary};

			if (!export_wav(out, active_project(), samples_per_second)) {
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

	/// frame_mutex is held when an audio or visual frame is being processed, in order to prevent them happening at the same time (since they share data).
	std::mutex frame_mutex;

	std::vector<Tab> tabs;
	int queued_new_tabs = 0;
	std::size_t active_tab_index = 0;

	Config config;
	std::filesystem::path config_path;
	bool config_dirty = false;
	std::uint64_t last_config_change = 0;

	ui::Theme theme_dark;
	ui::Theme theme_light;
	std::array<UniqueSDLPtr<SDL_Cursor>, SDL_SYSTEM_CURSOR_COUNT> system_cursors;
	std::vector<TTF_Font *> ui_font_by_size;
	UniqueSDLPtr<SDL_Texture> invalid_texture;
	std::unordered_map<std::string, UniqueSDLPtr<SDL_Texture>> textures;
	int textures_key = 0;

	UniqueSDLPtr<SDL_Window> window;
	UniqueSDLPtr<SDL_Renderer> renderer;
	UniqueSDLPtr<TTF_TextEngine> text_engine;
	UniqueSDLPtr<SDL_AudioStream> audio_stream;

	std::uint64_t last_timestamp = 0;
	int fps = 0;
	int fps_counter = 0;
	std::uint64_t last_fps_sample = 0;

	std::bitset<SDL_SCANCODE_COUNT> held_keys;
	std::bitset<SDL_SCANCODE_COUNT> last_held_keys;
	SDL_MouseButtonFlags held_buttons = 0;
	SDL_MouseButtonFlags last_held_buttons = 0;
	SDL_Point mouse_pos{-1, -1};
	bool mouse_left = false;
	SDL_Point last_mouse_pos{};
	SDL_Point mouse_wheel_motion{};

	ui::State ui_state;
	ui::DrawCommandBuffer ui_draw_buf;
	ui::TabStrip tab_strip;
	double ui_tab_offset = 0;

	struct TitleMemo {
		bool was_unsaved = false;
		std::size_t active_tab = 0;

		bool operator==(const TitleMemo &other) const = default;
	} title_memo;
	struct FilePickerResult {
		FilePickerAction action;
		std::mutex mutex;
		bool cancelled = false;
		std::optional<std::filesystem::path> path;
	};
	std::shared_ptr<FilePickerResult> file_picker_result;

	ChannelState preview_channel;

	Clipboard clipboard;
};

const Config &Program::config() const {
	return _impl->config;
}

Config &Program::update_config() {
	return _impl->update_config();
}

SDL_Window *Program::window() const {
	return _impl->window.get();
}

SDL_Renderer *Program::renderer() const {
	return _impl->renderer.get();
}

TTF_TextEngine *Program::text_engine() const {
	return _impl->text_engine.get();
}

SDL_Texture *Program::TextureRef::get(Program *prg) {
	int current_key = prg->_impl->textures_key;
	if (_key != current_key || _cached == nullptr) {
		_cached = prg->texture(_name);
		_key = current_key;
	}
	return _cached;
}

SDL_Texture *Program::texture(const std::string &name) const {
	return _impl->texture(name);
}

int Program::fps() const {
	return _impl->fps;
}

Tab &Program::active_tab() {
	return _impl->active_tab();
}

const Tab &Program::active_tab() const {
	return _impl->active_tab();
}

std::size_t Program::active_tab_index() const {
	return _impl->active_tab_index;
}

void Program::set_active_tab(std::size_t idx) {
	_impl->set_active_tab(idx);
}

Project &Program::active_project() {
	return _impl->active_project();
}

const Project &Program::active_project() const {
	return _impl->active_project();
}

ChannelState &Program::preview_channel() {
	return _impl->preview_channel;
}

const ChannelState &Program::preview_channel() const {
	return _impl->preview_channel;
}

void Program::new_tab() {
	++_impl->queued_new_tabs;
}

std::span<Tab> Program::tabs() {
	return _impl->tabs;
}

std::span<const Tab> Program::tabs() const {
	return _impl->tabs;
}

void Program::open_project(std::filesystem::path file_path) {
	_impl->open_project(std::move(file_path));
}

void Program::trigger_open() {
	_impl->trigger_open();
}

void Program::trigger_save() {
	_impl->trigger_save();
}

void Program::trigger_save_as() {
	_impl->trigger_save_as();
}

void Program::trigger_export() {
	_impl->trigger_export();
}

const Clipboard &Program::clipboard() {
	return _impl->clipboard;
}

void Program::copy(Clipboard val) {
	_impl->clipboard = std::move(val);
}

void Tab::tick_playhead() {
	if (!playing()) {
		return;
	}
	if (_playhead >= int(project().length())) {
		_playhead = 0;
		_playhead_sub = 0;
		for (ProjectChannel &channel : _project.channels()) {
			channel.state.release_all();
		}
		play_notes_at_playhead(this);
		return;
	}

	++_playhead_sub;

	int beat_rate = _project.samples_per_beat(samples_per_second);
	if (_playhead_sub >= beat_rate) {
		++_playhead;
		_playhead_sub = 0;

		play_notes_at_playhead(this);
	}
}
} // namespace seq::editor

int main(int argc, char **argv) {
	return seq::editor::Program::Impl::main(argc, argv);
}
