/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of the Raspberry Pi Pico 2, whose contacts at the board's edge are the
 * Pico's, pad for pad and name for name, and so is its LED: what the two boards share
 * is in the Pico's lists (pico_contacts.h).  Each contact is listed as an output pin,
 * as an input pin, as a PWM output and as a strip of color LEDs, and the LED as an
 * output pin and as a PWM output.  The halves of a serial line are this board's own:
 * its chip has one on every pad.
 *
 * Left out: GPIO 23, the mode of the voltage regulator, and GPIO 24 and 29, which
 * sense the supplies.  None of them reaches the board's edge.
 */

#include "board.h"
#include "pico_contacts.h"

SMLM_RP2_BOARD_ON(RP2350);

#ifdef SMLM_ANALOG_SEED_REFERENCE
const uint32_t smlm_analog_full_scale = 3000000;
#else
const uint32_t smlm_analog_full_scale = SMLM_PICO_SUPPLY_MICROVOLTS;
#endif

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

enum {
	SMLM_PICO_CONTACTS(SMLM_PIN_NUMBER)
	SMLM_PICO_CONTACTS(SMLM_INPUT_NUMBER)
	SMLM_PICO_CONTACTS(SMLM_PWM_NUMBER)
	SMLM_PICO_CONTACTS(SMLM_RP2_STRIP_NUMBER)
	SMLM_PICO_ANALOG(SMLM_ANALOG_NUMBER)
	SMLM_PICO_I2C(SMLM_RP2_I2C_NUMBER)
	SERIAL_WRITERS(SMLM_RP2_SERIAL_NUMBER)
	SERIAL_READERS(SMLM_RP2_SERIAL_NUMBER)
	SMLM_PICO_SPI(SMLM_RP2_SPI_NUMBER)
	SMLM_RP2_RECORDER_NUMBER
	SMLM_RP2_TEMPERATURE_NUMBER
	SMLM_PICO_LED(SMLM_PIN_NUMBER)
	SMLM_PICO_LED(SMLM_PWM_NUMBER)
};

SMLM_RP2_STRIP_GENERATOR;

SMLM_PICO_SPI(SMLM_RP2_SPI_PADS);

static const smlm_unit_t units[] = {
	SMLM_PICO_CONTACTS(SMLM_PIN_UNIT)
	SMLM_PICO_CONTACTS(SMLM_INPUT_UNIT)
	SMLM_PICO_CONTACTS(SMLM_RP2_PWM_UNIT)
	SMLM_PICO_CONTACTS(SMLM_RP2_STRIP_UNIT)
	SMLM_PICO_ANALOG(SMLM_RP2_ANALOG_UNIT)
	SMLM_PICO_I2C(SMLM_RP2_I2C_UNIT)
	SERIAL_WRITERS(SMLM_RP2_WRITER_UNIT)
	SERIAL_READERS(SMLM_RP2_READER_UNIT)
	SMLM_PICO_SPI(SMLM_RP2_SPI_UNIT)
	SMLM_RP2_RECORDER_UNIT
	SMLM_RP2_TEMPERATURE_UNIT
	SMLM_PICO_LED(SMLM_PIN_UNIT)
	SMLM_PICO_LED(SMLM_RP2_PWM_UNIT)
};

static const smlm_device_t devices[] = {
	SMLM_PICO_CONTACTS(SMLM_PIN_ENTRY)
	SMLM_PICO_CONTACTS(SMLM_INPUT_ENTRY)
	SMLM_PICO_CONTACTS(SMLM_RP2_PWM_ENTRY)
	SMLM_PICO_CONTACTS(SMLM_RP2_STRIP_ENTRY)
	SMLM_PICO_ANALOG(SMLM_ANALOG_ENTRY)
	SMLM_PICO_I2C(SMLM_RP2_I2C_ENTRY)
	SERIAL_WRITERS(SMLM_RP2_WRITER_ENTRY)
	SERIAL_READERS(SMLM_RP2_READER_ENTRY)
	SMLM_PICO_SPI(SMLM_RP2_SPI_ENTRY)
	SMLM_RP2_RECORDER_ENTRY
	SMLM_RP2_TEMPERATURE_ENTRY
	SMLM_PICO_LED(SMLM_PIN_ENTRY)
	SMLM_PICO_LED(SMLM_RP2_PWM_ENTRY)
};

const smlm_board_t smlm_board = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices),
	.unit_count = SMLM_PIN_COUNT(units), .pin_count = SMLM_RP2_PIN_COUNT
};
