/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The contacts that a hand changes: an input pin with a button on it and an analog
 * input with a potentiometer.  Here are the two parts, and the port's side of the
 * drivers of input pins and of analog inputs (input.h, analog.h), which find them
 * there.
 */

#ifndef SMLM_PAGE_HAND_H
#define	SMLM_PAGE_HAND_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Whether a button holds its pin high, which rests high or low while it is up:
 * pressed, it gives the other level.
 */
[[nodiscard]] bool	smlm_page_button_level(bool rests_high, bool pressed);

/*
 * What a converter of 12 bits counts of a potentiometer between ground and its
 * reference, turned from 0 to 65535, which is all of it.
 */
[[nodiscard]] uint32_t	smlm_page_turned_count(uint32_t turn);

/*
 * A hand has set the part on the GPIO pin to value, one that the part takes.  Whether
 * that gives a level that the program was waiting to be told of, and is told.
 */
[[nodiscard]] bool	smlm_page_hand_sets(uint32_t pin, uint32_t value);

#endif /* !SMLM_PAGE_HAND_H */
