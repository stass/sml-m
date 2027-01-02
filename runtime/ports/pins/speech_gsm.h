/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The denser codec of recorded speech: GSM 06.10, the full rate of mobile phones
 * (ETSI EN 300 961), in the shape of speech.h.  It has its rate and holds two and a
 * half times as much speech in the same bytes.
 *
 * A frame is 160 samples, and a block is two frames as the WAV format's form 0x31 has
 * them, byte for byte, in 65 bytes.  The last block of a recording may have the first
 * frame alone, which is its first 33 bytes.  No block of speech.h has either length, so
 * the bytes of a block say which codec made it.
 *
 * Each frame is coded as what is new against the ones before it, so a recording is
 * played in its order.  Behind a block that is missing the decoder begins again: what
 * it plays is wrong for some hundredths of a second, two tenths at the worst that was
 * measured, and then close to right.
 *
 * A driver uses what is declared here and four figures: SMLM_SPEECH_GSM_FRAME_SAMPLES and
 * _FRAME_BYTES, SMLM_SPEECH_GSM_BLOCK_SAMPLES and _BLOCK_BYTES.
 *
 * Whoever makes a recording holds an encoder for it, and whoever plays one a decoder.
 * A function here reads and writes what it is handed and nothing else, and does not
 * wait, but the work on a frame is some milliseconds of a slow chip, which a handler
 * that calls it makes others wait.
 */

#ifndef SMLM_SPEECH_GSM_H
#define	SMLM_SPEECH_GSM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "smlm_speech.h"

/* A frame is coded in so many parts, of about the same work: its filter, and its quarters. */
#define	SMLM_SPEECH_GSM_PARTS	(1 + SMLM_SPEECH_GSM_QUARTERS)

/* The codec's own: what either way keeps from a frame to the next. */
typedef struct {
	/* The last 120 samples of the residual, and room for the 40 in work. */
	int16_t	residual[160];
	int16_t	ratios[8];	/* the logarithmic area ratios of the last frame */
	int16_t	delays[8];	/* of the lattice filter */
	int16_t	emphasis;	/* the last sample that went through its filter */
} smlm_speech_gsm_past_t;

typedef struct {
	smlm_speech_gsm_past_t	past;
	int32_t			level;	/* the filter that takes the rest level off */
	int16_t			last;	/* the sample that it had last */
} smlm_speech_gsm_encoder_t;

typedef struct {
	smlm_speech_gsm_past_t	past;
	uint8_t			lag;	/* the last one that is a lag */
} smlm_speech_gsm_decoder_t;

/* Begins a recording. */
void	smlm_speech_gsm_encoder_begin(smlm_speech_gsm_encoder_t *encoder);

/*
 * Does a part of coding the next frame of encoder's recording into block, which has size bytes
 * already: none, or SMLM_SPEECH_GSM_FRAME_BYTES with its first frame.  A frame is coded by its
 * parts from 0 to SMLM_SPEECH_GSM_PARTS - 1 in their order, each with the same samples and the
 * same block, in which nobody else writes meanwhile; other work may come between two of them.
 * Gives, for the last part, the bytes that the block then has, with which it may end, and 0 for
 * the others.  The frames behind it are coded from this one, so it has to be kept: a block whose
 * second frame does not come is kept with the first alone, or the encoder is begun again.
 *
 * count is SMLM_SPEECH_GSM_FRAME_SAMPLES, or fewer for the last frame, which is played to its
 * full length with the last one of them again.  For another size, and for a count of 0 or of
 * more than a frame has, it does nothing and gives 0.
 */
size_t	smlm_speech_gsm_encode(smlm_speech_gsm_encoder_t *encoder, unsigned part,
    int16_t samples[static SMLM_SPEECH_GSM_FRAME_SAMPLES], size_t count,
    uint8_t block[static SMLM_SPEECH_GSM_BLOCK_BYTES], size_t size);

/* How many samples a block of size bytes is played as, or 0 where it is none. */
size_t	smlm_speech_gsm_samples(size_t size);

/* Begins to play: at a recording's first block and behind a missing one. */
void	smlm_speech_gsm_decoder_begin(smlm_speech_gsm_decoder_t *decoder);

/*
 * Writes the samples of a frame of the size bytes of block, its first or its second, and gives
 * their number, or 0 and does nothing where the block has no such frame.  The frames of a block
 * are played in their order.  The bytes may be a stranger's: whatever they are, no more is read
 * than size and no more written than a frame's samples.
 */
size_t	smlm_speech_gsm_decode(smlm_speech_gsm_decoder_t *decoder,
    const uint8_t *block, size_t size, bool is_second,
    int16_t samples[static SMLM_SPEECH_GSM_FRAME_SAMPLES]);

#endif /* !SMLM_SPEECH_GSM_H */
