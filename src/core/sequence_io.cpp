#include <cstdint>
#include <cstring>
#include <fstream>

#include "sequence.hpp"
#include "sound.hpp"
#include "src/misc/io.hpp"

using namespace std::literals;

namespace seq {
static constexpr auto sequence_header_magic = "seq\0"sv;

std::string_view sequence_read_error_string(SequenceReadError err) {
	using enum SequenceReadError;

	switch (err) {
	case io:
		return "I/O error"sv;
	case missing_magic:
		return "wrong file type"sv;
	case unsupported_version:
		return "unsupported file version"sv;
	case missing_version:
		return "missing_version"sv;
	case invalid_header:
		return "invalid_header"sv;
	case missing_channels:
		return "missing_channels"sv;
	case invalid_voice_type:
		return "invalid_voice_type"sv;
	case invalid_channel_data:
		return "invalid_channel_data"sv;
	case invalid_event_type:
		return "invalid_event_type"sv;
	case invalid_event_data:
		return "invalid_event_data"sv;
	case end_of_events:
		return "end_of_events"sv;
	}
}

std::string_view sequence_write_error_string(SequenceWriteError err) {
	using enum SequenceWriteError;

	switch (err) {
	case io:
		return "I/O error"sv;
	case too_few_channels:
		return "too_few_channels"sv;
	case too_many_channels:
		return "too_many_channels"sv;
	}
}

static misc::Result<SequenceHeader, SequenceReadError> read_sequence_header_v0(std::ifstream &file, std::uint16_t minor_version) {
	using enum SequenceReadError;
	
	if (minor_version > 1) {
		return misc::err(unsupported_version);
	}

	auto bpm = misc::read_little_endian<std::uint16_t>(file);
	if (!bpm.is_ok()) {
		if (file.eof()) {
			return misc::err(invalid_header);
		} else {
			return misc::err(io);
		}
	}

	// leave some room for some more stuff
	file.seekg(62, std::ios::cur);
	if (file.fail()) {
		return misc::err(io);
	}

	auto channel_count = misc::read_little_endian<std::uint8_t>(file);
	if (!channel_count.is_ok()) {
		if (file.eof()) {
			return misc::err(missing_channels);
		} else {
			return misc::err(io);
		}
	}

	std::vector<SequenceHeader::Channel> channels;
	channels.reserve(channel_count.value());

	for (std::uint8_t i = 0; i < channel_count.value(); ++i) {
		Voice voice{};

		auto type = misc::read_little_endian<VoiceType>(file);
		if (!type.is_ok()) {
			if (file.eof()) {
				return misc::err(missing_channels);
			} else {
				return misc::err(io);
			}
		}
		voice.type = type.value();
		
		if (minor_version >= 1) {
			auto volume = misc::read_little_endian<std::uint8_t>(file);
			if (!volume.is_ok()) {
				if (file.eof()) {
					return misc::err(invalid_channel_data);
				} else {
					return misc::err(io);
				}
			}
				
			voice.volume = volume.value();
		}

		if (!misc::contains(all_voice_types, type.value())) {
			return misc::err(invalid_voice_type);
		}

		if (voice.type == VoiceType::pulse) {
			auto duty_cycle = misc::read_little_endian<std::uint8_t>(file);
			if (!duty_cycle.is_ok()) {
				if (file.eof()) {
					return misc::err(invalid_channel_data);
				} else {
					return misc::err(io);
				}
			}

			voice.duty_cycle = duty_cycle.value();
		}

		channels.push_back(SequenceHeader::Channel{.voice = voice});
	}

	return SequenceHeader{
		.version_major = 0,
		.bpm = bpm.value(),
		.channels = std::move(channels)
	};
}

misc::Result<SequenceHeader, SequenceReadError> read_sequence_header(std::ifstream &file) {
	using enum SequenceReadError;

	auto magic = misc::read_n<sequence_header_magic.size()>(file);
	if (!magic.is_ok()) {
		if (file.eof()) {
			return misc::err(missing_magic);
		} else {
			return misc::err(io);
		}
	}

	if (std::string_view{magic.value().data(), magic.value().size()} != sequence_header_magic) {
		return misc::err(missing_magic);
	}

	auto version_major = misc::read_little_endian<std::uint16_t>(file);
	if (!version_major.is_ok()) {
		if (file.eof()) {
			return misc::err(missing_version);
		} else {
			return misc::err(io);
		}
	}

	// the minor version should be bumped when the format still resembles the old one but out-of-date readers cannot make heads nor tail of it
	auto version_minor = misc::read_little_endian<std::uint16_t>(file);
	if (!version_minor.is_ok()) {
		if (file.eof()) {
			return misc::err(missing_version);
		} else {
			return misc::err(io);
		}
	}

	switch (version_major.value()) {
	case 0:
		return read_sequence_header_v0(file, version_minor.value());
	default:
		return misc::err(unsupported_version);
	}
}

misc::Result<misc::Unit, SequenceWriteError> write_sequence_header(const SequenceHeader &header, std::ofstream &file) {
	using enum SequenceWriteError;

	file << sequence_header_magic;
	if (file.bad()) {
		return misc::err(io);
	}

	constexpr std::uint16_t current_version_major = 0;
	bool ok = misc::write_little_endian(file, current_version_major);
	if (!ok) {
		return misc::err(io);
	}

	constexpr std::uint16_t current_version_minor = 1;
	ok = misc::write_little_endian(file, current_version_minor);
	if (!ok) {
		return misc::err(io);
	}

	if (!misc::write_little_endian<std::uint16_t>(file, header.bpm)) {
		return misc::err(io);
	}

	if (!misc::write(file, std::array<const char, 62>{})) {
		return misc::err(io);
	}

	std::size_t channel_count = header.channels.size();
	if (channel_count < 1) {
		return misc::err(too_few_channels);
	}
	if (channel_count > std::numeric_limits<std::uint8_t>::max()) {
		return misc::err(too_many_channels);
	}

	ok = misc::write_little_endian(file, std::uint8_t(channel_count));
	if (!ok) {
		return misc::err(io);
	}

	for (const auto &channel : header.channels) {
		bool ok = misc::write_little_endian(file, channel.voice.type);
		if (!ok) {
			return misc::err(io);
		}
		
		ok = misc::write_little_endian(file, channel.voice.volume);
		if (!ok) {
			return misc::err(io);
		}

		if (channel.voice.type == VoiceType::pulse) {
			bool ok = misc::write_little_endian(file, channel.voice.duty_cycle);
			if (!ok) {
				return misc::err(io);
			}
		}
	}

	return misc::Unit{};
}

static misc::Result<SequenceEvent, SequenceReadError> read_sequence_event_v0(std::ifstream &file) {
	using enum SequenceReadError;

	auto type = misc::read_little_endian<SequenceEvent::Type>(file);
	if (!type.is_ok()) {
		if (file.eof()) {
			return misc::err(end_of_events);
		} else {
			return misc::err(io);
		}
	}

	switch (type.value()) {
	case SequenceEvent::rest: {
		auto duration = misc::read_little_endian<std::uint16_t>(file);
		if (!duration.is_ok()) {
			if (file.eof()) {
				return misc::err(invalid_event_data);
			} else {
				return misc::err(io);
			}
		}

		return SequenceEvent{
			.channel_idx = 0,
			.payload = SequenceEvent::make_payload<SequenceEvent::rest>(duration.value())
		};
	}
	case SequenceEvent::note: {
		auto channel_idx = misc::read_little_endian<std::uint8_t>(file);
		auto key = misc::read_little_endian<KeyIndex>(file);
		auto duration = misc::read_little_endian<SequenceNote::Duration>(file);
		bool ok = channel_idx.is_ok() && key.is_ok() && duration.is_ok();
		if (!ok) {
			if (file.eof()) {
				return misc::err(invalid_event_data);
			} else {
				return misc::err(io);
			}
		}

		return SequenceEvent{
			.channel_idx = channel_idx.value(),
			.payload = SequenceEvent::make_payload<SequenceEvent::note>(
				key.value(),
				duration.value()
			)
		};
	}
	default:
		return misc::err(invalid_event_type);
	}
}

misc::Result<SequenceEvent, SequenceReadError> read_sequence_event(std::ifstream &file, std::uint16_t version_major) {
	using enum SequenceReadError;

	switch (version_major) {
	case 0:
		return read_sequence_event_v0(file);
	default:
		return misc::err(unsupported_version);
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
} // namespace seq
