/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The tables of the Raspberry Pi Pico and of the Pico W, from the lists of their
 * contacts (pico_contacts.h).  Each contact is listed as an output pin, as an input
 * pin, as a PWM output and as a strip of color LEDs, and the LED as an output pin
 * and as a PWM output.  The BOOTSEL button is on the flash's chip select and on no
 * GPIO.
 *
 * Left out: on the Pico GPIO 23, the mode of the voltage regulator, and GPIO 24
 * and 29, which sense the supplies; on the Pico W GPIO 23, 24, 25 and 29, which go
 * to the wireless chip.  None of them reaches the board's edge.  The Pico W's LED
 * is on a pin of the wireless chip and is no entry.
 *
 * The two tables are one, whose last entries are the Pico's alone.
 */

#include "board.h"
#include "keep.h"
#include "pico_contacts.h"
#include "store_check.h"
#include "which_pico.h"

SMLM_RP2_BOARD_ON(RP2040);

#ifdef SMLM_ANALOG_SEED_REFERENCE
const uint32_t smlm_analog_full_scale = 3000000;
#else
const uint32_t smlm_analog_full_scale = SMLM_PICO_SUPPLY_MICROVOLTS;
#endif

enum {
	SMLM_PICO_CONTACTS(SMLM_PIN_NUMBER)
	SMLM_PICO_CONTACTS(SMLM_INPUT_NUMBER)
	SMLM_PICO_CONTACTS(SMLM_PWM_NUMBER)
	SMLM_PICO_CONTACTS(SMLM_RP2_STRIP_NUMBER)
	SMLM_PICO_ANALOG(SMLM_ANALOG_NUMBER)
	SMLM_PICO_I2C(SMLM_RP2_I2C_NUMBER)
	SMLM_PICO_SERIAL_WRITERS(SMLM_RP2_SERIAL_NUMBER)
	SMLM_PICO_SERIAL_READERS(SMLM_RP2_SERIAL_NUMBER)
	SMLM_PICO_SPI(SMLM_RP2_SPI_NUMBER)
	SMLM_RP2_RECORDER_NUMBER
	SMLM_RP2_TEMPERATURE_NUMBER
	SMLM_RP2_STORE_NUMBER
	PICO_W_UNITS,
	SMLM_PIN_UNIT_LED = PICO_W_UNITS,
	SMLM_PWM_UNIT_LED
};

SMLM_RP2_STRIP_GENERATOR;

SMLM_RP2_STORE;

SMLM_PICO_SPI(SMLM_RP2_SPI_PADS);

static const smlm_unit_t units[] = {
	SMLM_PICO_CONTACTS(SMLM_PIN_UNIT)
	SMLM_PICO_CONTACTS(SMLM_INPUT_UNIT)
	SMLM_PICO_CONTACTS(SMLM_RP2_PWM_UNIT)
	SMLM_PICO_CONTACTS(SMLM_RP2_STRIP_UNIT)
	SMLM_PICO_ANALOG(SMLM_RP2_ANALOG_UNIT)
	SMLM_PICO_I2C(SMLM_RP2_I2C_UNIT)
	SMLM_PICO_SERIAL_WRITERS(SMLM_RP2_WRITER_UNIT)
	SMLM_PICO_SERIAL_READERS(SMLM_RP2_READER_UNIT)
	SMLM_PICO_SPI(SMLM_RP2_SPI_UNIT)
	SMLM_RP2_RECORDER_UNIT
	SMLM_RP2_TEMPERATURE_UNIT
	SMLM_RP2_STORE_UNIT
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
	SMLM_PICO_SERIAL_WRITERS(SMLM_RP2_WRITER_ENTRY)
	SMLM_PICO_SERIAL_READERS(SMLM_RP2_READER_ENTRY)
	SMLM_PICO_SPI(SMLM_RP2_SPI_ENTRY)
	SMLM_RP2_RECORDER_ENTRY
	SMLM_RP2_TEMPERATURE_ENTRY
	SMLM_RP2_STORE_ENTRY
	SMLM_PICO_LED(SMLM_PIN_ENTRY)
	SMLM_PICO_LED(SMLM_RP2_PWM_ENTRY)
};

/* The entries of SMLM_PICO_LED: an output pin and a PWM output. */
enum { LED_ENTRIES = 2 };

const smlm_board_t smlm_board = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices),
	.unit_count = SMLM_PIN_COUNT(units), .pin_count = SMLM_RP2_PIN_COUNT
};

const smlm_board_t smlm_board_pico_w = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices) - LED_ENTRIES,
	.unit_count = PICO_W_UNITS, .pin_count = SMLM_RP2_PIN_COUNT
};
