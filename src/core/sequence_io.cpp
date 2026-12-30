#include <cassert>
#include <cstdint>
#include <cstring>
#include <fmt/base.h>
#include <fstream>
#include <tl/expected.hpp>

#include "seq/sequence.hpp"
#include "seq/sound.hpp"
#include "src/misc/io.hpp"
#include "src/misc/misc.hpp"

using namespace std::literals;

namespace seq {
constexpr auto sequence_header_magic = "seq\0"sv;

constexpr std::uint16_t sequence_current_version_major = 0;
constexpr std::uint16_t sequence_current_version_minor = 7;

const char *sequence_read_error_string(SequenceReadError err) {
	using enum SequenceReadError;

	switch (err) {
	case io:
		return "I/O error";
	case missing_magic:
		return "wrong file type";
	case unsupported_version:
		return "unsupported file version";
	case missing_version:
		return "missing_version";
	case invalid_header:
		return "invalid_header";
	case missing_channels:
		return "missing_channels";
	case invalid_voice_type:
		return "invalid_voice_type";
	case invalid_channel_data:
		return "invalid_channel_data";
	case invalid_event_type:
		return "invalid_event_type";
	case invalid_event_data:
		return "invalid_event_data";
	case events_exceed_length:
		return "events_exceed_length";
	case end_of_events:
		return "end_of_events";
	}

	return "N/A";
}

const char *sequence_write_error_string(SequenceWriteError err) {
	using enum SequenceWriteError;

	switch (err) {
	case io:
		return "I/O error";
	case invalid_length:
		return "invalid_length";
	case too_few_channels:
		return "too_few_channels";
	case too_many_channels:
		return "too_many_channels";
	case envelope_too_large:
		return "envelope_too_large";
	case envelope_value_out_of_range:
		return "envelope_value_out_of_range";
	}

	return "N/A";
}

template <typename TValue>
static tl::expected<Envelope, SequenceReadError> read_sequence_envelope_v0(std::ifstream &file) {
	using enum SequenceReadError;

	auto count = misc::read_little_endian<std::uint8_t>(file);
	if (!count.has_value()) {
		return tl::unexpected(file.eof() ? invalid_channel_data : io);
	}

	Envelope result;
	result.values.reserve(count.value());

	for (std::size_t i = 0; i < count.value(); ++i) {
		auto val = misc::read_little_endian<TValue>(file);
		if (!val.has_value()) {
			return tl::unexpected(file.eof() ? invalid_channel_data : io);
		}

		result.values.push_back(val.value());
	}

	auto loop_point = misc::read_little_endian<std::uint8_t>(file);
	if (!loop_point.has_value()) {
		return tl::unexpected(file.eof() ? invalid_channel_data : io);
	}
	result.loop_point = loop_point.value();

	return result;
}

static tl::expected<SequenceHeader, SequenceReadError> read_sequence_header_v0(std::ifstream &file, std::uint16_t minor_version) {
	using enum SequenceReadError;

	if (minor_version > sequence_current_version_minor) {
		return tl::unexpected{unsupported_version};
	}

	auto tempo = misc::read_little_endian<std::uint16_t>(file);
	if (!tempo.has_value()) {
		return tl::unexpected{file.eof() ? invalid_header : io};
	}

	auto length = misc::read_little_endian<std::uint32_t>(file);
	if (!length.has_value()) {
		return tl::unexpected{file.eof() ? invalid_header : io};
	}

	std::uint16_t tuning = 440;
	if (minor_version >= 6) {
		auto maybe_tuning = misc::read_little_endian<std::uint16_t>(file);
		if (!maybe_tuning.has_value()) {
			return tl::unexpected{file.eof() ? invalid_header : io};
		}
		tuning = maybe_tuning.value();
	}

	if (minor_version < 4) {
		// leave some room for some more stuff
		// (we only did this before version 4)
		file.seekg(58, std::ios::cur);
		if (file.fail()) {
			return tl::unexpected{io};
		}
	}

	auto channel_count = misc::read_little_endian<std::uint8_t>(file);
	if (!channel_count.has_value()) {
		return tl::unexpected{file.eof() ? missing_channels : io};
	}

	std::vector<SequenceHeader::Channel> channels;
	channels.reserve(channel_count.value());

	for (std::uint8_t i = 0; i < channel_count.value(); ++i) {
		Voice voice{};

		auto type = misc::read_little_endian<VoiceType>(file);
		if (!type.has_value()) {
			return tl::unexpected(file.eof() ? missing_channels : io);
		}
		voice.type = type.value();

		if (minor_version >= 1) {
			auto volume = misc::read_little_endian<std::uint8_t>(file);
			if (!volume.has_value()) {
				return tl::unexpected(file.eof() ? invalid_channel_data : io);
			}

			voice.volume = volume.value();
		}

		if (minor_version >= 2) {
			auto vol_envelope = read_sequence_envelope_v0<std::uint8_t>(file);
			if (!vol_envelope.has_value()) {
				return tl::unexpected(vol_envelope.error());
			}
			voice.volume_envelope = std::move(vol_envelope.value());
		}

		if (minor_version >= 3) {
			auto pitch_shift = misc::read_little_endian<std::int8_t>(file);
			if (!pitch_shift.has_value()) {
				return tl::unexpected(file.eof() ? invalid_channel_data : io);
			}
			voice.pitch_shift = pitch_shift.value();

			auto pitch_envelope = read_sequence_envelope_v0<std::int8_t>(file);
			if (!pitch_envelope.has_value()) {
				return tl::unexpected(pitch_envelope.error());
			}
			voice.pitch_envelope = std::move(pitch_envelope.value());
		}

		if (!misc::contains(all_voice_types, type.value())) {
			return tl::unexpected(invalid_voice_type);
		}

		if (voice.type == VoiceType::pulse) {
			if (minor_version >= 5) {
				auto duty_cycle_envelope = read_sequence_envelope_v0<std::uint8_t>(file);
				if (!duty_cycle_envelope.has_value()) {
					return tl::unexpected(duty_cycle_envelope.error());
				}
				voice.duty_cycle_envelope = std::move(duty_cycle_envelope.value());
			} else {
				auto duty_cycle = misc::read_little_endian<std::uint8_t>(file);
				if (!duty_cycle.has_value()) {
					return tl::unexpected(file.eof() ? invalid_channel_data : io);
				}
				voice.duty_cycle_envelope.values = {duty_cycle.value()};
			}
		}

		if (voice.type == VoiceType::custom_waveform) {
			auto count = misc::read_little_endian<std::uint8_t>(file);
			if (!count.has_value()) {
				return tl::unexpected(file.eof() ? invalid_channel_data : io);
			}

			voice.custom_waveform.reserve(count.value());
			for (std::size_t i = 0; i < count; ++i) {
				auto val = misc::read_little_endian<std::int8_t>(file);
				if (!val.has_value()) {
					return tl::unexpected(file.eof() ? invalid_channel_data : io);
				}

				voice.custom_waveform.push_back(val.value());
			}

			if (minor_version >= 7) {
				auto maybe_interpolated = misc::read_little_endian<bool>(file);
				if (!maybe_interpolated.has_value()) {
					return tl::unexpected(file.eof() ? invalid_channel_data : io);
				}
				voice.interpolated = maybe_interpolated.value();
			}
		}

		auto color = ChannelColor::blue;
		if (minor_version >= 6) {
			auto maybe_color = misc::read_little_endian<ChannelColor>(file);
			if (!maybe_color.has_value()) {
				return tl::unexpected(file.eof() ? invalid_channel_data : io);
			}
			color = maybe_color.value();
		}

		channels.push_back(SequenceHeader::Channel{
			.voice = std::move(voice),
			.color = color,
		});
	}

	return SequenceHeader{
		.version_major = 0,
		.tempo = tempo.value(),
		.length = length.value(),
		.tuning = tuning,
		.channels = std::move(channels),
	};
}

tl::expected<SequenceHeader, SequenceReadError> read_sequence_header(std::ifstream &file) {
	using enum SequenceReadError;

	auto magic = misc::read_n<sequence_header_magic.size()>(file);
	if (!magic.has_value()) {
		return tl::unexpected(file.eof() ? missing_magic : io);
	}

	if (std::string_view{magic.value().data(), magic.value().size()} != sequence_header_magic) {
		return tl::unexpected(missing_magic);
	}

	auto version_major = misc::read_little_endian<std::uint16_t>(file);
	if (!version_major.has_value()) {
		return tl::unexpected(file.eof() ? missing_version : io);
	}

	// the minor version should be bumped when the format still resembles the old one but out-of-date readers cannot make heads nor tail of it
	auto version_minor = misc::read_little_endian<std::uint16_t>(file);
	if (!version_minor.has_value()) {
		return tl::unexpected(file.eof() ? missing_version : io);
	}

	switch (version_major.value()) {
	case 0:
		return read_sequence_header_v0(file, version_minor.value());
	default:
		return tl::unexpected(unsupported_version);
	}
}

template <typename TValue>
static tl::expected<void, SequenceWriteError> write_sequence_envelope(Envelope envelope, std::ostream &file) {
	using enum SequenceWriteError;

	if (envelope.values.size() > Envelope::max_length) {
		return tl::unexpected(envelope_too_large);
	}
	bool ok = misc::write_little_endian<std::uint8_t>(file, envelope.values.size());
	if (!ok) {
		return tl::unexpected(io);
	}

	// FIXME: should be possible to write in one go?
	for (int val : envelope.values) {
		if (val < std::numeric_limits<TValue>::min() || val > std::numeric_limits<TValue>::max()) {
			return tl::unexpected(envelope_value_out_of_range);
		}

		ok = misc::write_little_endian<TValue>(file, val);
		if (!ok) {
			return tl::unexpected(io);
		}
	}

	// FIXME: should error if the envelope is out of range
	ok = misc::write_little_endian<std::uint8_t>(file, envelope.loop_point);
	if (!ok) {
		return tl::unexpected(io);
	}

	return {};
}

tl::expected<void, SequenceWriteError> write_sequence_header(const SequenceHeader &header, std::ofstream &file) {
	using enum SequenceWriteError;

	file << sequence_header_magic;
	if (file.bad()) {
		return tl::unexpected(io);
	}

	bool ok = misc::write_little_endian(file, sequence_current_version_major);
	if (!ok) {
		return tl::unexpected(io);
	}

	ok = misc::write_little_endian(file, sequence_current_version_minor);
	if (!ok) {
		return tl::unexpected(io);
	}

	ok = misc::write_little_endian<std::uint16_t>(file, header.tempo);
	if (!ok) {
		return tl::unexpected(io);
	}

	ok = misc::write_little_endian<std::uint32_t>(file, header.length);
	if (!ok) {
		return tl::unexpected(io);
	}

	ok = misc::write_little_endian<std::uint16_t>(file, header.tuning);
	if (!ok) {
		return tl::unexpected(io);
	}

	std::size_t channel_count = header.channels.size();
	if (channel_count < 1) {
		return tl::unexpected(too_few_channels);
	}
	if (channel_count > std::numeric_limits<std::uint8_t>::max()) {
		return tl::unexpected(too_many_channels);
	}

	ok = misc::write_little_endian(file, std::uint8_t(channel_count));
	if (!ok) {
		return tl::unexpected(io);
	}

	for (const auto &channel : header.channels) {
		const auto &voice = channel.voice;
		bool ok = misc::write_little_endian(file, voice.type);
		if (!ok) {
			return tl::unexpected(io);
		}

		ok = misc::write_little_endian(file, voice.volume);
		if (!ok) {
			return tl::unexpected(io);
		}

		auto volume_envelope_result = write_sequence_envelope<std::uint8_t>(voice.volume_envelope, file);
		if (!volume_envelope_result.has_value()) {
			return tl::unexpected(volume_envelope_result.error());
		}

		ok = misc::write_little_endian<std::int8_t>(file, voice.pitch_shift);
		if (!ok) {
			return tl::unexpected(io);
		}

		auto pitch_envelope_result = write_sequence_envelope<std::int8_t>(voice.pitch_envelope, file);
		if (!pitch_envelope_result.has_value()) {
			return tl::unexpected(pitch_envelope_result.error());
		}

		if (channel.voice.type == VoiceType::pulse) {
			auto duty_cycle_envelope_result = write_sequence_envelope<std::uint8_t>(channel.voice.duty_cycle_envelope, file);
			if (!duty_cycle_envelope_result.has_value()) {
				return tl::unexpected(io);
			}
		}

		if (channel.voice.type == VoiceType::custom_waveform) {
			const auto &values = channel.voice.custom_waveform;
			if (values.size() > std::numeric_limits<std::uint8_t>::max()) {
				return tl::unexpected(envelope_too_large);
			}

			bool ok = misc::write_little_endian<std::uint8_t>(file, values.size());
			if (!ok) {
				return tl::unexpected(io);
			}

			for (int value : values) {
				if (
					value < std::numeric_limits<std::int8_t>::min()
					|| value > std::numeric_limits<std::int8_t>::max()
				) {
					return tl::unexpected(envelope_value_out_of_range);
				}

				bool ok = misc::write_little_endian(file, std::int8_t(value));
				if (!ok) {
					return tl::unexpected(io);
				}
			}

			ok = misc::write_little_endian<bool>(file, channel.voice.interpolated);
			if (!ok) {
				return tl::unexpected(io);
			}
		}

		ok = misc::write_little_endian(file, channel.color);
		if (!ok) {
			return tl::unexpected(io);
		}
	}

	return {};
}

static tl::expected<SequenceEvent, SequenceReadError> read_sequence_event_v0(std::ifstream &file) {
	using enum SequenceReadError;

	auto type = misc::read_little_endian<SequenceEvent::Type>(file);
	if (!type.has_value()) {
		return tl::unexpected(file.eof() ? end_of_events : io);
	}

	switch (type.value()) {
	case SequenceEvent::rest: {
		auto duration = misc::read_little_endian<std::uint16_t>(file);
		if (!duration.has_value()) {
			return tl::unexpected(file.eof() ? invalid_event_data : io);
		}

		return SequenceEvent{
			.channel_idx = 0,
			.payload = SequenceEvent::make_payload<SequenceEvent::rest>(duration.value()),
		};
	}
	case SequenceEvent::note: {
		auto channel_idx = misc::read_little_endian<std::uint8_t>(file);
		auto key = misc::read_little_endian<KeyIndex>(file);
		auto duration = misc::read_little_endian<SequenceNote::Duration>(file);
		bool ok = channel_idx.has_value() && key.has_value() && duration.has_value();
		if (!ok) {
			return tl::unexpected(file.eof() ? invalid_event_data : io);
		}

		return SequenceEvent{
			.channel_idx = channel_idx.value(),
			.payload = SequenceEvent::make_payload<SequenceEvent::note>(
				key.value(),
				duration.value()
			),
		};
	}
	default:
		return tl::unexpected(invalid_event_type);
	}
}

tl::expected<SequenceEvent, SequenceReadError> read_sequence_event(std::ifstream &file, std::uint16_t version_major) {
	using enum SequenceReadError;

	switch (version_major) {
	case 0:
		return read_sequence_event_v0(file);
	default:
		return tl::unexpected(unsupported_version);
	}
}

bool write_sequence_rest_event(std::ofstream &file, std::uint16_t duration) {
	return misc::write_little_endian<std::uint8_t>(file, SequenceEvent::rest)
		&& misc::write_little_endian(file, duration);
}

bool write_sequence_note_event(std::ofstream &file, std::uint8_t channel_idx, SequenceNote note) {
	return misc::write_little_endian<std::uint8_t>(file, SequenceEvent::note)
		&& misc::write_little_endian(file, channel_idx)
		&& misc::write_little_endian(file, note.key)
		&& misc::write_little_endian(file, note.duration);
}

tl::expected<Sequence, SequenceReadError> read_sequence(std::ifstream &file) {
	auto header_result = read_sequence_header(file);
	if (!header_result.has_value()) {
		return tl::unexpected(header_result.error());
	}
	auto header = header_result.value();

	std::vector<SequenceEvent> events;
	events.reserve(header.length);

	std::size_t col = 0;
	while (true) {
		auto event = read_sequence_event(file, header.version_major);
		if (!event.has_value()) {
			if (event.error() == SequenceReadError::end_of_events) {
				break;
			} else {
				return tl::unexpected(event.error());
			}
		}

		if (event.value().type() == SequenceEvent::rest) {
			col += event.value().get<SequenceEvent::rest>();
			if (col >= header.length) {
				return tl::unexpected(SequenceReadError::events_exceed_length);
			}
		}

		events.emplace_back(std::move(event.value()));
	}

	return Sequence{std::move(header), std::move(events)};
}
} // namespace seq
