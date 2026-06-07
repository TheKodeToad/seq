#include <cassert>

#include "project.hpp"

ProjectTrack::ProjectTrack() {
	_grid.reserve(10'000);
}

ProjectTrack::Cell ProjectTrack::cell_at(int x, int y) const {
	assert(x >= 0);
	assert(y >= 0 && y < key_table_size);

	if (x >= int(_grid.size())) {
		return Cell::off;
	}

	const Column &col = _grid[x];
	std::uint8_t cell_quad = col[y / 4];

	std::uint8_t cell_shift = (y % 4) * 2;
	return Cell((cell_quad >> cell_shift) & 0b11);
}

void ProjectTrack::set_cell_at(int x, int y, Cell cell) {
	assert(x >= 0);
	assert(y >= 0 && y < key_table_size);

	if (x >= int(_grid.size())) {
		_grid.resize(x + 1);
	}

	Column &col = _grid[x];
	std::uint8_t &cell_quad = col[y / 4];

	std::uint8_t cell_shift = (y % 4) * 2;
	cell_quad &= ~(0b11 << cell_shift);
	cell_quad |= std::uint8_t(cell) << cell_shift;
}

void ProjectTrack::place_note(int x, int y, int width) {
	for (int x_offset = 0; x_offset < width; ++x_offset) {
		Cell cell = x_offset == 0 ? Cell::start : Cell::mid;
		set_cell_at(x + x_offset, y, cell);
	}
}

void ProjectTrack::remove_note_at(int x, int y) {
	int start_x = x;
	while (cell_at(start_x, y) == Cell::mid) {
		--start_x;
	}

	int end_x = x;
	if (cell_at(x, y) == Cell::start) {
		++end_x;
	}
	while (cell_at(end_x, y) == Cell::mid) {
		++end_x;
	}
	--end_x;

	for (int rm_x = start_x; rm_x <= end_x; ++rm_x) {
		set_cell_at(rm_x, y, Cell::off);
	}
}
