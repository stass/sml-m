/*
 * Copyright (c) 2027 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * About how long a program can record, which no build knows: the heap of a process that
 * states none is the board's to give.
 */

#ifndef SMLM_RECORDING_WORDS_H
#define SMLM_RECORDING_WORDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sink.h"
#include "slot_report.h"

/*
 * Whether a process of the program holds a microphone and one of it a speaker, so that a
 * recording is to be played; and the heap of the first that holds a microphone, or 0 for a
 * share that the board gives.
 */
typedef struct recording_image {
	bool		records;
	uint32_t	heap_bytes;
} recording_image_t;

/* Reads the size bytes at image, which was judged.  One that is no image records nothing. */
void	recording_image_read(recording_image_t *out, const uint8_t *image, size_t size);

/* The thousandths of a second of speech that fill so many bytes of a heap. */
uint32_t	recording_fits_ms(uint32_t heap_bytes);

/*
 * Says in one line how many seconds fit, once the first report of a start tells what heap
 * the board gave.
 */
void	recording_say(sink_t to, const recording_image_t *image,
    const smlm_slot_report_t *was, const smlm_slot_report_t *report);

#endif
