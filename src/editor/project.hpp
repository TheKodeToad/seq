#pragma once

#include <array>
#include <limits>
#include <span>
#include <vector>

#include "src/core/key.hpp"
#include "src/core/sound.hpp"
#include "src/misc/misc.hpp"

class ProjectChannel {
public:
	ProjectChannel();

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

	Voice voice{VoiceType::triangle};
	ChannelState state;

	struct Snapshot {
		Voice voice;
		std::vector<Column> grid;
	};

	Snapshot snapshot() const {
		return Snapshot{voice, _grid};
	}

	void restore(const Snapshot &snapshot) {
		voice = snapshot.voice;
		_grid = snapshot.grid;
	}

private:
	std::vector<Column> _grid;
};

// Project represents a project which is being edited and keeps track of edit history.
class Project {
public:
	Project();
	Project(const Project &);
	~Project();

	Project &operator=(const Project &);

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

	ProjectChannel &insert_channel_untracked(usize idx);

	void delete_channel(usize idx);

	void delete_channel_untracked(usize idx);

	ProjectChannel &active_channel() {
		return _channels[_active_channel_idx];
	}

	usize active_channel_index() const {
		return _active_channel_idx;
	}

	void set_active_channel(usize idx) {
		assert(idx < channels().size());
		_active_channel_idx = idx;
	}

	bool can_undo() const;

	bool can_redo() const;

	void undo();

	void redo();

private:
	class Action;

	void push_action(Action action);

	void apply_action(const Action &action);

	void rollback_action(const Action &action);

	// class ApplyAction;
	// class RollbackAction;
	//
	// struct CreateChannel {
	// 	usize idx;
	// };
	//
	// struct CreateNote {
	// 	usize channel_idx;
	// 	usize column;
	// 	KeyIndex key;
	// 	int duration;
	// };
	//
	// struct DeleteNote {
	// 	usize channel_idx;
	// 	usize column;
	// 	KeyIndex key;
	// 	int duration;
	// };
	//
	// using Action = std::variant<
	// 	CreateChannel,
	// 	CreateNote,
	// 	DeleteNote>;
	//

	std::vector<Action> _actions;
	usize _next_action = 0;
	std::vector<ProjectChannel> _channels;
	usize _active_channel_idx = 0;
};
