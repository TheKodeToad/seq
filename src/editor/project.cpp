#include <cassert>

#include "project.hpp"

ProjectChannel::ProjectChannel() {
#ifdef NDEBUG
	_grid.reserve(4096);
#endif
}

ProjectChannel::Column ProjectChannel::notes_starting_at(int col) const {
	if (col >= int(_grid.size())) {
		return {};
	}

	return _grid[col];
}

void ProjectChannel::place_note(int col, Note note) {
	if (col >= int(_grid.size())) {
		_grid.resize(col + 1);
	}

	Column &notes = _grid[col];

	Note *free_cell = nullptr;
	for (auto &cell : notes) {
		if (cell.key == note.key) {
			cell.duration = 0;
		}

		if (cell.duration == 0) {
			if (free_cell == nullptr) {
				free_cell = &cell;
			}
		}
	}

	if (free_cell != nullptr) {
		*free_cell = std::move(note);
	}
}

void ProjectChannel::remove_note(int col, int idx) {
	_grid[col][idx].duration = 0;
}

Project::Project() {
	_channels.emplace_back();
}
