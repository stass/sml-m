/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * What the Raspberry Pi Pico, the Pico W and the Pico 2 take to a contact at the
 * board's edge, and the LED of the Pico and the Pico 2: the lists that every table of
 * these boards is made from, the port's own for a board on a desk and the page's for
 * the one that it draws.
 *
 * Each GPIO that their pinouts (RP-008309-DS-1 of the Pico, RP-008299-DS-3 of
 * the Pico 2) take to the edge is there, the same on all three, under the name that
 * the board prints; a contact printed with two names at once, as GP26_A0, under each
 * of the two.  The LED is lit while GPIO 25 is high.
 *
 * A row is ROW(id, printed, number): a name for the compiler, the printed name, and
 * the number that the list says.
 */

#ifndef SMLM_RP2_PICO_CONTACTS_H
#define	SMLM_RP2_PICO_CONTACTS_H

/* The converter's reference is the board's supply of 3.3 V, not measured. */
#define	SMLM_PICO_SUPPLY_MICROVOLTS	3300000

/* By the number of the GPIO. */
#define	SMLM_PICO_CONTACTS(ROW)	\
	ROW(GP0, "GP0", 0)	\
	ROW(GP1, "GP1", 1)	\
	ROW(GP2, "GP2", 2)	\
	ROW(GP3, "GP3", 3)	\
	ROW(GP4, "GP4", 4)	\
	ROW(GP5, "GP5", 5)	\
	ROW(GP6, "GP6", 6)	\
	ROW(GP7, "GP7", 7)	\
	ROW(GP8, "GP8", 8)	\
	ROW(GP9, "GP9", 9)	\
	ROW(GP10, "GP10", 10)	\
	ROW(GP11, "GP11", 11)	\
	ROW(GP12, "GP12", 12)	\
	ROW(GP13, "GP13", 13)	\
	ROW(GP14, "GP14", 14)	\
	ROW(GP15, "GP15", 15)	\
	ROW(GP16, "GP16", 16)	\
	ROW(GP17, "GP17", 17)	\
	ROW(GP18, "GP18", 18)	\
	ROW(GP19, "GP19", 19)	\
	ROW(GP20, "GP20", 20)	\
	ROW(GP21, "GP21", 21)	\
	ROW(GP22, "GP22", 22)	\
	ROW(GP26, "GP26", 26)	\
	ROW(A0, "A0", 26)	\
	ROW(GP27, "GP27", 27)	\
	ROW(A1, "A1", 27)	\
	ROW(GP28, "GP28", 28)	\
	ROW(A2, "A2", 28)

/* What the Pico W has not. */
#define	SMLM_PICO_LED(ROW)	\
	ROW(LED, "LED", 25)

/* The analog inputs, by the converter's number of each. */
#define	SMLM_PICO_ANALOG(ROW)	\
	ROW(GP26, "GP26", 0)	\
	ROW(GP27, "GP27", 1)	\
	ROW(GP28, "GP28", 2)	\
	ROW(A0, "A0", 0)	\
	ROW(A1, "A1", 1)	\
	ROW(A2, "A2", 2)

/*
 * The pairs of contacts for the I2C bus.  The maker's software takes GP4 and GP5
 * for it where nothing else is said.
 */
#define	SMLM_PICO_I2C(ROW)	\
	ROW(DEFAULT, "I2C", 4)	\
	ROW(GP0_GP1, "GP0/GP1", 0)	\
	ROW(GP2_GP3, "GP2/GP3", 2)	\
	ROW(GP4_GP5, "GP4/GP5", 4)	\
	ROW(GP6_GP7, "GP6/GP7", 6)	\
	ROW(GP8_GP9, "GP8/GP9", 8)	\
	ROW(GP10_GP11, "GP10/GP11", 10)	\
	ROW(GP12_GP13, "GP12/GP13", 12)	\
	ROW(GP14_GP15, "GP14/GP15", 14)	\
	ROW(GP16_GP17, "GP16/GP17", 16)	\
	ROW(GP18_GP19, "GP18/GP19", 18)	\
	ROW(GP20_GP21, "GP20/GP21", 20)	\
	ROW(GP26_GP27, "GP26/GP27", 26)	\
	ROW(A0_A1, "A0/A1", 26)

/*
 * The contacts that send for a serial line, and those that receive, on the Pico and
 * the Pico W: the Pico 2's chip has them on every pad.
 */
#define	SMLM_PICO_SERIAL_WRITERS(ROW)	\
	ROW(GP0, "GP0", 0)	\
	ROW(GP4, "GP4", 4)	\
	ROW(GP8, "GP8", 8)	\
	ROW(GP12, "GP12", 12)	\
	ROW(GP16, "GP16", 16)	\
	ROW(GP20, "GP20", 20)	\
	ROW(GP28, "GP28", 28)	\
	ROW(A2, "A2", 28)

#define	SMLM_PICO_SERIAL_READERS(ROW)	\
	ROW(GP1, "GP1", 1)	\
	ROW(GP5, "GP5", 5)	\
	ROW(GP9, "GP9", 9)	\
	ROW(GP13, "GP13", 13)	\
	ROW(GP17, "GP17", 17)	\
	ROW(GP21, "GP21", 21)

/* The contacts that the maker's software takes for the SPI bus: GP18, GP19 and GP16. */
#define	SMLM_PICO_SPI(ROW)	\
	ROW(18, 19, 16)

#endif /* !SMLM_RP2_PICO_CONTACTS_H */
