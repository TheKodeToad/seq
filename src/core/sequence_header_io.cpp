#include <cstdint>
#include <cstring>
#include <span>

#include "sequence.hpp"

static const char sequence_header_magic[] = {'s', 'e', 'q', '\0'};

template <std::size_t N>
static Result<std::array<char, N>, Unit> read_n(std::FILE *file) {
	std::array<char, N> result;
	if (std::fread(result.data(), result.size(), 1, file) != 1) {
		return err(Unit{});
	}

	return result;
}

template <typename T>
static Result<T, Unit> read_little_endian(std::FILE *file) {
	if constexpr (std::endian::native == std::endian::little) {
		// TODO: check whether this is actually safe
		T result;
		if (std::fread(&result, sizeof result, 1, file) != 1) {
			return err(Unit{});
		}
		return result;

	} else {
		auto read = read_n<sizeof(T)>(file);
		if (!read.is_ok()) {
			return err(Unit{});
		}

		T result = 0;
		for (std::size_t i = 0; i < read.value().size(); ++i) {
			result |= T(read.value()[i]) << i * 8;
		}
		return result;
	}
}

static bool feof_bool(std::FILE *file) {
	return feof(file) != 0;
}

static Result<SequenceHeader, SequenceReadError> load_sequence_header_v0(std::FILE *file) {
	using enum SequenceReadError;

	auto bpm = read_little_endian<std::uint16_t>(file);
	if (!bpm.is_ok()) {
		if (feof_bool(file)) {
			return err(SEQUENCE_READ_ERR_INVALID_HEADER);
		} else {
			return err(SEQUENCE_READ_ERR_IO);
		}
	}

	// leave some room for some more stuff
	if (std::fseek(file, 62, SEEK_CUR) != 0) {
		if (feof_bool(file)) {
			return err(SEQUENCE_READ_ERR_INVALID_HEADER);
		} else {
			return err(SEQUENCE_READ_ERR_IO);
		}
	}

	auto channel_count = read_little_endian<std::uint8_t>(file);
	if (!channel_count.is_ok()) {
		if (feof_bool(file)) {
			return err(SEQUENCE_READ_ERR_MISSING_CHANNELS);
		} else {
			return err(SEQUENCE_READ_ERR_IO);
		}
	}

	std::vector<SequenceHeader::Channel> channels;
	channels.reserve(channel_count.value());

	for (std::uint8_t i = 0; i < channel_count.value(); ++i) {
		auto type = read_little_endian<VoiceType>(file);
		if (!type.is_ok()) {
			if (feof_bool(file)) {
				return err(SEQUENCE_READ_ERR_MISSING_CHANNELS);
			} else {
				return err(SEQUENCE_READ_ERR_IO);
			}
		}

		if (!voice_type_valid(type.value())) {
			return err(SEQUENCE_READ_ERR_INVALID_VOICE_TYPE);
		}

		channels.push_back(SequenceHeader::Channel{
			.voice = {.type = type.value()},
		});
	}

	return SequenceHeader{
		.version_major = 0,
		.bpm = bpm.value(),
		.channels = std::move(channels)
	};
}

Result<SequenceHeader, SequenceReadError> read_sequence_header(std::FILE *file) {
	using enum SequenceReadError;

	auto magic = read_n<COUNT_OF(sequence_header_magic)>(file);
	if (!magic.is_ok()) {
		if (feof_bool(file)) {
			return err(SEQUENCE_READ_ERR_MISSING_MAGIC);
		} else {
			return err(SEQUENCE_READ_ERR_IO);
		}
	}

	if (memcmp(magic.value().data(), sequence_header_magic, sizeof sequence_header_magic) != 0) {
		return err(SEQUENCE_READ_ERR_MISSING_MAGIC);
	}

	// the major version should be bumped when existing files are no longer valid by the new format
	auto version_major = read_little_endian<std::uint16_t>(file);
	if (!version_major.is_ok()) {
		if (feof_bool(file)) {
			return err(SEQUENCE_READ_ERR_MISSING_VERSION);
		} else {
			return err(SEQUENCE_READ_ERR_IO);
		}
	}

	// the minor version should be bumped when new files are no longer valid by the existing format
	auto version_minor = read_little_endian<std::uint16_t>(file);
	if (!version_minor.is_ok()) {
		if (feof_bool(file)) {
			return err(SEQUENCE_READ_ERR_MISSING_VERSION);
		} else {
			return err(SEQUENCE_READ_ERR_IO);
		}
	}

	switch (version_major.value()) {
	case 0:
		if (version_minor.value() > 0) {
			return err(SEQUENCE_READ_ERR_UNSUPPORTED_VERSION);
		}

		return load_sequence_header_v0(file);
	default:
		return err(SEQUENCE_READ_ERR_UNSUPPORTED_VERSION);
	}
}

