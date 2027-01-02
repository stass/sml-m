/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The codec of recorded speech, for the drivers of a microphone and of a
 * loudspeaker.  A recording is a row of blocks of samples of 16 bits.  A driver
 * uses what is declared here and three figures: SMLM_SPEECH_A_SECOND, how many
 * samples a second has, SMLM_SPEECH_BLOCK_SAMPLES, how many every block has but
 * the last one, which may have fewer, and SMLM_SPEECH_BLOCK_BYTES, the most
 * bytes of a block.  Every other name of the tables is a codec's own, this one's
 * or the denser one's (speech_gsm.h).
 *
 * The codec is IMA ADPCM, 4 bits a sample, and a block is one of the WAV
 * format's form 0x11, byte for byte, so that a file of them is a head, the
 * blocks as they are, and zeros behind the last one to its full size.  Each
 * block begins with its first sample and its step and is played by itself,
 * whatever came before it or was lost.
 *
 * Whoever makes a recording holds an encoder for it, and whoever plays one a
 * decoder: what the codec carries from a block to the next, and all memory it
 * works in but some bytes of stack.  A function here reads and writes what it
 * is handed and nothing else, and does not wait, so a handler may call it.
 */

#ifndef SMLM_SPEECH_H
#define	SMLM_SPEECH_H

#include <stddef.h>
#include <stdint.h>

#include "smlm_speech.h"

/* Where the codec is in a row of samples: the last one as a player has it, and
 * the step by which the next one is coded.  The codec's own. */
typedef struct {
	int16_t	sample;
	uint8_t	step;
} smlm_speech_place_t;

typedef struct {
	smlm_speech_place_t	place;
} smlm_speech_encoder_t;

typedef struct {
	smlm_speech_place_t	place;
} smlm_speech_decoder_t;

/* Begins a recording. */
void	smlm_speech_encoder_begin(smlm_speech_encoder_t *encoder);

/*
 * Writes the next block of encoder's recording and gives its bytes; what of
 * block lies behind these is left as it was and is no part of it.  count is
 * SMLM_SPEECH_BLOCK_SAMPLES, or fewer for the last block, which is played for a
 * few samples more, each the last one again.  For a count of 0 or of more than
 * a block has it does nothing and gives 0.
 */
size_t	smlm_speech_encode(smlm_speech_encoder_t *encoder,
    const int16_t *samples, size_t count,
    uint8_t block[static SMLM_SPEECH_BLOCK_BYTES]);

/*
 * How many samples the size bytes of block are played as, from 1 to
 * SMLM_SPEECH_BLOCK_SAMPLES, or 0 where they are no block.  Only the last
 * block of a recording has fewer than the most.
 */
size_t	smlm_speech_samples(const uint8_t *block, size_t size);

/* Begins to play: at a recording's first block and behind a missing one. */
void	smlm_speech_decoder_begin(smlm_speech_decoder_t *decoder);

/*
 * Writes the samples of the size bytes of block and gives their number, which
 * is smlm_speech_samples() of them.  The bytes may be a stranger's: whatever
 * they are, no more is read than size and no more written than the block's
 * samples.
 */
size_t	smlm_speech_decode(smlm_speech_decoder_t *decoder,
    const uint8_t *block, size_t size,
    int16_t samples[static SMLM_SPEECH_BLOCK_SAMPLES]);

#endif /* !SMLM_SPEECH_H */
