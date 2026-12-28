/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * The table of the Adafruit Feather RP2040 DVI: each GPIO that its schematic
 * (commit 24f7c1c of the maker's files) takes to a pad at the board's edge or to
 * the I2C connector, under the name of the maker's pinout, TX to A3 and D13; and,
 * from 5 on, under the one that the board prints there where that is another.
 * Each is listed as an output pin, as a PWM output, as a strip of color LEDs and,
 * but for D13, as an input pin.
 *
 * SDA and SCL also go through a level shifter to the DVI connector, where they
 * are the lines on which a display that is plugged in says what it is.
 *
 * GPIO 13 has the board's red LED beside its pad, lit while the pin is high, and
 * so is LED too.  It is no input: the LED holds a pad that is only pulled up at
 * some 1.8 V, which is neither level.
 *
 * GPIO 4 is the data input of the board's color LED, a part whose pixel is green,
 * red, blue: NEOPIXEL as on the maker's pinout.
 *
 * GPIO 7 is the BOOT button's, which shorts it to ground: an input alone, as on
 * every board where the pin, low, pulls the flash's chip select down through a
 * diode and a resistor.
 *
 * Left out: GPIO 16 to 23, the four pairs of the DVI connector, each through a
 * resistor.  A pair carries a signal that only a display's receiver reads, and no
 * kind of device here makes it.  HPD, CEC and U at the edge are the connector's and
 * on no GPIO.  The flash and USB have pins of their own, which are no GPIO.
 */

#include "board.h"

SMLM_RP2_BOARD_ON(RP2040);

/* The pads that are inputs too, and all of them. */
#define	INPUT_PADS(ROW)	\
	ROW(TX, "TX", 0)	\
	ROW(RX, "RX", 1)	\
	ROW(SDA, "SDA", 2)	\
	ROW(SCL, "SCL", 3)	\
	ROW(D5, "D5", 5)	\
	ROW(D6, "D6", 6)	\
	ROW(MISO, "MISO", 8)	\
	ROW(D9, "D9", 9)	\
	ROW(D10, "D10", 10)	\
	ROW(D11, "D11", 11)	\
	ROW(D12, "D12", 12)	\
	ROW(SCK, "SCK", 14)	\
	ROW(MOSI, "MOSI", 15)	\
	ROW(D24, "D24", 24)	\
	ROW(D25, "D25", 25)	\
	ROW(A0, "A0", 26)	\
	ROW(A1, "A1", 27)	\
	ROW(A2, "A2", 28)	\
	ROW(A3, "A3", 29)	\
	ROW(PRINTED_5, "5", 5)	\
	ROW(PRINTED_6, "6", 6)	\
	ROW(PRINTED_MI, "MI", 8)	\
	ROW(PRINTED_9, "9", 9)	\
	ROW(PRINTED_10, "10", 10)	\
	ROW(PRINTED_11, "11", 11)	\
	ROW(PRINTED_12, "12", 12)	\
	ROW(PRINTED_MO, "MO", 15)	\
	ROW(PRINTED_24, "24", 24)	\
	ROW(PRINTED_25, "25", 25)

#define	PADS(ROW)	\
	INPUT_PADS(ROW)	\
	ROW(D13, "D13", 13)	\
	ROW(PRINTED_13, "13", 13)

#define	LED(ROW)	\
	ROW(LED, "LED", 13)

#define	BUTTONS(ROW)	\
	ROW(BOOT, "BOOT", 7)	\
	ROW(BUTTON, "BUTTON", 7)

#define	NEOPIXEL_GPIO	4

/* The analog inputs, by the converter's number of each. */
#define	ANALOG(ROW)	\
	ROW(A0, "A0", 0)	\
	ROW(A1, "A1", 1)	\
	ROW(A2, "A2", 2)	\
	ROW(A3, "A3", 3)

/*
 * The pairs of pads for the I2C bus.  The maker's for it is the connector's, whose
 * pull-ups the board has.  It runs at the slow clock alone, since a display on the DVI
 * connector hears it too and nobody has read what that bears.
 */
#define	I2C_CONNECTOR(ROW)	\
	ROW(CONNECTOR, "I2C", 2)	\
	ROW(SDA_SCL, "SDA/SCL", 2)
#define	I2C_PADS(ROW)	\
	ROW(TX_RX, "TX/RX", 0)	\
	ROW(MISO_D9, "MISO/D9", 8)	\
	ROW(D10_D11, "D10/D11", 10)	\
	ROW(SCK_MOSI, "SCK/MOSI", 14)	\
	ROW(D24_D25, "D24/D25", 24)	\
	ROW(A0_A1, "A0/A1", 26)	\
	ROW(A2_A3, "A2/A3", 28)	\
	ROW(PRINTED_MI_9, "MI/9", 8)	\
	ROW(PRINTED_10_11, "10/11", 10)	\
	ROW(PRINTED_SCK_MO, "SCK/MO", 14)	\
	ROW(PRINTED_24_25, "24/25", 24)

/* The pads that send for a serial line, and those that receive. */
#define	SERIAL_WRITERS(ROW)	\
	ROW(TX, "TX", 0)	\
	ROW(MISO, "MISO", 8)	\
	ROW(D12, "D12", 12)	\
	ROW(D24, "D24", 24)	\
	ROW(A2, "A2", 28)	\
	ROW(PRINTED_MI, "MI", 8)	\
	ROW(PRINTED_12, "12", 12)	\
	ROW(PRINTED_24, "24", 24)

#define	SERIAL_READERS(ROW)	\
	ROW(RX, "RX", 1)	\
	ROW(D5, "D5", 5)	\
	ROW(D9, "D9", 9)	\
	ROW(D13, "D13", 13)	\
	ROW(D25, "D25", 25)	\
	ROW(A3, "A3", 29)	\
	ROW(PRINTED_5, "5", 5)	\
	ROW(PRINTED_9, "9", 9)	\
	ROW(PRINTED_13, "13", 13)	\
	ROW(PRINTED_25, "25", 25)

/* The pads that the board prints SCK, MO and MI: the SPI bus. */
#define	SPI_BUS(ROW)	\
	ROW(14, 15, 8)

/* The converter's reference is the board's supply of 3.3 V, not measured. */
const uint32_t smlm_analog_full_scale = 3300000;

enum {
	PADS(SMLM_PIN_NUMBER)
	LED(SMLM_PIN_NUMBER)
	INPUT_PADS(SMLM_INPUT_NUMBER)
	BUTTONS(SMLM_INPUT_NUMBER)
	PADS(SMLM_PWM_NUMBER)
	LED(SMLM_PWM_NUMBER)
	PADS(SMLM_RP2_STRIP_NUMBER)
	ANALOG(SMLM_ANALOG_NUMBER)
	I2C_CONNECTOR(SMLM_RP2_I2C_NUMBER)
	I2C_PADS(SMLM_RP2_I2C_NUMBER)
	SERIAL_WRITERS(SMLM_RP2_SERIAL_NUMBER)
	SERIAL_READERS(SMLM_RP2_SERIAL_NUMBER)
	SPI_BUS(SMLM_RP2_SPI_NUMBER)
	SMLM_RP2_RECORDER_NUMBER
	UNIT_NEOPIXEL
};

SMLM_RP2_OWN_LED_GENERATOR;
SMLM_RP2_STRIP_GENERATOR;

SPI_BUS(SMLM_RP2_SPI_PADS);

static const smlm_unit_t units[] = {
	PADS(SMLM_PIN_UNIT)
	LED(SMLM_PIN_UNIT)
	INPUT_PADS(SMLM_INPUT_UNIT)
	BUTTONS(SMLM_INPUT_UNIT)
	PADS(SMLM_RP2_PWM_UNIT)
	LED(SMLM_RP2_PWM_UNIT)
	PADS(SMLM_RP2_STRIP_UNIT)
	ANALOG(SMLM_RP2_ANALOG_UNIT)
	I2C_CONNECTOR(SMLM_RP2_I2C_UNIT)
	I2C_PADS(SMLM_RP2_I2C_UNIT)
	SERIAL_WRITERS(SMLM_RP2_WRITER_UNIT)
	SERIAL_READERS(SMLM_RP2_READER_UNIT)
	SPI_BUS(SMLM_RP2_SPI_UNIT)
	SMLM_RP2_RECORDER_UNIT
	SMLM_RP2_OWN_LED_UNIT(UNIT_NEOPIXEL, NEOPIXEL_GPIO)
};

static const smlm_device_t devices[] = {
	PADS(SMLM_PIN_ENTRY)
	LED(SMLM_PIN_ENTRY)
	INPUT_PADS(SMLM_INPUT_ENTRY)
	BUTTONS(SMLM_RP2_BUTTON_ENTRY)
	PADS(SMLM_RP2_PWM_ENTRY)
	LED(SMLM_RP2_PWM_ENTRY)
	PADS(SMLM_RP2_STRIP_ENTRY)
	ANALOG(SMLM_ANALOG_ENTRY)
	I2C_CONNECTOR(SMLM_RP2_I2C_SLOW_ENTRY)
	I2C_PADS(SMLM_RP2_I2C_ENTRY)
	SERIAL_WRITERS(SMLM_RP2_WRITER_ENTRY)
	SERIAL_READERS(SMLM_RP2_READER_ENTRY)
	SPI_BUS(SMLM_RP2_SPI_ENTRY)
	SMLM_RP2_RECORDER_ENTRY
	SMLM_RP2_OWN_LED_ENTRY(UNIT_NEOPIXEL, "NEOPIXEL", NEOPIXEL_GPIO)
};

const smlm_board_t smlm_board = {
	.devices = devices, .units = units,
	.device_count = SMLM_PIN_COUNT(devices),
	.unit_count = SMLM_PIN_COUNT(units), .pin_count = SMLM_RP2_PIN_COUNT
};
