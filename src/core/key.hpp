#pragma once

#include <assert.h>
#include <stdint.h>

struct Key {
	bool is_sharp;
	int octave;
	const char *display_name;
	// freq_factor holds the frequency relative to A4.
	double freq_factor;
};

// KeyIndex represents the index of a key starting at C0 and ending at B8 (KEY_INDEX_MAX).
typedef int8_t KeyIndex;

#define KEY_INDEX_MAX ((KeyIndex)((12 * 9) - 1))
#define VALID_KEY_INDEX(val) ((val) >= 0 && (val) <= KEY_INDEX_MAX)

// key_by_index returns a key by its index.
// The key table is lazily loaded and computed once at runtime.
const Key *key_by_index(KeyIndex idx);
