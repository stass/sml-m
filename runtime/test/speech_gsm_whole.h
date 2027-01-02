/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A frame of the denser codec coded with all of its parts at once, and a block played with
 * its frames, as a test wants them that looks at neither.
 */

#ifndef SMLM_SPEECH_GSM_WHOLE_H
#define	SMLM_SPEECH_GSM_WHOLE_H

#include "speech_gsm.h"

/* What the last part gives. */
static inline size_t
smlm_gsm_code(smlm_speech_gsm_encoder_t *encoder,
    int16_t samples[static SMLM_SPEECH_GSM_FRAME_SAMPLES], size_t count,
    uint8_t block[static SMLM_SPEECH_GSM_BLOCK_BYTES], size_t size)
{
	size_t bytes = 0;

	for (unsigned part = 0; part < SMLM_SPEECH_GSM_PARTS; part++)
		bytes = smlm_speech_gsm_encode(encoder, part, samples, count, block, size);
	return (bytes);
}

/* The samples of every frame that the block has. */
static inline size_t
smlm_gsm_play(smlm_speech_gsm_decoder_t *decoder, const uint8_t *block, size_t size,
    int16_t samples[static SMLM_SPEECH_GSM_BLOCK_SAMPLES])
{
	const size_t first = smlm_speech_gsm_decode(decoder, block, size, false, samples);

	return (first + smlm_speech_gsm_decode(decoder, block, size, true,
	    samples + SMLM_SPEECH_GSM_FRAME_SAMPLES));
}

#endif /* !SMLM_SPEECH_GSM_WHOLE_H */
