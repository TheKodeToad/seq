#include "seq/player.hpp"

namespace seq {
Player::Player(const Sequence &sequence) : _sequence(&sequence) {
	_states.resize(sequence.header.channels.size());
}

void Player::reset() {
	_next = 0;
	_samples_since_last = -1;
}

void Player::render(std::span<SampleInt> buf, int samples_per_sec) {
	int samples_per_beat = samples_per_sec * 60 / _sequence->header.tempo;

	if (_samples_since_last < 0) {
		step(samples_per_beat);
		_samples_since_last = 0;
	}

	for (SampleInt &sample : buf) {
		sample = 0;
		for (std::size_t channel_idx = 0; channel_idx < _states.size(); ++channel_idx) {
			auto &state = _states[channel_idx];
			const auto &voice = _sequence->header.channels[channel_idx].voice;
			sample += state.next_sample(samples_per_sec, _sequence->header.tuning, voice);
		}

		if (_samples_since_last > samples_per_beat) {
			step(samples_per_beat);
		} else {
			++_samples_since_last;
		}
	}
}

void Player::step(int samples_per_beat) {
	_samples_since_last = 0;
	if (_rest > 0) {
		--_rest;
		return;
	}

	while (_next < _sequence->events.size()) {
		auto event = _sequence->events[_next];
		++_next;

		if (event.type() == SequenceEvent::rest) {
			auto rest_duration = event.get<SequenceEvent::rest>();
			if (rest_duration > 0) {
				_rest = event.get<SequenceEvent::rest>() - 1;
				break;
			}
		}

		switch (event.type()) {
		case SequenceEvent::rest:
			break;
		case SequenceEvent::note:
			auto note = event.get<SequenceEvent::note>();
			auto &state = _states[event.channel_idx];
			state.press_key(note.key, note.duration * samples_per_beat);
			break;
		}
	}
	if (_next >= _sequence->events.size()) {
		_next = 0;
	}

}
} // namespace seq
