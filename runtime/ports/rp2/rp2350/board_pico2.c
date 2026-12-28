/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of the Raspberry Pi Pico 2: each GPIO that its pinout takes to a
 * contact at the board's edge, under the name that the board prints there, as
 * an output pin and as an input pin; the pairs of them that can be the I2C bus;
 * and the LED, lit while GPIO 25 is high, as an output pin.  A contact printed
 * with two names at once, as GP26_A0, is listed under each of the two.  Left
 * out: GPIO 23, the mode of the voltage regulator, and GPIO 24 and 29, which
 * sense the supplies.  None of them reaches the board's edge.
 */

#include "board.h"

SMLM_RP2_BOARD_ON(RP2350);

#define	CONTACTS(ROW)	\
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

/* The contacts that send for a serial line, and those that receive. */
#define	SERIAL_WRITERS(ROW)	\
	ROW(GP0, "GP0", 0)	\
	ROW(GP2, "GP2", 2)	\
	ROW(GP4, "GP4", 4)	\
	ROW(GP6, "GP6", 6)	\
	ROW(GP8, "GP8", 8)	\
	ROW(GP10, "GP10", 10)	\
	ROW(GP12, "GP12", 12)	\
	ROW(GP14, "GP14", 14)	\
	ROW(GP16, "GP16", 16)	\
	ROW(GP18, "GP18", 18)	\
	ROW(GP20, "GP20", 20)	\
	ROW(GP22, "GP22", 22)	\
	ROW(GP26, "GP26", 26)	\
	ROW(A0, "A0", 26)	\
	ROW(GP28, "GP28", 28)	\
	ROW(A2, "A2", 28)

#define	SERIAL_READERS(ROW)	\
	ROW(GP1, "GP1", 1)	\
	ROW(GP3, "GP3", 3)	\
	ROW(GP5, "GP5", 5)	\
	ROW(GP7, "GP7", 7)	\
	ROW(GP9, "GP9", 9)	\
	ROW(GP11, "GP11", 11)	\
	ROW(GP13, "GP13", 13)	\
	ROW(GP15, "GP15", 15)	\
	ROW(GP17, "GP17", 17)	\
	ROW(GP19, "GP19", 19)	\
	ROW(GP21, "GP21", 21)	\
	ROW(GP27, "GP27", 27)	\
	ROW(A1, "A1", 27)

/*
 * The pairs of contacts for the I2C bus.  The maker's software takes GP4 and GP5
 * for it where nothing else is said.
 */
#define	I2C_CONTACTS(ROW)	\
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

#define	LIGHT(ROW)	\
	ROW(LED, "LED", 25)

/* The contacts that the maker's software takes for the SPI bus: GP18, GP19 and GP16. */
#define	SPI_BUS(ROW)	\
	ROW(18, 19, 16)

enum {
	CONTACTS(SMLM_PIN_NUMBER)
	CONTACTS(SMLM_INPUT_NUMBER)
	I2C_CONTACTS(SMLM_RP2_I2C_NUMBER)
	SERIAL_WRITERS(SMLM_RP2_SERIAL_NUMBER)
	SERIAL_READERS(SMLM_RP2_SERIAL_NUMBER)
	SPI_BUS(SMLM_RP2_SPI_NUMBER)
	SMLM_RP2_RECORDER_NUMBER
	LIGHT(SMLM_PIN_NUMBER)
};

SPI_BUS(SMLM_RP2_SPI_PADS);

static const smlm_unit_t units[] = {
	CONTACTS(SMLM_PIN_UNIT)
	CONTACTS(SMLM_INPUT_UNIT)
	I2C_CONTACTS(SMLM_RP2_I2C_UNIT)
	SERIAL_WRITERS(SMLM_RP2_WRITER_UNIT)
	SERIAL_READERS(SMLM_RP2_READER_UNIT)
	SPI_BUS(SMLM_RP2_SPI_UNIT)
	SMLM_RP2_RECORDER_UNIT
	LIGHT(SMLM_PIN_UNIT)
};

static const smlm_device_t devices[] = {
	CONTACTS(SMLM_PIN_ENTRY)
	CONTACTS(SMLM_INPUT_ENTRY)
	I2C_CONTACTS(SMLM_RP2_I2C_ENTRY)
	SERIAL_WRITERS(SMLM_RP2_WRITER_ENTRY)
	SERIAL_READERS(SMLM_RP2_READER_ENTRY)
	SPI_BUS(SMLM_RP2_SPI_ENTRY)
	SMLM_RP2_RECORDER_ENTRY
	LIGHT(SMLM_PIN_ENTRY)
};

const smlm_board_t smlm_board = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices),
	.unit_count = SMLM_PIN_COUNT(units), .pin_count = SMLM_RP2_PIN_COUNT
};
