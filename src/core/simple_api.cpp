#include <fstream>
#include <span>

#include "seq/player.hpp"
#include "seq/sequence.hpp"
#include "seq/simple.h"

const char *Seq_SequenceReadErrorString(Seq_SequenceReadError err) {
	return seq::sequence_read_error_string(seq::SequenceReadError(err));
}

struct Seq_Sequence : seq::Sequence {};

Seq_SequenceReadError Seq_LoadSequenceFromFile(const char *filename, Seq_Sequence **out) {
	std::ifstream file{filename, std::ios::binary};
	auto result = seq::read_sequence(file);
	if (!result.has_value()) {
		return Seq_SequenceReadError(result.error());
	}

	*out = new Seq_Sequence{std::move(result.value())};
	return SEQ_SEQUENCE_READ_OK;
}

void Seq_UnloadSequence(Seq_Sequence *sequence) {
	delete sequence;
}

struct Seq_Player : seq::Player {};

Seq_Player *Seq_CreatePlayer(Seq_Sequence *sequence) {
	return new Seq_Player{*sequence};
}

void Seq_DestroyPlayer(Seq_Player *player) {
	delete player;
}

void Seq_PlayerRender(Seq_Player *player, Seq_SampleInt *out, size_t out_len, int samples_per_sec) {
	player->render(std::span<seq::SampleInt>{out, out_len}, samples_per_sec);
}
