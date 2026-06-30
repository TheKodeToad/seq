#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <fmt/base.h>
#include <fmt/format.h>

#include "editor.hpp"
#include "resources.hpp"
#include "src/editor/toolbar.hpp"

#define EDITOR_SAMPLES_PER_SECOND 44'100
#define EDITOR_BUFFER_SIZE        (EDITOR_SAMPLES_PER_SECOND / 10)

static bool editor_instance_init(EditorInstance *inst) {
	SDL_Window *window = SDL_CreateWindow("seq", 800, 600, SDL_WINDOW_RESIZABLE);
	if (window == nullptr) {
		fprintf(stderr, "failed to create window: %s\n", SDL_GetError());
		return false;
	}
	inst->window = window;

	SDL_Renderer *renderer = SDL_CreateRenderer(window, nullptr);
	if (renderer == nullptr) {
		fprintf(stderr, "failed to create renderer: %s\n", SDL_GetError());
		return false;
	}
	inst->renderer = renderer;

	SDL_SetRenderVSync(renderer, 1);

	TTF_TextEngine *text_engine = TTF_CreateRendererTextEngine(renderer);
	if (text_engine == nullptr) {
		fprintf(stderr, "failed to create text engine: %s\n", SDL_GetError());
		return false;
	}
	inst->text_engine = text_engine;

	SDL_AudioSpec spec = {
		.format = SDL_AUDIO_S16,
		.channels = 1,
		.freq = EDITOR_SAMPLES_PER_SECOND,
	};
	SDL_AudioDeviceID audio_device_id = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
	if (audio_device_id == 0) {
		fprintf(stderr, "failed to create audio device: %s\n", SDL_GetError());
		return false;
	}

	SDL_AudioStream *audio_stream = SDL_OpenAudioDeviceStream(audio_device_id, &spec, NULL, NULL);
	if (audio_stream == nullptr) {
		fprintf(stderr, "failed to create audio stream: %s\n", SDL_GetError());
		return false;
	}
	inst->audio_stream = audio_stream;

	SDL_ResumeAudioStreamDevice(audio_stream);

	inst->project = project_init();
	inst->piano_roll = piano_roll_init();

	return true;
}

static void editor_instance_deinit(const EditorInstance *inst) {
	SDL_DestroyWindow(inst->window);
	SDL_DestroyRenderer(inst->renderer);
	TTF_DestroyRendererTextEngine(inst->text_engine);
	SDL_DestroyAudioStream(inst->audio_stream);
	
	project_deinit(&inst->project);
	piano_roll_deinit(&inst->piano_roll);
}

bool editor_program_spawn_instance(EditorProgram *prg) {
	if (prg->instance_count >= COUNT_OF(prg->instances)) {
		fprintf(stderr, "cannot spawn instance: no more instance slots\n");
		return false;
	}

	EditorInstance *inst = &prg->instances[prg->instance_count];

	bool ok = editor_instance_init(inst);
	if (!ok) {
		fprintf(stderr, "editor_instance_init failed\n");
		return false;
	}

	++prg->instance_count;
	return true;
}

static bool editor_program_init(EditorProgram *prg) {
	*prg = EditorProgram{};
	prg->colors = ColorScheme{
		.bg = {30, 30, 30, 255},
		.bg_hover = {60, 60, 60, 255},
		.fg = {255, 255, 255, 255},
		.fg_faded = {150, 150, 150, 255},
		.playhead = {80, 255, 80, 255},
		.piano_key = {255, 255, 255, 255},
		.piano_key_hover = {230, 230, 230, 255},
		.piano_key_sharp = {0, 0, 0, 255},
		.piano_key_sharp_hover = {50, 50, 50, 255},
		.piano_roll_bg = {50, 50, 50, 255},
		.piano_roll_grid = {0, 0, 0, 255},
	};

	for (size_t i = 0; i < editor_resources_count; ++i) {
		const Resource res = editor_resources[i];
		if (STRING_EQUAL_LITERAL(res.name, "ui.ttf")) {
			TTF_Font *ui_font = TTF_OpenFontIO(SDL_IOFromConstMem(res.data.chars, res.data.len), true, 11);
			if (ui_font == nullptr) {
				fprintf(stderr, "failed to load UI font: %s\n", SDL_GetError());
				return false;
			}
			prg->ui_font = ui_font;
			break;
		}
	}

	if (prg->ui_font == nullptr) {
		fprintf(stderr, "ui font not found");
		return false;
	}

	bool ok = editor_program_spawn_instance(prg);
	if (!ok) {
		fprintf(stderr, "editor_program_spawn_instance failed\n");
		return false;
	}

	return true;
}

