#pragma once

#include <span>

#include "sequence.hpp"
#include "sound.hpp"

namespace seq {
class Player {
public:
	Player(const Sequence &sequence);

	void reset();

	void render(std::span<SampleInt> buf, int samples_per_sec);

	ChannelState state(std::size_t idx) {
		return _states[idx];
	}

private:
	void step(int samples_per_beat);

	const Sequence *_sequence;
	std::vector<ChannelState> _states;
	int _next = 0;
	int _rest = 0;
	int _samples_since_last = -1;
};

}; // namespace seq
