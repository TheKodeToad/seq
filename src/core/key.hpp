#pragma once

#include <string>
#include <string_view>

struct Key {
	std::string_view note_name;
	int octave;
	// freq_factor holds the frequency relative to A4.
	double freq_factor;

	bool is_sharp() const {
		return note_name.length() == 2;
	}

	std::string display_name() const;
};

// key_table_size is the number of precomputed keys.
constexpr int key_table_size = 12 * 9;
// key_by_index returns a precomputed key by its index starting at C0.
// The highest key that can be indexed is KEY_TABLE_SIZE - 1.
const Key &key_by_index(int idx);
