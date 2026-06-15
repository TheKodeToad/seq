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

private:
	std::vector<Column> _grid;
};

class Project {
public:
	Project();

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

	ProjectChannel &add_channel() {
		return _channels.emplace_back();
	}

	void remove_channel(usize idx) {
		_channels.erase(_channels.begin() + idx);
	}

private:
	std::vector<ProjectChannel> _channels;
};