static void editor_instance_handle_event(EditorInstance *inst, SDL_Event event) {
	switch (event.type) {
	case SDL_EVENT_QUIT:
	case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
		inst->close_requested = true;
		break;
	case SDL_EVENT_KEY_DOWN:
		inst->keyboard[event.key.scancode] = true;
		break;
	case SDL_EVENT_KEY_UP:
		inst->keyboard[event.key.scancode] = false;
		break;
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
		inst->held_mouse_buttons |= SDL_BUTTON_MASK(event.button.button);
		inst->pressed_mouse_buttons |= SDL_BUTTON_MASK(event.button.button);
		break;
	case SDL_EVENT_MOUSE_BUTTON_UP:
		inst->held_mouse_buttons &= ~SDL_BUTTON_MASK(event.button.button);
		break;
	case SDL_EVENT_MOUSE_MOTION:
		inst->mouse_moved.x += event.motion.xrel;
		inst->mouse_moved.y += event.motion.yrel;
		inst->mouse_pos = SDL_FPoint{event.motion.x, event.motion.y};
		break;
	case SDL_EVENT_MOUSE_WHEEL:
		inst->mouse_wheel.x += event.wheel.x;
		inst->mouse_wheel.y += event.wheel.y;
		break;
	default:
		break;
	}
}

static EditorInstance *editor_program_find_instance(EditorProgram *prg, uint64_t id) {
	for (size_t i = 0; i < prg->instance_count; ++i) {
		EditorInstance *inst = &prg->instances[i];
		if (SDL_GetWindowID(inst->window) == id) {
			return inst;
		}
	}

	return NULL;
}

static void editor_instance_play_notes(EditorInstance *inst) {
	int beat_rate = project_samples_per_beat(&inst->project, EDITOR_SAMPLES_PER_SECOND);

	for (size_t i = 0; i < inst->project.channels.count; ++i) {
		ProjectChannel *channel = &inst->project.channels.items[i];

		if ((size_t)inst->playhead >= channel->grid.count) {
			continue;
		}

		ProjectChannelColumn *notes = &channel->grid.items[inst->playhead];

		for (size_t j = 0; j < COUNT_OF(*notes); ++j) {
			SequenceNote *note = &(*notes)[j];
			if (note->duration == 0) {
				continue;
			}

			channel->state.key_states[note->key] = KeyState{
				.pressed_at = channel->state.sample_counter,
				.duration = beat_rate * note->duration,
				.volume = 0.1,
			};
		}
	}
}

static void editor_instance_tick_playhead(EditorInstance *inst) {
	if (!inst->playing) {
		return;
	}
	++inst->playhead_sub;

	int beat_rate = project_samples_per_beat(&inst->project, EDITOR_SAMPLES_PER_SECOND);
	if (inst->playhead_sub > beat_rate) {
		++inst->playhead;
		inst->playhead_sub = 0;

		editor_instance_play_notes(inst);
	}
}

static void editor_instance_update_sound(EditorInstance *inst) {
	int queued = SDL_GetAudioStreamQueued(inst->audio_stream);
	if (queued < EDITOR_BUFFER_SIZE) {
		int needed = EDITOR_BUFFER_SIZE - queued;
		static int16_t samples[EDITOR_BUFFER_SIZE];

		memset(samples, 0, sizeof samples);

		for (int i = 0; i < needed; ++i) {
			for (size_t j = 0; j < inst->project.channels.count; ++j) {
				ProjectChannel *channel = &inst->project.channels.items[j];
				SampleInt sample = channel_next_sample(&channel->state, EDITOR_SAMPLES_PER_SECOND, &channel->voice);
				samples[i] = add_saturating(samples[i], sample);
			}
			editor_instance_tick_playhead(inst);
		}

		SDL_PutAudioStreamData(inst->audio_stream, samples, needed * sizeof *samples);
	}
}

