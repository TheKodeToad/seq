#pragma once

#include <cstdio>
#include <cstdint>
#include <variant>
#include <vector>

#include "src/core/key.hpp"
#include "src/core/sound.hpp"
#include "src/misc/misc.hpp"
#include "src/misc/result.hpp"

enum SequenceReadError {
	SEQUENCE_READ_OK,
	SEQUENCE_READ_ERR_IO,
	SEQUENCE_READ_ERR_MISSING_MAGIC,
	SEQUENCE_READ_ERR_MISSING_VERSION,
	SEQUENCE_READ_ERR_UNSUPPORTED_VERSION,
	SEQUENCE_READ_ERR_INVALID_HEADER,
	SEQUENCE_READ_ERR_MISSING_CHANNELS,
	SEQUENCE_READ_ERR_INVALID_VOICE_TYPE,
	SEQUENCE_READ_ERR_INVALID_EVENT_TYPE,
	SEQUENCE_READ_ERR_INVALID_EVENT_DATA,
	SEQUENCE_READ_ERR_END_OF_EVENTS,
};

enum SequenceWriteError {
	SEQUENCE_WRITE_OK,
	SEQUENCE_WRITE_ERR_IO,
	SEQUENCE_WRITE_ERR_TOO_MANY_CHANNELS,
};

struct SequenceHeader {
	uint16_t version_major;

	uint16_t bpm;

	struct Channel {
		Voice voice;
	};
	std::vector<Channel> channels;
};

#define SEQUENCE_NOTE_MAX_DURATION UINT8_MAX

typedef int8_t SequenceNoteDuration;

struct SequenceNote {
	KeyIndex key;
	SequenceNoteDuration duration;
};

struct SequenceEvent {
	uint8_t channel_idx;

	enum Type {
		rest = 0,
		note = 1,
	};

	using Payload = std::variant<
		std::uint16_t, // rest
		SequenceNote   // note
		>;

	Payload payload;

	template <Type T, typename... TArgs>
	static Payload make_payload(TArgs&&... args) {
		return Payload{std::in_place_index<T>, std::forward<TArgs>(args)...};
	}

	Type type() const {
		return Type(payload.index());
	}

	template <Type T>
	auto get() const {
		return std::get<T>(payload);
	}
};

// read_sequence_header reads and parses the header of a sequence file.
// Nothing should be read from the file before calling this.
// After the header is read, sequence events can be read with read_sequence_event.
Result<SequenceHeader, SequenceReadError> read_sequence_header(std::FILE *file);

// write_sequence_header converts and writes the header of a sequence file..
// Nothing should be written to the file before calling this.
// After the header is written, sequence events can be written with write_sequence_event.
Result<Unit, SequenceWriteError> write_sequence_header(const SequenceHeader &header, std::FILE *file);

// read_sequence_event reads and parses a single event from the sequence file.
// read_sequence_header should be called before this, and the major version specified in the header should be passed.
Result<SequenceEvent, SequenceReadError> read_sequence_event(std::FILE *file, std::uint16_t version_major);

bool write_sequence_note_event(std::FILE *file, std::uint8_t channel_idx, SequenceNote note);

bool write_sequence_rest_event(std::FILE *file, std::uint16_t duration);
