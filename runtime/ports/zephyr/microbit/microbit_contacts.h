/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the BBC micro:bit V2 has on its pads for a program: the lists that every table of
 * the board is made from, the firmware's own and the page's for the board that it draws.
 *
 * A contact of the edge connector has the name of the board's published pinout, P0 to P20:
 * the rings 0, 1 and 2 are P0, P1 and P2.  The buttons have the letters printed beside
 * them.
 *
 * A button joins its pad to ground against a resistor of the board's, and its pad is
 * a contact too, P5 or P11.  Both names are an input with the pull up alone, and no
 * output.  P19 and P20 have resistors of the board's that hold them high, against
 * which the pad's pull down reads nothing, so theirs leaves it out.
 *
 * The LEDs have no pad each: the one in row y and column x is lit while ROWy is high and
 * COLx is low, counted from 1 at the top left.  With no row driven none is lit, whatever
 * the columns are.  Each column is a contact too, P3, P4, P6, P7 or P10, under two names
 * as a button is.
 *
 * A row is ROW(id, printed, number), as in the list of the Pico (ports/rp2/pico_contacts.h):
 * the number is the pad's port times 32 and its place in the port.
 */

#ifndef SMLM_MICROBIT_CONTACTS_H
#define	SMLM_MICROBIT_CONTACTS_H

#include "input.h"

#define	SMLM_MICROBIT_CONTACTS(ROW)	\
	ROW(P0, "P0", 0 * 32 + 2)	\
	ROW(P1, "P1", 0 * 32 + 3)	\
	ROW(P2, "P2", 0 * 32 + 4)	\
	ROW(P3, "P3", 0 * 32 + 31)	\
	ROW(P4, "P4", 0 * 32 + 28)	\
	ROW(P6, "P6", 1 * 32 + 5)	\
	ROW(P7, "P7", 0 * 32 + 11)	\
	ROW(P8, "P8", 0 * 32 + 10)	\
	ROW(P9, "P9", 0 * 32 + 9)	\
	ROW(P10, "P10", 0 * 32 + 30)	\
	ROW(P12, "P12", 0 * 32 + 12)	\
	ROW(P13, "P13", 0 * 32 + 17)	\
	ROW(P14, "P14", 0 * 32 + 1)	\
	ROW(P15, "P15", 0 * 32 + 13)	\
	ROW(P16, "P16", 1 * 32 + 2)

/*
 * The contacts whose voltage is measured, ROW(id, printed, input), by the converter's
 * number of each.
 */
#define	SMLM_MICROBIT_VOLTAGES(ROW)	\
	ROW(P0, "P0", 0)	\
	ROW(P1, "P1", 1)	\
	ROW(P2, "P2", 2)	\
	ROW(P3, "P3", 7)	\
	ROW(P4, "P4", 4)	\
	ROW(P10, "P10", 6)

/*
 * The pads that make waves.  P2 and the speaker have one unit, and one of them has a wave
 * at a time.
 */
#define	SMLM_MICROBIT_WAVES(ROW)	\
	ROW(P0, "P0", 0 * 32 + 2)	\
	ROW(P1, "P1", 0 * 32 + 3)	\
	ROW(P2, "P2", 0 * 32 + 4)	\
	ROW(SPEAKER, "SPEAKER", 0 * 32 + 0)

/*
 * What feels a finger: the logo, whose pad no contact has, and the rings.  Each has a resistor
 * of 10 megohms to the supply, and nothing else here has.
 */
#define	SMLM_MICROBIT_TOUCHES(ROW)	\
	ROW(LOGO, "LOGO", 1 * 32 + 4)	\
	ROW(TOUCH0, "TOUCH0", 0 * 32 + 2)	\
	ROW(TOUCH1, "TOUCH1", 0 * 32 + 3)	\
	ROW(TOUCH2, "TOUCH2", 0 * 32 + 4)

