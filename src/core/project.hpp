#pragma once

#include <array>
#include <limits>
#include <utility>
#include <vector>

#include "key.hpp"
#include "src/misc/misc.hpp"

class ProjectTrack {
public:
	ProjectTrack();

	using NoteDuration = u8;
	static constexpr NoteDuration note_duration_max = std::numeric_limits<NoteDuration>::max();

	struct Note {
		// duration is the duration of the note (may be 0).
		NoteDuration duration;
		KeyIndex key;
	};

	static constexpr int max_column_notes = 16;
	using Column = std::array<Note, max_column_notes>;

	Column notes_starting_at(int col) const;

	void place_note(int start_col, Note note);

	void remove_note(int start_col, int idx);

private:
	std::vector<Column> _grid;
};

class Project {
public:
	ProjectTrack main_track;
};
