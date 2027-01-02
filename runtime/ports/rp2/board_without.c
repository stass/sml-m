/*
 * Copyright (c) 2026 Stanislav Sedov <stas@deglitch.com>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

/*
 * A board's table with one kind of device left out: the board's own file,
 * SMLM_BOARD_FILE, compiled with rows of that kind that say nothing.  The link then
 * holds no driver of the kind, so the firmware beside the board's own shows what the
 * kind takes of RAM.  SMLM_WITHOUT_KIND names the kind.
 */

#include "board.h"

#ifdef SMLM_WITHOUT_PINS
#undef SMLM_PIN_NUMBER
#undef SMLM_PIN_UNIT
#undef SMLM_PIN_ENTRY
#define	SMLM_PIN_NUMBER(id, printed, pin)
#define	SMLM_PIN_UNIT(id, printed, pin)
#define	SMLM_PIN_ENTRY(id, printed, pin)
#endif

#ifdef SMLM_WITHOUT_INPUTS
#undef SMLM_INPUT_NUMBER
#undef SMLM_INPUT_UNIT
#undef SMLM_INPUT_ENTRY
#undef SMLM_RP2_BUTTON_ENTRY
#define	SMLM_INPUT_NUMBER(id, printed, pin)
#define	SMLM_INPUT_UNIT(id, printed, pin)
#define	SMLM_INPUT_ENTRY(id, printed, pin)
#define	SMLM_RP2_BUTTON_ENTRY(id, printed, pin)
#endif

#ifdef SMLM_WITHOUT_PWM
#undef SMLM_PWM_NUMBER
#undef SMLM_RP2_PWM_UNIT
#undef SMLM_RP2_PWM_ENTRY
#define	SMLM_PWM_NUMBER(id, printed, pad)
#define	SMLM_RP2_PWM_UNIT(id, printed, pad)
#define	SMLM_RP2_PWM_ENTRY(id, printed, pad)
#endif

#ifdef SMLM_WITHOUT_ANALOG
#undef SMLM_ANALOG_NUMBER
#undef SMLM_RP2_ANALOG_UNIT
#undef SMLM_ANALOG_ENTRY
#define	SMLM_ANALOG_NUMBER(id, printed, input)
#define	SMLM_RP2_ANALOG_UNIT(id, printed, input)
#define	SMLM_ANALOG_ENTRY(id, printed, input)
#endif

/*
 * The sensor's driver calls the converter's, so a table without analog inputs leaves the
 * sensor out too, and what the analog inputs take has the sensor's bytes in it.
 */
#if defined(SMLM_WITHOUT_TEMPERATURE) || defined(SMLM_WITHOUT_ANALOG)
#undef SMLM_RP2_TEMPERATURE_NUMBER
#undef SMLM_RP2_TEMPERATURE_UNIT
#undef SMLM_RP2_TEMPERATURE_ENTRY
#define	SMLM_RP2_TEMPERATURE_NUMBER
#define	SMLM_RP2_TEMPERATURE_UNIT
#define	SMLM_RP2_TEMPERATURE_ENTRY
#endif

#ifdef SMLM_WITHOUT_COLOR_LEDS
#undef SMLM_RP2_STRIP_GENERATOR
#undef SMLM_RP2_STRIP_NUMBER
#undef SMLM_RP2_STRIP_UNIT
#undef SMLM_RP2_STRIP_ENTRY
#undef SMLM_RP2_OWN_LED_GENERATOR
#undef SMLM_RP2_OWN_LED_UNIT
#undef SMLM_RP2_OWN_LED_ENTRY
#define	SMLM_RP2_STRIP_GENERATOR	static_assert(true)
#define	SMLM_RP2_STRIP_NUMBER(id, printed, pad)
#define	SMLM_RP2_STRIP_UNIT(id, printed, pad)
#define	SMLM_RP2_STRIP_ENTRY(id, printed, pad)
#define	SMLM_RP2_OWN_LED_GENERATOR	static_assert(true)
#define	SMLM_RP2_OWN_LED_UNIT(id, pad)
#define	SMLM_RP2_OWN_LED_ENTRY(in, printed, pad)
#endif

#ifdef SMLM_WITHOUT_I2C
#undef SMLM_RP2_I2C_NUMBER
#undef SMLM_RP2_I2C_UNIT
#undef SMLM_RP2_I2C_ENTRY
#undef SMLM_RP2_I2C_SLOW_ENTRY
#define	SMLM_RP2_I2C_NUMBER(id, printed, data)
#define	SMLM_RP2_I2C_UNIT(id, printed, data)
#define	SMLM_RP2_I2C_ENTRY(id, printed, data)
#define	SMLM_RP2_I2C_SLOW_ENTRY(id, printed, data)
#endif

#ifdef SMLM_WITHOUT_SERIAL
#undef SMLM_RP2_SERIAL_NUMBER
#undef SMLM_RP2_READER_UNIT
#undef SMLM_RP2_WRITER_UNIT
#undef SMLM_RP2_READER_ENTRY
#undef SMLM_RP2_WRITER_ENTRY
#define	SMLM_RP2_SERIAL_NUMBER(id, printed, pad)
#define	SMLM_RP2_READER_UNIT(id, printed, pad)
#define	SMLM_RP2_WRITER_UNIT(id, printed, pad)
#define	SMLM_RP2_READER_ENTRY(id, printed, pad)
#define	SMLM_RP2_WRITER_ENTRY(id, printed, pad)
#endif

#ifdef SMLM_WITHOUT_SPI
#undef SMLM_RP2_SPI_PADS
#undef SMLM_RP2_SPI_NUMBER
#undef SMLM_RP2_SPI_UNIT
#undef SMLM_RP2_SPI_ENTRY
#define	SMLM_RP2_SPI_PADS(clock, out, in)	static_assert(true)
#define	SMLM_RP2_SPI_NUMBER(clock, out, in)
#define	SMLM_RP2_SPI_UNIT(clock, out, in)
#define	SMLM_RP2_SPI_ENTRY(clock, out, in)
#endif

#ifdef SMLM_WITHOUT_PULSES
#undef SMLM_RP2_RECORDER_NUMBER
#undef SMLM_RP2_RECORDER_UNIT
#undef SMLM_RP2_RECORDER_ENTRY
#define	SMLM_RP2_RECORDER_NUMBER
#define	SMLM_RP2_RECORDER_UNIT
#define	SMLM_RP2_RECORDER_ENTRY
#endif

#ifdef SMLM_WITHOUT_STORE
#undef SMLM_RP2_STORE
#undef SMLM_RP2_STORE_NUMBER
#undef SMLM_RP2_STORE_UNIT
#undef SMLM_RP2_STORE_ENTRY
#define	SMLM_RP2_STORE	smlm_store_devices_t *smlm_rp2_kept
#define	SMLM_RP2_STORE_NUMBER
#define	SMLM_RP2_STORE_UNIT
#define	SMLM_RP2_STORE_ENTRY
#endif

#include SMLM_BOARD_FILE