/* The contacts that the board holds high. */
#define	SMLM_MICROBIT_HELD_HIGH(ROW)	\
	ROW(P19, "P19", 0 * 32 + 26)	\
	ROW(P20, "P20", 1 * 32 + 0)

/* The row of the LEDs that measures light as well, which any one of them could. */
#define	SMLM_MICROBIT_LIGHT_ROW(ROW)	\
	ROW(ROW1, "ROW1", 0 * 32 + 21)

/* The rows of the LEDs from the top, and their columns from the left. */
#define	SMLM_MICROBIT_LED_ROWS(ROW)	\
	SMLM_MICROBIT_LIGHT_ROW(ROW)	\
	ROW(ROW2, "ROW2", 0 * 32 + 22)	\
	ROW(ROW3, "ROW3", 0 * 32 + 15)	\
	ROW(ROW4, "ROW4", 0 * 32 + 24)	\
	ROW(ROW5, "ROW5", 0 * 32 + 19)

#define	SMLM_MICROBIT_LED_COLUMNS(ROW)	\
	ROW(COL1, "COL1", 0 * 32 + 28)	\
	ROW(COL2, "COL2", 0 * 32 + 11)	\
	ROW(COL3, "COL3", 0 * 32 + 31)	\
	ROW(COL4, "COL4", 1 * 32 + 5)	\
	ROW(COL5, "COL5", 0 * 32 + 30)

#define	SMLM_MICROBIT_BUTTONS(ROW)	\
	ROW(A, "A", 0 * 32 + 14)	\
	ROW(P5, "P5", 0 * 32 + 14)	\
	ROW(B, "B", 0 * 32 + 23)	\
	ROW(P11, "P11", 0 * 32 + 23)

/* What a table's rows of outputs and of inputs are made of. */
#define	SMLM_MICROBIT_LEDS(ROW)					\
	SMLM_MICROBIT_LED_ROWS(ROW)	SMLM_MICROBIT_LED_COLUMNS(ROW)
#define	SMLM_MICROBIT_LINES(ROW)					\
	SMLM_MICROBIT_CONTACTS(ROW)	SMLM_MICROBIT_HELD_HIGH(ROW)
#define	SMLM_MICROBIT_OUTPUTS(ROW)					\
	SMLM_MICROBIT_LINES(ROW)	SMLM_MICROBIT_LEDS(ROW)
#define	SMLM_MICROBIT_INPUTS(ROW)					\
	SMLM_MICROBIT_LINES(ROW)	SMLM_MICROBIT_BUTTONS(ROW)

static const smlm_range_t smlm_microbit_up_or_none[SMLM_KINDS_PARAMETERS_Pin_input] = {
	[SMLM_KINDS_PARAMETER_Pin_input_pull] = {
	    SMLM_KINDS_WORD_Pin_input_pull_none,
	    SMLM_KINDS_WORD_Pin_input_pull_up },
};

/* The entries of the inputs, each with the pulls that what the board has there leaves it. */
#define	SMLM_MICROBIT_INPUT_ENTRIES					\
	SMLM_MICROBIT_CONTACTS(SMLM_INPUT_ENTRY)			\
	SMLM_MICROBIT_HELD_HIGH(SMLM_MICROBIT_HELD_HIGH_ENTRY)		\
	SMLM_MICROBIT_BUTTONS(SMLM_MICROBIT_BUTTON_ENTRY)
#define	SMLM_MICROBIT_HELD_HIGH_ENTRY(id, printed, pin)			\
	SMLM_INPUT_ENTRY_OF(SMLM_INPUT_UNIT_##id, printed, pin,		\
	    smlm_microbit_up_or_none, &smlm_input_ready[pin])
#define	SMLM_MICROBIT_BUTTON_ENTRY(id, printed, pin)			\
	SMLM_INPUT_ENTRY_OF(SMLM_INPUT_UNIT_##id, printed, pin,		\
	    smlm_input_pull_up, &smlm_input_ready[pin])

#endif /* !SMLM_MICROBIT_CONTACTS_H */
