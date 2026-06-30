#include <assert.h>
#include <math.h>

#include <fmt/format.h>

#include "key.hpp"
#include "src/misc/misc.hpp"

static Key key_table[KEY_INDEX_MAX + 1];
static bool key_table_initialized = false;

static void init_key_table() {
	double semitone = pow(2, 1.0 / 12.0);
	double freq = pow(2, -5 + (1.0 / 12.0 * 2) /* C0 */);

	// clang-format off
	static const char *octave_note_names[12] = {"C",   "C#", "D",   "D#", "E",   "F",   "F#", "G",   "G#", "A",   "A#", "B"};
	static const bool octave_sharps[12]      = {false, true, false, true, false, false, true, false, true, false, true, false};
	// clang-format on

	static const size_t display_name_max_size = 4;
	// each cell is used for a null terminated display name
	char *display_name_table = (char *)calloc(COUNT_OF(key_table), display_name_max_size);

	for (KeyIndex i = 0; i <= KEY_INDEX_MAX; ++i) {
		Key key = {0};

		key.is_sharp = octave_sharps[i % 12];
		key.octave = i / 12;

		char *display_name = &display_name_table[i * 4];
		snprintf(display_name, display_name_max_size, "%s%d", octave_note_names[i % 12], key.octave);
		key.display_name = display_name;

		key.freq_factor = freq;
		freq *= semitone;

		key_table[i] = key;
	}
}

const Key *key_by_index(KeyIndex idx) {
	if (!key_table_initialized) {
		init_key_table();
		key_table_initialized = true;
	}

	return &key_table[idx];
}
