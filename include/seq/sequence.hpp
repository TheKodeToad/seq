#pragma once

#include <iosfwd>
#include <limits>
#include <variant>
#include <vector>

#include <tl/expected.hpp>

#include "key.hpp"
#include "sound.hpp"

namespace seq {
enum class SequenceReadError {
	io = 1,
	missing_magic,
	missing_version,
	unsupported_version,
	invalid_header,
	missing_channels,
	invalid_voice_type,
	invalid_channel_data,
	invalid_event_type,
	invalid_event_data,
	events_exceed_length,
	end_of_events,
};

const char *sequence_read_error_string(SequenceReadError err);

enum class SequenceWriteError {
	io,
	invalid_length,
	too_few_channels,
	too_many_channels,
	envelope_too_large,
	envelope_value_out_of_range,
};

const char *sequence_write_error_string(SequenceWriteError err);

enum class ChannelColor : std::uint8_t {
	red,
	orange,
	yellow,
	green,
	blue,
	purple,
	pink,
	brown,
	gray,
};

static const std::array all_channel_colors{
	ChannelColor::red,
	ChannelColor::orange,
	ChannelColor::yellow,
	ChannelColor::green,
	ChannelColor::blue,
	ChannelColor::purple,
	ChannelColor::pink,
	ChannelColor::brown,
	ChannelColor::gray,
};

struct SequenceNote {
	using Duration = std::uint8_t;
	static constexpr Duration max_duration = std::numeric_limits<Duration>::max();

	KeyIndex key;
	Duration duration;

	bool operator==(const SequenceNote &) const = default;
};

struct SequenceEvent {
	std::uint8_t channel_idx;

	enum Type : std::uint8_t {
		rest = 0,
		note = 1,
	};

	using Payload = std::variant<
		std::uint16_t, // rest
		SequenceNote   // note
		>;

	Payload payload;

	template <Type T, typename... TArgs>
	static Payload make_payload(TArgs &&...args) {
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

struct SequenceHeader {
	std::uint16_t version_major;

	std::uint16_t tempo;
	std::uint32_t length;
	std::uint16_t tuning;

	struct Channel {
		Voice voice;
		ChannelColor color{};
	};
	std::vector<Channel> channels;
};

// read_sequence_header reads and parses the header of a sequence file.
// Nothing should be read from the file before calling this.
// After the header is read, sequence events can be read with read_sequence_event.
tl::expected<SequenceHeader, SequenceReadError> read_sequence_header(std::ifstream &file);

// write_sequence_header converts and writes the header of a sequence file..
// Nothing should be written to the file before calling this.
// After the header is written, sequence events can be written with write_sequence_event.
tl::expected<void, SequenceWriteError> write_sequence_header(const SequenceHeader &header, std::ofstream &file);

// read_sequence_event reads and parses a single event from the sequence file.
// read_sequence_header should be called before this, and the major version specified in the header should be passed.
tl::expected<SequenceEvent, SequenceReadError> read_sequence_event(std::ifstream &file, std::uint16_t version_major);

bool write_sequence_rest_event(std::ofstream &file, std::uint16_t duration);

bool write_sequence_note_event(std::ofstream &file, std::uint8_t channel_idx, SequenceNote note);

struct Sequence {
	SequenceHeader header;
	std::vector<SequenceEvent> events;
};

tl::expected<Sequence, SequenceReadError> read_sequence(std::ifstream &file);
} // namespace seq
