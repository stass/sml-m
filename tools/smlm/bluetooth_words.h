/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What an image asks of a board's radio, and what a report says of the radio in
 * words: under which name a phone finds the board, or that none does.
 */

#ifndef SMLM_BLUETOOTH_WORDS_H
#define SMLM_BLUETOOTH_WORDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "slot_report.h"
#include "smlm_bluetooth.h"

/*
 * Whether the program needs a device of the radio's, and the name that the board
 * is to have, or "" for the board's default one.
 */
typedef struct bluetooth_image {
	bool	asks;
	char	name_untrusted[SMLM_BLUETOOTH_NAME_BYTES + 1];
} bluetooth_image_t;

/*
 * Reads the size bytes at image, which was judged.  One that is no image, or
 * whose needs are not whole, asks for nothing.
 */
void	bluetooth_image_read(bluetooth_image_t *out, const uint8_t *image,
    size_t size);

/*
 * The same of the section of an image that holds its needs, with what the
 * image's header says of it: the count of the process classes, and whether the
 * section has settings.
 */
void	bluetooth_needs_read(bluetooth_image_t *out, const uint8_t *section,
    size_t size, uint32_t class_count, bool settings);

/*
 * Whether a report answers what became of the radio: the board advertises, or a
 * phone is connected.  A radio that has yet to start, or to advertise, may do so
 * in a later report.
 */
bool	bluetooth_is_settled(const smlm_slot_radio_t *radio);

/* Writes the name that a phone shows, in quotes. */
void	bluetooth_say_name(FILE *to, const bluetooth_image_t *image,
    const smlm_slot_radio_t *radio);

/*
 * Says of the radio in one line under which name a phone finds the board, or
 * that none does; to be called once the radio is settled or the wait for it is
 * over.  State 0 is a radio of which the board said nothing.  ended says that the program is, behind which an update of the
 * advertisement that is outstanding gets a line too.
 */
void	bluetooth_say(FILE *to, const bluetooth_image_t *image,
    const smlm_slot_radio_t *radio, bool ended);

#endif /* !SMLM_BLUETOOTH_WORDS_H */
