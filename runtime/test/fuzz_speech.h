/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The fuzz target of the codec of recorded speech.  The input is taken for a
 * block, as a stranger may send one, and then for samples, of which a block is
 * made.  It aborts unless
 * - the bytes are played as many samples as the codec says of them, and none
 *   is written behind these;
 * - what the decoder played before makes no difference;
 * - a block that the codec made is a block, of no fewer samples than it was
 *   given and less than a group more, and is played to where its encoder is.
 */

#ifndef SMLM_FUZZ_SPEECH_H
#define	SMLM_FUZZ_SPEECH_H

#include <stddef.h>
#include <stdint.h>

void	smlm_fuzz_speech(const uint8_t *data, size_t size);

#endif /* !SMLM_FUZZ_SPEECH_H */