static bool write(std::FILE *file, std::span<const char> chars) {
	return fwrite(chars.data(), chars.size(), 1, file) == 1;
}

template <typename T>
static bool write_little_endian(std::FILE *file, T value) {
	if constexpr (std::endian::native == std::endian::little) {
		return fwrite(&value, sizeof value, 1, file) == 1;
	} else {
		std::array<char, sizeof(T)> buf;

		for (std::size_t i = 0; i < buf.size(); ++i) {
			buf[i] = value & (T(0xFF) << i * 8);
		}

		return write(file, std::span{buf});
	}
}

Result<Unit, SequenceWriteError> write_sequence_header(const SequenceHeader &header, std::FILE *file) {
	bool ok = write(file, sequence_header_magic);
	if (!ok) {
		return err(SEQUENCE_WRITE_ERR_IO);
	}

	constexpr std::uint16_t current_version_major = 0;
	ok = write_little_endian(file, current_version_major);
	if (!ok) {
		return err(SEQUENCE_WRITE_ERR_IO);
	}

	constexpr std::uint16_t current_version_minor = 0;
	ok = write_little_endian(file, current_version_minor);
	if (!ok) {
		return err(SEQUENCE_WRITE_ERR_IO);
	}

	write_little_endian<std::uint16_t>(file, header.bpm);
	write(file, std::array<char, 62>{});

	std::size_t channel_count = header.channels.size();
	if (channel_count > std::numeric_limits<std::uint8_t>::max()) {
		return err(SEQUENCE_WRITE_ERR_TOO_MANY_CHANNELS);
	}

	ok = write_little_endian(file, std::uint8_t(channel_count));
	if (!ok) {
		return err(SEQUENCE_WRITE_ERR_IO);
	}

	for (const auto &channel : header.channels) {
		bool ok = write_little_endian(file, channel.voice.type);
		if (!ok) {
			return err(SEQUENCE_WRITE_ERR_IO);
		}
	}

	return Unit{};
}

static Result<SequenceEvent, SequenceReadError> read_sequence_event_v0(std::FILE *file) {
	auto type = read_little_endian<SequenceEvent::Type>(file);
	if (!type.is_ok()) {
		if (feof_bool(file)) {
			return err(SEQUENCE_READ_ERR_END_OF_EVENTS);
		} else {
			return err(SEQUENCE_READ_ERR_IO);
		}
	}

	switch (type.value()) {
	case SequenceEvent::rest: {
		auto duration = read_little_endian<std::uint16_t>(file);
		if (!duration.is_ok()) {
			if (feof_bool(file)) {
				return err(SEQUENCE_READ_ERR_INVALID_EVENT_DATA);
			} else {
				return err(SEQUENCE_READ_ERR_IO);
			}
		}

		return SequenceEvent{
			.channel_idx = 0,
			.payload = SequenceEvent::make_payload<SequenceEvent::rest>(duration.value())
		};
	}
	case SequenceEvent::note: {
		auto channel_idx = read_little_endian<std::uint8_t>(file);
		auto key = read_little_endian<KeyIndex>(file);
		auto duration = read_little_endian<SequenceNote::Duration>(file);
		bool ok = channel_idx.is_ok() && key.is_ok() && duration.is_ok();
		if (!ok) {
			if (feof_bool(file)) {
				return err(SEQUENCE_READ_ERR_INVALID_EVENT_DATA);
			} else {
				return err(SEQUENCE_READ_ERR_IO);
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
		return err(SEQUENCE_READ_ERR_INVALID_EVENT_TYPE);
	}
}

Result<SequenceEvent, SequenceReadError> read_sequence_event(std::FILE *file, std::uint16_t version_major) {
	using enum SequenceReadError;

	switch (version_major) {
	case 0:
		return read_sequence_event_v0(file);
	default:
		return err(SEQUENCE_READ_ERR_UNSUPPORTED_VERSION);
	}
}

bool write_sequence_note_event(std::FILE *file, std::uint8_t channel_idx, SequenceNote note) {
	return write_little_endian<std::uint8_t>(file, SequenceEvent::note)
		&& write_little_endian(file, channel_idx)
		&& write_little_endian(file, note.key)
		&& write_little_endian(file, note.duration);
}

bool write_sequence_rest_event(std::FILE *file, std::uint16_t duration) {
	return write_little_endian<std::uint8_t>(file, SequenceEvent::rest)
		&& write_little_endian(file, duration);
}
