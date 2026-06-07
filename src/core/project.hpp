#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "key.hpp"

class ProjectTrack {
public:
	ProjectTrack();

	enum class Cell {
		// off represents no note in a cell.
		off,
		// start represents the first cell of a note.
		start,
		// mid represents a middle cell of a note.
		mid,
	};

	Cell cell_at(int x, int y) const;
	void set_cell_at(int x, int y, Cell cell);

	void place_note(int x, int y, int width);
	void remove_note_at(int x, int y);

private:
	// NOTE: 4 cells can fit per uint8
	using Column = std::array<std::uint8_t, key_table_size / 4>;
	std::vector<Column> _grid;
};

class Project {
public:
	ProjectTrack main_track;
};
