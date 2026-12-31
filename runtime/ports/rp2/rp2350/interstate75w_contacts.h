/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the Pimoroni Interstate 75 W with an RP2350 has for a program, from the maker's
 * software for it (interstate75.py): the lists that every table of the board is made
 * from, the port's own for the board on a desk and the page's for the one that it draws.
 *
 * They are the two lines of its I2C connector; its three buttons, each of which shorts
 * its pin to ground, of which BOOT takes the chip into its loader at a reset too; its
 * color LED, a part that takes green, red, blue; and the socket for a panel, whose lines
 * panel_socket.h has and whose row says the one that turns the LEDs off.
 *
 * A row is ROW(id, printed, number), as in the list of the Pico (../pico_contacts.h).
 */

#ifndef SMLM_RP2350_INTERSTATE75W_CONTACTS_H
#define	SMLM_RP2350_INTERSTATE75W_CONTACTS_H

#include "panel_socket.h"

#define	SMLM_INTERSTATE75W_CONNECTOR(ROW)	\
	ROW(SDA, "SDA", 20)	\
	ROW(SCL, "SCL", 21)

/* The pads that send for a serial line, and those that receive. */
#define	SMLM_INTERSTATE75W_SERIAL_WRITERS(ROW)	\
	ROW(SDA, "SDA", 20)

#define	SMLM_INTERSTATE75W_SERIAL_READERS(ROW)	\
	ROW(SCL, "SCL", 21)

#define	SMLM_INTERSTATE75W_BUTTONS(ROW)	\
	ROW(A, "A", 14)	\
	ROW(B, "B", 15)

#define	SMLM_INTERSTATE75W_BOOT(ROW)	\
	ROW(BOOT, "BOOT", 22)

#define	SMLM_INTERSTATE75W_LED(ROW)	\
	ROW(LED, "LED", 18)

#define	SMLM_INTERSTATE75W_PANEL(ROW)	\
	ROW(PANEL, "HUB75", 13)
static_assert(SMLM_PANEL_DARK == 13, "the line of the row above");

#endif /* !SMLM_RP2350_INTERSTATE75W_CONTACTS_H */
