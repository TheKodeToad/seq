// seq/simple.h contains a simplified API for use with C and C++ if you so please.
#ifndef SEQ_H_
#define SEQ_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int16_t Seq_SampleInt;

typedef struct Seq_Sequence Seq_Sequence;

typedef enum {
	SEQ_SEQUENCE_READ_OK = 0,
	SEQ_SEQUENCE_READ_ERR_IO = 1,
} Seq_SequenceReadError;

const char *Seq_SequenceReadErrorString(Seq_SequenceReadError err);

Seq_SequenceReadError Seq_LoadSequenceFromFile(const char *filename, Seq_Sequence **out);

void Seq_UnloadSequence(Seq_Sequence *sequence);

typedef struct Seq_Player Seq_Player;

Seq_Player *Seq_CreatePlayer(Seq_Sequence *sequence);

void Seq_DestroyPlayer(Seq_Player *player);

void Seq_ResetPlayer(Seq_Player *player);

void Seq_PlayerRender(Seq_Player *player, Seq_SampleInt *out, size_t out_len, int samples_per_sec);

#ifdef __cplusplus
}
#endif

#endif
