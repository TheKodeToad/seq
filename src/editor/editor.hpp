#pragma once

#include <assert.h>
#include <stdint.h>

#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>
#include <SDL3/SDL_scancode.h>

#include "piano_roll.hpp"
#include "project.hpp"
#include "sdl_util.hpp"
#include "src/misc/string.hpp"

union SDL_Event;
struct SDL_Renderer;
struct TTF_Font;
struct TTF_TextEngine;

struct ColorScheme {
	SDL_Color bg, bg_hover, fg, fg_faded;
	SDL_Color playhead;
	SDL_Color piano_key, piano_key_hover;
	SDL_Color piano_key_sharp, piano_key_sharp_hover;
	SDL_Color piano_roll_bg;
	SDL_Color piano_roll_grid;
};

struct EditorInstance {
	SDL_Window *window;
	SDL_Renderer *renderer;
	TTF_TextEngine *text_engine;
	SDL_AudioStream *audio_stream;

	Project project;

	uint64_t last_timestamp;
	double delta_time;
	int fps;
	int fps_counter;
	uint64_t last_fps_sample;

	bool close_requested;
	bool keyboard[SDL_SCANCODE_COUNT];
	SDL_MouseButtonFlags held_mouse_buttons;
	SDL_MouseButtonFlags pressed_mouse_buttons;
	SDL_FPoint mouse_pos;
	SDL_FPoint mouse_moved;
	SDL_FPoint mouse_wheel;

	bool playing;
	int playhead;
	int playhead_start;
	int playhead_sub;

	PianoRoll piano_roll;
};

bool editor_instance_mouse_button_down(EditorInstance *inst, int button);

bool editor_instance_mouse_button_pressed(EditorInstance *inst, int button);

SDL_Texture *editor_instance_texture(EditorInstance *inst, String name);

void editor_instance_play(EditorInstance *inst);

void editor_instance_pause(EditorInstance *inst);

float editor_instance_playhead_fractional(EditorInstance *inst);

void editor_instance_seek(EditorInstance *inst, int pos);

void editor_instance_show_save(EditorInstance *inst);

void editor_instance_show_open(EditorInstance *inst);

struct EditorProgram {
	ColorScheme colors;
	TTF_Font *ui_font;
	size_t instance_count;
	EditorInstance instances[256];
};

bool editor_program_spawn_instance(EditorProgram *prg);
