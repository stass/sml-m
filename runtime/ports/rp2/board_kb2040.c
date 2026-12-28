/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of the Adafruit KB2040: each GPIO that its schematic (commit b4160dc
 * of the maker's files) takes to a pad at the board's edge or to the I2C
 * connector, and to no part of the board but a pull-up, under the name of the
 * maker's pinout, D0 to A3; and, from TX on, under the one that the board prints
 * there where that is another: 7 for D7.  Each is listed as an output pin, as an
 * input pin, as a PWM output and as a strip of color LEDs.
 *
 * GPIO 17 is the data input of the board's color LED, a part whose pixel is
 * green, red, blue: NEOPIXEL on the maker's pinout, and LED as on every board
 * that has one.
 *
 * GPIO 11 is the BOOT button's, which shorts it to ground: an input alone, BOOT
 * as the board prints it and BUTTON as the maker's pinout names it.  The pin, low,
 * pulls the flash's chip select down through a diode and a resistor, so no entry
 * drives it or asks for a pull down.
 *
 * Left out: the eight that go nowhere, 14 to 16 and 21 to 25.  The flash and USB, the
 * console's connector, have pins of their own, which are no GPIO.
 */

#include "board.h"

SMLM_RP2_BOARD_ON(RP2040);

#define	PADS(ROW)	\
	ROW(D0, "D0", 0)	\
	ROW(D1, "D1", 1)	\
	ROW(D2, "D2", 2)	\
	ROW(D3, "D3", 3)	\
	ROW(D4, "D4", 4)	\
	ROW(D5, "D5", 5)	\
	ROW(D6, "D6", 6)	\
	ROW(D7, "D7", 7)	\
	ROW(D8, "D8", 8)	\
	ROW(D9, "D9", 9)	\
	ROW(D10, "D10", 10)	\
	ROW(SDA, "SDA", 12)	\
	ROW(SCL, "SCL", 13)	\
	ROW(SCK, "SCK", 18)	\
	ROW(MOSI, "MOSI", 19)	\
	ROW(MISO, "MISO", 20)	\
	ROW(A0, "A0", 26)	\
	ROW(A1, "A1", 27)	\
	ROW(A2, "A2", 28)	\
	ROW(A3, "A3", 29)	\
	ROW(PRINTED_TX, "TX", 0)	\
	ROW(PRINTED_RX, "RX", 1)	\
	ROW(PRINTED_2, "2", 2)	\
	ROW(PRINTED_3, "3", 3)	\
	ROW(PRINTED_4, "4", 4)	\
	ROW(PRINTED_5, "5", 5)	\
	ROW(PRINTED_6, "6", 6)	\
	ROW(PRINTED_7, "7", 7)	\
	ROW(PRINTED_8, "8", 8)	\
	ROW(PRINTED_9, "9", 9)	\
	ROW(PRINTED_10, "10", 10)	\
	ROW(PRINTED_CLK, "CLK", 18)	\
	ROW(PRINTED_MO, "MO", 19)	\
	ROW(PRINTED_MI, "MI", 20)

#define	BUTTONS(ROW)	\
	ROW(BOOT, "BOOT", 11)	\
	ROW(BUTTON, "BUTTON", 11)

#define	LED_GPIO	17

/* The analog inputs, by the converter's number of each. */
#define	ANALOG(ROW)	\
	ROW(A0, "A0", 0)	\
	ROW(A1, "A1", 1)	\
	ROW(A2, "A2", 2)	\
	ROW(A3, "A3", 3)

/*
 * The pairs of pads for the I2C bus.  The maker's for it is the connector's, whose
 * pull-ups the board has.
 */
#define	I2C_PADS(ROW)	\
	ROW(CONNECTOR, "I2C", 12)	\
	ROW(SDA_SCL, "SDA/SCL", 12)	\
	ROW(D0_D1, "D0/D1", 0)	\
	ROW(D2_D3, "D2/D3", 2)	\
	ROW(D4_D5, "D4/D5", 4)	\
	ROW(D6_D7, "D6/D7", 6)	\
	ROW(D8_D9, "D8/D9", 8)	\
	ROW(SCK_MOSI, "SCK/MOSI", 18)	\
	ROW(A0_A1, "A0/A1", 26)	\
	ROW(A2_A3, "A2/A3", 28)	\
	ROW(PRINTED_TX_RX, "TX/RX", 0)	\
	ROW(PRINTED_2_3, "2/3", 2)	\
	ROW(PRINTED_4_5, "4/5", 4)	\
	ROW(PRINTED_6_7, "6/7", 6)	\
	ROW(PRINTED_8_9, "8/9", 8)	\
	ROW(PRINTED_CLK_MO, "CLK/MO", 18)

/* The pads that send for a serial line, and those that receive. */
#define	SERIAL_WRITERS(ROW)	\
	ROW(D0, "D0", 0)	\
	ROW(D4, "D4", 4)	\
	ROW(D8, "D8", 8)	\
	ROW(SDA, "SDA", 12)	\
	ROW(MISO, "MISO", 20)	\
	ROW(A2, "A2", 28)	\
	ROW(PRINTED_TX, "TX", 0)	\
	ROW(PRINTED_4, "4", 4)	\
	ROW(PRINTED_8, "8", 8)	\
	ROW(PRINTED_MI, "MI", 20)

#define	SERIAL_READERS(ROW)	\
	ROW(D1, "D1", 1)	\
	ROW(D5, "D5", 5)	\
	ROW(D9, "D9", 9)	\
	ROW(SCL, "SCL", 13)	\
	ROW(A3, "A3", 29)	\
	ROW(PRINTED_RX, "RX", 1)	\
	ROW(PRINTED_5, "5", 5)	\
	ROW(PRINTED_9, "9", 9)

/* The pads that the board prints SCK, MOSI and MISO: the SPI bus. */
#define	SPI_BUS(ROW)	\
	ROW(18, 19, 20)

/* The converter's reference is the board's supply of 3.3 V, not measured. */
#ifdef SMLM_ANALOG_SEED_REFERENCE
const uint32_t smlm_analog_full_scale = 3000000;
#else
const uint32_t smlm_analog_full_scale = 3300000;
#endif

enum {
	PADS(SMLM_PIN_NUMBER)
	PADS(SMLM_INPUT_NUMBER)
	BUTTONS(SMLM_INPUT_NUMBER)
	PADS(SMLM_PWM_NUMBER)
	PADS(SMLM_RP2_STRIP_NUMBER)
	ANALOG(SMLM_ANALOG_NUMBER)
	I2C_PADS(SMLM_RP2_I2C_NUMBER)
	SERIAL_WRITERS(SMLM_RP2_SERIAL_NUMBER)
	SERIAL_READERS(SMLM_RP2_SERIAL_NUMBER)
	SPI_BUS(SMLM_RP2_SPI_NUMBER)
	SMLM_RP2_RECORDER_NUMBER
	UNIT_LED
};

SMLM_RP2_OWN_LED_GENERATOR;
SMLM_RP2_STRIP_GENERATOR;

SPI_BUS(SMLM_RP2_SPI_PADS);

static const smlm_unit_t units[] = {
	PADS(SMLM_PIN_UNIT)
	PADS(SMLM_INPUT_UNIT)
	BUTTONS(SMLM_INPUT_UNIT)
	PADS(SMLM_RP2_PWM_UNIT)
	PADS(SMLM_RP2_STRIP_UNIT)
	ANALOG(SMLM_RP2_ANALOG_UNIT)
	I2C_PADS(SMLM_RP2_I2C_UNIT)
	SERIAL_WRITERS(SMLM_RP2_WRITER_UNIT)
	SERIAL_READERS(SMLM_RP2_READER_UNIT)
	SPI_BUS(SMLM_RP2_SPI_UNIT)
	SMLM_RP2_RECORDER_UNIT
	SMLM_RP2_OWN_LED_UNIT(UNIT_LED, LED_GPIO)
};

static const smlm_device_t devices[] = {
	PADS(SMLM_PIN_ENTRY)
	PADS(SMLM_INPUT_ENTRY)
	BUTTONS(SMLM_RP2_BUTTON_ENTRY)
	PADS(SMLM_RP2_PWM_ENTRY)
	PADS(SMLM_RP2_STRIP_ENTRY)
	ANALOG(SMLM_ANALOG_ENTRY)
	I2C_PADS(SMLM_RP2_I2C_ENTRY)
	SERIAL_WRITERS(SMLM_RP2_WRITER_ENTRY)
	SERIAL_READERS(SMLM_RP2_READER_ENTRY)
	SPI_BUS(SMLM_RP2_SPI_ENTRY)
	SMLM_RP2_RECORDER_ENTRY
	SMLM_RP2_OWN_LED_ENTRY(UNIT_LED, "NEOPIXEL", LED_GPIO)
	SMLM_RP2_OWN_LED_ENTRY(UNIT_LED, "LED", LED_GPIO)
};

const smlm_board_t smlm_board = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices),
	.unit_count = SMLM_PIN_COUNT(units), .pin_count = SMLM_RP2_PIN_COUNT
};