static bool editor_instance_render(EditorInstance *inst, EditorProgram *prg) {
	if (inst->close_requested) {
		return false;
	}

	uint64_t pre_frame_ns = SDL_GetTicksNS();
	if (inst->last_timestamp != 0) {
		inst->delta_time = (double)(pre_frame_ns - inst->last_timestamp) / 1'000'000'000.0;
	}
	inst->last_timestamp = pre_frame_ns;

	editor_instance_update_sound(inst);

	SDL_SetRenderDrawColor(inst->renderer, 0, 0, 0, 255);
	SDL_RenderClear(inst->renderer);

	int screen_w = 0, screen_h = 0;
	SDL_GetCurrentRenderOutputSize(inst->renderer, &screen_w, &screen_h);

	static const int toolbar_height = 32;

	toolbar(prg, inst, SDL_FRect{0, 0, (float)screen_w, toolbar_height});
	piano_roll_render(
		&inst->piano_roll,
		prg,
		inst,
		SDL_FRect{
			0,
			toolbar_height,
			(float)screen_w,
			(float)(screen_h - toolbar_height),
		}
	);

	SDL_RenderPresent(inst->renderer);

	if (project_has_unsaved_changes(&inst->project)) {
		SDL_SetWindowTitle(inst->window, "seq - Untitled *");
	} else {
		SDL_SetWindowTitle(inst->window, "seq - Untitled");
	}

	inst->pressed_mouse_buttons = 0;
	inst->mouse_wheel = SDL_FPoint{0, 0};
	inst->mouse_moved = SDL_FPoint{0, 0};

	uint32_t post_frame_ms = SDL_GetTicks();

	if (inst->last_fps_sample == 0) {
		inst->last_fps_sample = post_frame_ms;
	}

	++inst->fps_counter;
	if (SDL_GetTicks() - inst->last_fps_sample >= 1000) {
		inst->last_fps_sample = post_frame_ms;
		inst->fps = inst->fps_counter;
		inst->fps_counter = 0;
	}

	return true;
}

static int editor_program_exec(EditorProgram *prg, int argc, const char **argv) {
	while (prg->instance_count != 0) {
		SDL_Event event;
		while (SDL_PollEvent(&event)) {
			switch (event.type) {
			// global
			case SDL_EVENT_QUIT:
				for (size_t i = 0; i < prg->instance_count; ++i) {
					editor_instance_handle_event(&prg->instances[i], event);
				}
				break;
			// per-window
			case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
			case SDL_EVENT_MOUSE_MOTION:
			case SDL_EVENT_MOUSE_WHEEL:
			case SDL_EVENT_MOUSE_BUTTON_UP:
			case SDL_EVENT_MOUSE_BUTTON_DOWN:
			case SDL_EVENT_KEY_DOWN:
			case SDL_EVENT_KEY_UP: {
				EditorInstance *inst = editor_program_find_instance(prg, event.window.windowID);
				if (inst != NULL) {
					editor_instance_handle_event(inst, event);
				}
				break;
			}
			default:
				break;
			}
		}

		for (size_t i = 0; i < prg->instance_count; ++i) {
			EditorInstance *inst = &prg->instances[i];
			bool keep = editor_instance_render(inst, prg);
			if (!keep) {
				// swap and pop removal
				editor_instance_deinit(inst);
				*inst = prg->instances[prg->instance_count - 1];
				--prg->instance_count;
			}
		}
	}

	return EXIT_SUCCESS;
}

int main(int argc, const char **argv) {
	SDL_SetAppMetadata("seq", "N/A", "io.toadlabs.seq");

#ifndef NDEBUG
	SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
#endif
	SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");

	bool ok = SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO);
	if (!ok) {
		fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
		return EXIT_FAILURE;
	}

	ok = TTF_Init();
	if (!ok) {
		fprintf(stderr, "TTF_Init failed: %s\n", SDL_GetError());
		return EXIT_FAILURE;
	}

	EditorProgram prg;

	ok = editor_program_init(&prg);
	if (!ok) {
		fprintf(stderr, "editor_program_init failed\n");
		return EXIT_FAILURE;
	}

	return editor_program_exec(&prg, argc, argv);
}

