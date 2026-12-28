/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The tables of the Raspberry Pi Pico and of the Pico W: each GPIO that their
 * pinouts (RP-008309-DS-1 of the Pico) take to a contact at the board's edge, the
 * same on both, under the name that the board prints there; and the Pico's LED,
 * lit while GPIO 25 is high.  A contact printed with two names at once, as
 * GP26_A0, is listed under each of the two.  Each contact is listed as an output
 * pin, as an input pin, as a PWM output and as a strip of color LEDs, and the LED
 * as an output pin and as a PWM output.  The BOOTSEL button is on the flash's chip
 * select and on no GPIO.
 *
 * Left out: on the Pico GPIO 23, the mode of the voltage regulator, and GPIO 24
 * and 29, which sense the supplies; on the Pico W GPIO 23, 24, 25 and 29, which go
 * to the wireless chip.  None of them reaches the board's edge.  The Pico W's LED
 * is on a pin of the wireless chip and is no entry.
 *
 * The two tables are one, whose last entries are the Pico's alone.
 */

#include "board.h"
#include "which_pico.h"

SMLM_RP2_BOARD_ON(RP2040);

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

/* What the Pico W has not. */
#define	PICO_LED(ROW)	\
	ROW(LED, "LED", 25)

/* The analog inputs, by the converter's number of each. */
#define	ANALOG(ROW)	\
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

/* The contacts that send for a serial line, and those that receive. */
#define	SERIAL_WRITERS(ROW)	\
	ROW(GP0, "GP0", 0)	\
	ROW(GP4, "GP4", 4)	\
	ROW(GP8, "GP8", 8)	\
	ROW(GP12, "GP12", 12)	\
	ROW(GP16, "GP16", 16)	\
	ROW(GP20, "GP20", 20)	\
	ROW(GP28, "GP28", 28)	\
	ROW(A2, "A2", 28)

#define	SERIAL_READERS(ROW)	\
	ROW(GP1, "GP1", 1)	\
	ROW(GP5, "GP5", 5)	\
	ROW(GP9, "GP9", 9)	\
	ROW(GP13, "GP13", 13)	\
	ROW(GP17, "GP17", 17)	\
	ROW(GP21, "GP21", 21)

/* The contacts that the maker's software takes for the SPI bus: GP18, GP19 and GP16. */
#define	SPI_BUS(ROW)	\
	ROW(18, 19, 16)

/* The converter's reference is the board's supply of 3.3 V, not measured. */
#ifdef SMLM_ANALOG_SEED_REFERENCE
const uint32_t smlm_analog_full_scale = 3000000;
#else
const uint32_t smlm_analog_full_scale = 3300000;
#endif

enum {
	CONTACTS(SMLM_PIN_NUMBER)
	CONTACTS(SMLM_INPUT_NUMBER)
	CONTACTS(SMLM_PWM_NUMBER)
	CONTACTS(SMLM_RP2_STRIP_NUMBER)
	ANALOG(SMLM_ANALOG_NUMBER)
	I2C_CONTACTS(SMLM_RP2_I2C_NUMBER)
	SERIAL_WRITERS(SMLM_RP2_SERIAL_NUMBER)
	SERIAL_READERS(SMLM_RP2_SERIAL_NUMBER)
	SPI_BUS(SMLM_RP2_SPI_NUMBER)
	SMLM_RP2_RECORDER_NUMBER
	PICO_W_UNITS,
	SMLM_PIN_UNIT_LED = PICO_W_UNITS,
	SMLM_PWM_UNIT_LED
};

SMLM_RP2_STRIP_GENERATOR;

SPI_BUS(SMLM_RP2_SPI_PADS);

static const smlm_unit_t units[] = {
	CONTACTS(SMLM_PIN_UNIT)
	CONTACTS(SMLM_INPUT_UNIT)
	CONTACTS(SMLM_RP2_PWM_UNIT)
	CONTACTS(SMLM_RP2_STRIP_UNIT)
	ANALOG(SMLM_RP2_ANALOG_UNIT)
	I2C_CONTACTS(SMLM_RP2_I2C_UNIT)
	SERIAL_WRITERS(SMLM_RP2_WRITER_UNIT)
	SERIAL_READERS(SMLM_RP2_READER_UNIT)
	SPI_BUS(SMLM_RP2_SPI_UNIT)
	SMLM_RP2_RECORDER_UNIT
	PICO_LED(SMLM_PIN_UNIT)
	PICO_LED(SMLM_RP2_PWM_UNIT)
};

static const smlm_device_t devices[] = {
	CONTACTS(SMLM_PIN_ENTRY)
	CONTACTS(SMLM_INPUT_ENTRY)
	CONTACTS(SMLM_RP2_PWM_ENTRY)
	CONTACTS(SMLM_RP2_STRIP_ENTRY)
	ANALOG(SMLM_ANALOG_ENTRY)
	I2C_CONTACTS(SMLM_RP2_I2C_ENTRY)
	SERIAL_WRITERS(SMLM_RP2_WRITER_ENTRY)
	SERIAL_READERS(SMLM_RP2_READER_ENTRY)
	SPI_BUS(SMLM_RP2_SPI_ENTRY)
	SMLM_RP2_RECORDER_ENTRY
	PICO_LED(SMLM_PIN_ENTRY)
	PICO_LED(SMLM_RP2_PWM_ENTRY)
};

/* The entries of PICO_LED: an output pin and a PWM output. */
enum { PICO_LED_ENTRIES = 2 };

const smlm_board_t smlm_board = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices),
	.unit_count = SMLM_PIN_COUNT(units), .pin_count = SMLM_RP2_PIN_COUNT
};

const smlm_board_t smlm_board_pico_w = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices) - PICO_LED_ENTRIES,
	.unit_count = PICO_W_UNITS, .pin_count = SMLM_RP2_PIN_COUNT
};
