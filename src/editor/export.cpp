#include <fmt/base.h>

#include "export.hpp"
#include "project.hpp"
#include "src/misc/io.hpp"
#include "src/misc/misc.hpp"

using namespace std::literals;

namespace seq::editor {
std::vector<SampleInt> export_samples(const Project &project, int samples_per_sec) {
	int samples_per_beat = project.samples_per_beat(samples_per_sec);

	std::vector<SampleInt> result;

	std::vector<ChannelState> states;
	states.resize(project.channels().size());

	std::size_t max_col_count = 0;
	for (const ProjectChannel &channel : project.channels()) {
		if (channel.column_count() > max_col_count) {
			max_col_count = channel.column_count();
		}
	}

	auto play_beat = [&]() {
		for (int sample_count = 0; sample_count < samples_per_beat; ++sample_count) {
			SampleInt sample = 0;
			for (std::size_t channel_idx = 0; channel_idx < project.channels().size(); ++channel_idx) {
				const ProjectChannel &channel = project.channels()[channel_idx];
				ChannelState &state = states[channel_idx];
				SampleInt added = state.next_sample(samples_per_sec, channel.voice);
				sample = misc::add_saturating(sample, added);
			}
			result.push_back(sample);
		}
	};

	for (std::size_t col = 0; col < max_col_count; ++col) {
		for (std::size_t channel_idx = 0; channel_idx < project.channels().size(); ++channel_idx) {
			const ProjectChannel &channel = project.channels()[channel_idx];
			if (col >= channel.column_count()) {
				continue;
			}

			ChannelState &state = states[channel_idx];

			for (const SequenceNote &note : channel.notes_starting_at(col)) {
				if (note.duration == 0) {
					continue;
				}

				state.press_key(note.key, samples_per_beat * note.duration);
			}
		}

		play_beat();
	}
	while (true) {
		bool any_playing = false;
		for (const ChannelState &state : states) {
			if (state.any_playing()) {
				any_playing = true;
			}
		}
		
		if (!any_playing) {
			break;
		}
		
		play_beat();
	}

	return result;
}

bool export_wav(std::ofstream &out, const Project &project, int samples_per_sec) {
	// https://www.mmsp.ece.mcgill.ca/Documents/AudioFormats/WAVE/Docs/riffmci.pdf, page 56

	std::vector<SampleInt> samples = export_samples(project, samples_per_sec);

	out << "RIFF";
	if (out.fail()) {
		return false;
	}
	std::streampos size_offset = out.tellp();
	if (!misc::write_little_endian<std::uint32_t>(out, 0)) {
		return false;
	}
	out << "WAVE";
	if (out.fail()) {
		return false;
	}

	out << "fmt ";
	if (out.fail()) {
		return false;
	}
	if (!misc::write_little_endian<std::uint32_t>(out, 16)) {
		return false;
	}
	constexpr std::uint16_t wave_format_pcm = 1;
	// wFormatTag
	if (!misc::write_little_endian(out, wave_format_pcm)) {
		return false;
	}
	// wChannels
	if (!misc::write_little_endian<std::uint16_t>(out, 1)) {
		return false;
	}
	// dwSamplesPerSec
	if (!misc::write_little_endian<std::uint32_t>(out, samples_per_sec)) {
		return false;
	}
	// dwAvgBytesPerSec
	std::size_t bytes_per_sec = samples_per_sec * sizeof(SampleInt);
	if (!misc::write_little_endian(out, std::uint32_t(bytes_per_sec))) {
		return false;
	}

	// dwBlockAlign
	if (!misc::write_little_endian<std::uint16_t>(out, sizeof(SampleInt))) {
		return false;
	}

	// wBitsPerSample
	if (!misc::write_little_endian<std::uint16_t>(out, sizeof(SampleInt) * 8)) {
		return false;
	}

	
	out << "data";
	if (out.fail()) {
		return false;
	}
	// FIXME: *maybe* check range
	if (!misc::write_little_endian(out, std::uint32_t(samples.size() * sizeof(SampleInt)))) {
		return false;
	}

	for (const SampleInt &sample : samples) {
		if (!misc::write_little_endian(out, sample)) {
			return false;
		}
	}

	std::streampos final_size = out.tellp();
	out.seekp(size_offset);
	if (!misc::write_little_endian(out, std::uint32_t(final_size) - 8)) {
		return false;
	}

	return true;
}
} // namespace seq::editor
