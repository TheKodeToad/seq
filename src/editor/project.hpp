#pragma once

#include <array>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>
#include <vector>

#include "src/core/key.hpp"
#include "src/core/sound.hpp"
#include "src/misc/misc.hpp"

class Project;
class ProjectChannel;

class ProjectChannel {
public:
	ProjectChannel();

	using NoteDuration = std::uint8_t;
	static constexpr NoteDuration note_duration_max = std::numeric_limits<NoteDuration>::max();

	struct Note {
		// duration is the duration of the note (may be 0).
		NoteDuration duration;
		KeyIndex key;
	};

	static constexpr int max_column_notes = 16;
	using Column = std::array<Note, max_column_notes>;

	Column notes_starting_at(std::size_t col) const;

	void place_note(Project &project, std::size_t start_col, Note note);

	void place_note_untracked(std::size_t start_col, Note note);

	std::pair<Note, bool> remove_note(Project &project, std::size_t start_col, KeyIndex idx);

	std::pair<Note, bool> remove_note_untracked(std::size_t start_col, KeyIndex idx);

	Voice voice{VoiceType::triangle};
	ChannelState state;

	struct Snapshot {
		Voice voice;
		std::vector<Column> grid;
	};

	Snapshot snapshot() && {
		return Snapshot{std::move(voice), std::move(_grid)};
	}

	void restore(Snapshot &&snapshot) {
		voice = std::move(snapshot.voice);
		_grid = std::move(snapshot.grid);
	}

private:
	std::vector<Column> _grid;
};

// Project represents a project's content as well as the in-editor state.
class Project {
public:
	Project();

	Project(const Project &);

	~Project();

	Project &operator=(const Project &);

	// can_undo returns true if an undo is currently possible.
	bool can_undo() const;

	// can_redo returns true if a redo is currently possible.
	bool can_redo() const;

	// undo rolls back the last applied change to the project.
	void undo();

	// redo reapplies the last undone change to the project.
	void redo();

	int bpm = 480;

	int samples_per_beat(int samples_per_second) const {
		return samples_per_second * 60 / bpm;
	}

	std::span<ProjectChannel> channels() {
		return _channels;
	}

	std::span<const ProjectChannel> channels() const {
		return _channels;
	}

	ProjectChannel &create_channel();

	ProjectChannel &create_channel_untracked();

	ProjectChannel &insert_channel_untracked(std::size_t idx);

	void delete_channel(std::size_t idx);

	void delete_channel_untracked(std::size_t idx);

	ProjectChannel &active_channel() {
		return _channels[_active_channel_idx];
	}

	std::size_t active_channel_index() const {
		return _active_channel_idx;
	}

	void set_active_channel(std::size_t idx) {
		assert(idx < channels().size());
		_active_channel_idx = idx;
	}

private:
	class Action;
	friend ProjectChannel;

	void push_action(Action action);

	std::vector<Action> _actions;
	std::size_t _next_action = 0;

	std::vector<ProjectChannel> _channels;
	std::size_t _active_channel_idx = 0;
};
