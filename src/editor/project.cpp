#include <cassert>
#include <variant>

#include "fmt/base.h"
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

namespace {
struct CreateChannel {
	usize idx;

	void apply(Project &project) const {
		project.create_channel_untracked();
	}

	void rollback(Project &project) const {
		project.delete_channel_untracked(idx);
	}
};

struct DeleteChannel {
	usize idx;
	ProjectChannel::Snapshot snapshot;

	void apply(Project &project) const {
		project.delete_channel_untracked(idx);
	}

	void rollback(Project &project) const {
		project.insert_channel_untracked(idx).restore(snapshot);
	}
};

}; // namespace

using AnyAction = std::variant<CreateChannel, DeleteChannel>;

class Project::Action : public AnyAction {
public:
	using AnyAction::AnyAction;

	void apply(Project &project) const {
		std::visit([&](const auto &value) { value.apply(project); }, *this);
	}

	void rollback(Project &project) const {
		std::visit([&](const auto &value) { value.rollback(project); }, *this);
	}
};

Project::Project() {
	create_channel_untracked();
}

Project::~Project() = default;

Project::Project(const Project &) = default;

Project &Project::operator=(const Project &) = default;

ProjectChannel &Project::create_channel() {
	ProjectChannel &result = create_channel_untracked();
	push_action(CreateChannel{
		.idx = _channels.size() - 1,
	});
	return result;
}

ProjectChannel &Project::create_channel_untracked() {
	return _channels.emplace_back();
}

ProjectChannel &Project::insert_channel_untracked(usize idx) {
	ProjectChannel &result = *_channels.emplace(_channels.begin() + idx);

	if (_active_channel_idx >= idx) {
		++_active_channel_idx;
	}

	return result;
}

void Project::delete_channel(usize idx) {
	push_action(DeleteChannel{
		.idx = idx,
		.snapshot = _channels[idx].snapshot(),
	});
	delete_channel_untracked(idx);
}

void Project::delete_channel_untracked(usize idx) {
	_channels.erase(_channels.begin() + idx);

	if (_channels.size() == 0) {
		create_channel_untracked();
	} else {
		if (_active_channel_idx >= idx) {
			--_active_channel_idx;
		}
	}
}

bool Project::can_undo() const {
	return _next_action > 0;
}

bool Project::can_redo() const {
	return _next_action < _actions.size();
}

void Project::undo() {
	assert(can_undo());

	--_next_action;
	_actions[_next_action].rollback(*this);
}

void Project::redo() {
	assert(can_redo());

	_actions[_next_action].apply(*this);
	++_next_action;
}

void Project::push_action(Action action) {
	if (can_redo()) {
		_actions.resize(_next_action);
	}

	++_next_action;
	_actions.emplace_back(std::move(action));
}
