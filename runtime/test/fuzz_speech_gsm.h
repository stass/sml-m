/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The fuzz target of the denser codec of recorded speech.  The input is taken for blocks,
 * as a stranger may send them, and then for samples, of which a recording is made.  It
 * aborts unless
 * - the bytes of each block are played as many samples as the codec says of their number,
 *   none is written behind these, and those of one more at the end that is no block are
 *   played as none;
 * - a recording is played by a decoder that stays where its encoder is, frame by frame.
 */

#ifndef SMLM_FUZZ_SPEECH_GSM_H
#define	SMLM_FUZZ_SPEECH_GSM_H

#include <stddef.h>
#include <stdint.h>

void	smlm_fuzz_speech_gsm(const uint8_t *data, size_t size);

#endif /* !SMLM_FUZZ_SPEECH_GSM_H */