static SDL_Texture *create_invalid_texture(SDL_Renderer *renderer) {
	SDL_Texture *result = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STATIC, 1, 1);
	if (result == NULL) {
		return NULL;
	}

	SDL_Rect rect{0, 0, result->w, result->h};
	uint32_t color = 0xFF00FFFF;

	bool ok = SDL_UpdateTexture(result, &rect, &color, sizeof color);
	if (!ok) {
		return NULL;
	}

	return result;
}

bool editor_instance_mouse_button_down(EditorInstance *inst, int button) {
	return (inst->held_mouse_buttons & SDL_BUTTON_MASK(button)) != 0;
}

bool editor_instance_mouse_button_pressed(EditorInstance *inst, int button) {
	return (inst->pressed_mouse_buttons & SDL_BUTTON_MASK(button)) != 0;
}

SDL_Texture *editor_instance_texture(EditorInstance *inst, String name) {
	return create_invalid_texture(inst->renderer);
}

void editor_instance_play(EditorInstance *inst) {
	inst->playing = true;
	editor_instance_play_notes(inst);
}

void editor_instance_pause(EditorInstance *inst) {
	inst->playing = false;
	inst->playhead = inst->playhead_start;
	inst->playhead_sub = 0;

	for (size_t i = 0; i < inst->project.channels.count; ++i) {
		channel_release_all(&inst->project.channels.items[i].state);
	}
}

float editor_instance_playhead_fractional(EditorInstance *inst) {
	float sub = (float)inst->playhead_sub / (float)project_samples_per_beat(&inst->project, EDITOR_SAMPLES_PER_SECOND);
	return (float)inst->playhead + sub;
}

void editor_instance_seek(EditorInstance *inst, int pos) {
	inst->playhead = pos;
	inst->playhead_sub = 0;

	if (inst->playing) {
		for (size_t i = 0; i < inst->project.channels.count; ++i) {
			channel_release_all(&inst->project.channels.items[i].state);
		}
		editor_instance_play_notes(inst);
	} else {
		inst->playhead_start = pos;
	}
}

static void editor_instance_handle_open_dialog(void *userdata, const char *const *filelist, int) {
	const char *file_path = filelist[0];
	if (file_path == nullptr) {
		return;
	}

	EditorInstance *inst = (EditorInstance *)userdata;
	FILE *file = fopen(file_path, "rb");
	if (file == nullptr) {
		return;
	}

	SequenceReadError result = project_load(&inst->project, file);

	if (fclose(file) != 0) {
		fprintf(stderr, "failed to close file after loading\n");
		return;
	}

	if (result != SEQUENCE_READ_OK) {
		fprintf(stderr, "failed to load - err code: %d\n", (int)result);
		return;
	}
}

void editor_instance_show_open(EditorInstance *inst) {
	SDL_ShowOpenFileDialog(
		editor_instance_handle_open_dialog, // callback
		inst,                               // userdata
		inst->window,                       // window
		NULL,                               // filters
		0,                                  // nfilters
		NULL,                               // default_location
		false                               // allow_many
	);
}

static void editor_instance_handle_save_dialog(void *userdata, const char *const *filelist, int) {
	const char *file_path = filelist[0];
	if (file_path == nullptr) {
		return;
	}

	EditorInstance *inst = (EditorInstance *)userdata;
	FILE *file = fopen(file_path, "wb");
	if (file == nullptr) {
		return;
	}

	auto result = project_save(&inst->project, file);

	if (fclose(file) != 0) {
		fprintf(stderr, "failed to close file after saving\n");
		return;
	}

	if (result != SEQUENCE_WRITE_OK) {
		fprintf(stderr, "failed to save - err code: %d\n", (int)result);
		return;
	}
}

void editor_instance_show_save(EditorInstance *inst) {
	SDL_ShowSaveFileDialog(
		editor_instance_handle_save_dialog, // callback
		inst,                               // userdata
		inst->window,                       // window
		NULL,                               // filters
		0,                                  // nfilters
		NULL                                // default_location
	);
}
